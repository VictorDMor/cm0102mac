#pragma once
#include "compat/runtime/routine_family.hpp"
#include "guest_abi.hpp"
#include "match_turbo.hpp"
#include "semantic_io_checks.hpp"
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
    for (bool control : {false, true}) {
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
        if (!control) d.observer = &arrival;
        try {
            if (in_place)
                run_owner_until(s, back);
            else
                run_until(s, back);
            throw std::logic_error("Unexpected return from " + label);
        } catch (const Arrival::Stop&) {
            require(!control && arrival.target == entry && arrival.generated == profile && d.calls[index] == !profile &&
                        d.profile_original_calls[index] == profile && !d.original_calls[index] && !d.returns[index] &&
                        s.executed == s.budget,
                    label + " wrong route");
        } catch (const std::runtime_error& error) {
            if (!control || std::string_view(error.what()) != "Native instruction budget exhausted")
                throw std::runtime_error(label + " " + error.what());
            require(d.original_calls[index] == 1 && !d.calls[index] && !d.profile_original_calls[index] &&
                        s.executed == s.budget + 1,
                    label + " incorrect original control");
        }
        d.observer = nullptr;
        require(s.pc == entry && c.lr() == back && c.sp() == stack && c.r(2) == toc && !d.original_body && !d.resume,
                label + " entry state or original scope");
    }
}

template <std::size_t N, class Diagnostics, class Hook>
void check_routes(const std::array<Word, N>& entries, Diagnostics diagnostics, Hook hook, Word end, unsigned same_page,
                  unsigned cross_page, bool profile, const std::set<Word>& indirect_only = {}) {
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
        // The first instruction following a hook is a valid continuation.
        // A fresh activation here would redo the prologue.
        state->pc = entries[i] + 4;
        state->executed = state->budget = 0;
        try {
            run_until(*state, return_sentinel);
            throw std::logic_error("Continuation returned without a step");
        } catch (const std::runtime_error& e) {
            if (std::string_view(e.what()) != "Native instruction budget exhausted") throw;
        }
        auto& d = diagnostics(*state);
        require(!d.calls[i] && !d.original_calls[i] && !d.profile_original_calls[i] && state->executed == 1,
                "Resumed at the entry instead of " + hex_address(entries[i] + 4));
    }

    unsigned same = 0, cross = 0;
    std::set<Word> callers, roots;
    std::cin >> std::hex;
    for (Word caller, entry; std::cin >> caller;) {
        require(bool(std::cin >> entry) && callers.insert(caller).second, "Invalid or duplicate call instruction");
        const auto it = std::lower_bound(entries.begin(), entries.end(), entry);
        require(it != entries.end() && *it == entry, "Unknown target " + hex_address(entry));
        check_arrival(entries, diagnostics, std::size_t(it - entries.begin()), caller, false, profile);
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
              << " cross-page calls, " << (2 * N + callers.size()) << " original controls, "
              << (profile ? "profile" : "C++") << " route\n";
}
} // namespace cm::checks::routes
