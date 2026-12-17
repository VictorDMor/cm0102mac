#pragma once
#include "compat/runtime/routine_family.hpp"
#include "guest_abi.hpp"
#include "match_turbo.hpp"
#include "isolated_oracle.hpp"
#include "routine_check.hpp"
#include <set>

namespace cm::checks::routes {
using namespace cm::semantic_io_checks;
using Word = std::uint32_t;

// Reach the compiled hook through both dispatchers and through every
// generated call instruction. Stop before the body for these tests only.
// A zero allowance at the entry detects a misplaced hook or a missed call.
struct Arrival final : compat::RoutineObserver {
    struct Stop {};
    Word target = 0;
    bool generated = false;
    void enter(const State&, Word pc, bool original) override {
        target = pc;
        generated = original;
        throw Stop{};
    }
    void leave(State&, Word, bool, bool) override { throw std::logic_error("Unexpected return in entry probe"); }
};

template <class Diagnostics, std::size_t N>
void check_arrival(const std::array<Word, N>& entries, Diagnostics diagnostics, std::size_t index, Word caller,
                   bool in_place, bool profile) {
    const auto entry = entries.at(index);
    const auto back = caller ? caller + 4 : return_sentinel;
    const auto label = hex_address(entry) + " from " + hex_address(caller);
    enum class Mode { normal, original, resume };
    for (Mode mode : {Mode::normal, Mode::original, Mode::resume}) {
        const bool control = mode == Mode::original;
        const bool resumed = mode == Mode::resume;
        auto state = std::make_unique<State>();
        auto& s = *state;
        auto& d = diagnostics(s);
        Arrival arrival;
        s.pc = caller ? caller : entry;
        s.budget = caller ? 1 : 0;
        guest::Cpu c(s);
        c.set({{1, stack}, {2, toc}});
        c.set_lr(return_sentinel);
        d.entry_original[index] = control;
        if (resumed) d.resume = entry;
        if (!control) d.observer = &arrival;
        try {
            if (in_place)
                run_owner_until(s, back);
            else
                run_until(s, back);
            throw std::logic_error("Unexpected return from " + label);
        } catch (const Arrival::Stop&) {
            require(mode == Mode::normal && arrival.target == entry && arrival.generated == profile && d.calls[index] == !profile &&
                        d.profile_original_calls[index] == profile && !d.original_calls[index] && !d.returns[index] &&
                        s.executed == s.budget,
                    label + " wrong route");
        } catch (const std::runtime_error& error) {
            if (mode == Mode::normal || std::string_view(error.what()) != "Native instruction budget exhausted")
                throw std::runtime_error(label + " " + error.what());
            require(d.original_calls[index] == control && !d.calls[index] && !d.profile_original_calls[index] &&
                        !d.returns[index] && !d.exits[index] && s.executed == s.budget + 1,
                    label + (resumed ? " counted original resume" : " incorrect original control"));
        }
        require(s.pc == entry && c.lr() == back && c.sp() == stack && c.r(2) == toc && !d.original_body && !d.resume,
                label + " entry state or original scope");
        if (resumed) {
            // The next activation must be observable. Retain any marker
            // intended for another entry throughout this activation.
            const auto other = N > 1 ? entries[(index + 1) % N] : 0u;
            d.resume = other;
            if (other && !caller && !in_place) {
                RoutineChecker reject([](Word) { return false; }, 0, 0);
                isolated::Scope<RoutineChecker> filter(routine_checker, &reject);
                const auto prior = s.executed;
                try {
                    run_until(s, back);
                    throw std::logic_error(label + " filtered entry unexpectedly returned");
                } catch (const std::runtime_error& e) {
                    if (std::string_view(e.what()) != "Native instruction budget exhausted") throw;
                    require(s.pc == entry && s.executed == prior + 1 && d.resume == other && reject.totals().empty(),
                            label + " filtered entry consumed another resume");
                }
            }
            try {
                run_owner_until(s, back);
                throw std::logic_error(label + " resumed twice");
            } catch (const Arrival::Stop&) {
                require(d.resume == other && arrival.target == entry && arrival.generated == profile &&
                            d.calls[index] == !profile && d.profile_original_calls[index] == profile &&
                            !d.original_calls[index] && !s.dispatch_scope && !s.native_scope,
                        label + " lost subsequent activation");
            }
        }
        d.observer = nullptr;
    }
}

// A symbolic service can handle a dependency or decline it. Exercise
// both paths at the original call instruction, including in-place calls.
enum class Probes { none, all };
struct Probe {
    Word target, back;
    bool handle;
    unsigned hits = 0;
};
inline thread_local Probe* active_probe;

inline bool intercept(State& s) {
    if (s.pc != active_probe->target) return false;
    guest::Cpu c(s);
    require(!active_probe->hits++ && c.lr() == active_probe->back && c.r(2) == toc, "Wrong direct call probe context");
    if (!active_probe->handle) return false;
    c.set(3, 0x814);
    c.finish();
    return true;
}

template<class Diagnostics>
void probed_call(Diagnostics diagnostics, std::size_t index, Word site, Word target, bool profile) {
    using isolated::Scope;
    for (bool handle : {false, true}) {
        auto state = std::make_unique<State>();
        auto& s = *state;
        s.pc = site;
        guest::Cpu c(s);
        c.set({{1, stack}, {2, toc}});
        c.set_lr(return_sentinel);
        Probe probe{target, site + 4, handle};
        Scope<Probe> watch(active_probe, &probe);
        Scope<bool(State&)> instrument(dispatch_probe, intercept);
        auto& d = diagnostics(s);
        Arrival arrival;
        Scope<compat::RoutineObserver> observer(d.observer, &arrival);
        try {
            run_until(s, site + 4);
            require(handle && s.pc == site + 4 && guest::Cpu(s).r(3) == 0x814 && !d.calls[index] &&
                        !d.profile_original_calls[index],
                    "Handled dependency ran the owner");
        } catch (const Arrival::Stop&) {
            require(!handle && s.pc == target && arrival.target == target && arrival.generated == profile,
                    "Declining probe lost the selected owner");
        }
        require(probe.hits == 1, "Direct call bypassed a dependency probe");
    }
}

template <std::size_t N, class Diagnostics, class Hook>
void check_routes(const std::array<Word, N>& entries, Diagnostics diagnostics, Hook hook, Word end, unsigned same_page,
                  unsigned cross_page, bool profile, const std::set<Word>& indirect_only = {},
                  Probes probes = Probes::none, const std::set<Word>& single_returns = {}) {
    auto state = std::make_unique<State>();
    state->pc = return_sentinel;
    const Image before(*state);
    for (Word pc = entries.front() - 16; pc <= end; ++pc) {
        if (!std::binary_search(entries.begin(), entries.end(), pc))
            require(!hook(*state, pc), "Claimed an interior, unaligned or adjacent address " + hex_address(pc));
    }
    before.compare(*state, "Declined address");
    for (std::size_t i = 0; i < N; ++i) {
        for (bool in_place : {false, true}) check_arrival(entries, diagnostics, i, 0, in_place, profile);
        // A continuation must not redo the prologue. One-instruction
        // returns are followed by uncompiled padding instead.
        const bool padding = single_returns.contains(entries[i]);
        const auto next = entries[i] + 4;
        state->pc = next;
        state->executed = state->budget = 0;
        try {
            run_until(*state, return_sentinel);
            throw std::logic_error("Continuation returned without a step");
        } catch (const std::runtime_error& e) {
            if (padding) {
                if (e.what() != "Uncompiled original address: " + hex_address(next)) throw;
            } else if (std::string_view(e.what()) != "Native instruction budget exhausted") throw;
        }
        auto& d = diagnostics(*state);
        require(!d.calls[i] && !d.original_calls[i] && !d.profile_original_calls[i] && state->executed == !padding &&
                    state->pc == next,
                "Unexpected activation after " + hex_address(entries[i]));
    }

    unsigned same = 0, cross = 0;
    std::set<Word> callers, roots;
    std::cin >> std::hex;
    for (Word caller, entry; std::cin >> caller;) {
        require(bool(std::cin >> entry) && callers.insert(caller).second, "Invalid or duplicate call instruction");
        const auto it = std::lower_bound(entries.begin(), entries.end(), entry);
        require(it != entries.end() && *it == entry, "Unknown target " + hex_address(entry));
        check_arrival(entries, diagnostics, std::size_t(it - entries.begin()), caller, false, profile);
        if (probes == Probes::all) probed_call(diagnostics, std::size_t(it - entries.begin()), caller, entry, profile);
        roots.insert(entry);
        if ((caller >> 12) == (entry >> 12))
            ++same;
        else
            ++cross;
    }
    std::set<Word> missing;
    for (Word entry : entries)
        if (!roots.contains(entry)) missing.insert(entry);
    require(std::cin.eof() && same == same_page && cross == cross_page && missing == indirect_only,
            "Incomplete caller coverage or stale callback inventory");
    std::cout << N << " entries through both dispatchers, " << same << " same-page and " << cross
              << " cross-page calls, " << (2 * N + callers.size()) << " original and resume controls each, "
              << (profile ? "profile" : "C++") << " route\n";
}
} // namespace cm::checks::routes
