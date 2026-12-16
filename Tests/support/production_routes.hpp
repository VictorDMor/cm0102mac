#pragma once

#include "child_observations.hpp"
#include "guest_abi.hpp"
#include "routine_check.hpp"
#include <charconv>
#include <map>
#include <set>
#include <span>
#include <string_view>

namespace cm::checks {

inline void select_entries(std::set<std::uint32_t>& only, std::string_view text,
                           std::string_view module, bool (*listed)(std::uint32_t)) {
    for (;;) {
        const auto comma = text.find(',');
        auto item = text.substr(0, comma);
        if (item.starts_with("0x") || item.starts_with("0X")) item.remove_prefix(2);
        if (item.empty()) throw std::runtime_error("Empty --only entry");
        std::uint32_t entry{};
        const auto end = item.data() + item.size();
        const auto parsed = std::from_chars(item.data(), end, entry, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != end || !listed(entry))
            throw std::runtime_error("Unknown " + std::string(module) + " entry: " + std::string(item));
        only.insert(entry);
        if (comma == text.npos) return;
        text.remove_prefix(comma + 1);
    }
}

// Keep the route probe independent of the comparison dispatcher. With no
// generated instruction budget, the original stops before its first store.
// An owner can return or reach a generated dependency after saving its LR.
// Neither a fault nor an arbitrary exit status establishes either outcome.
enum class Route { returned, framed, stopped };

template<class Case>
using RouteSetup = void (*)(aot::State&, const Case&);

template<class Case>
Route probe_route(aot::State& state, bool& declining, bool original, const Case& item, RouteSetup<Case> setup = nullptr) {
    using namespace aot;
    const auto context = (original ? "original route " : "production route ") + hex_address(item.entry);
    const auto routes = collect_observations<Route>(context, [&](auto send) {
        routine_checker = nullptr;
        dispatch_probe = nullptr;
        state.memory.observer = nullptr;
        state.code_fragment_observer = nullptr;
        alarm(20);
        try {
            // Reuse only inputs, never scripted answers, callbacks or pokes.
            guest::Cpu c(state);
            for (const auto& [n, value] : item.registers) c.set(n, value);
            if (item.f1) c.set_f(1, *item.f1);
            for (const auto& write : item.memory) {
                if (write.size == 1) c.put8(write.address, write.value);
                else if (write.size == 2) c.put16(write.address, write.value);
                else if (write.size == 4) c.put32(write.address, write.value);
                else throw std::runtime_error("unsupported fixture write");
            }
            // Some inputs require an original constructor. Finish it
            // before selecting a side or measuring the entry's first store.
            if (setup) setup(state, item);
            if (original) declining = true;
            const auto sp = c.sp();
            const auto slot = sp + 8;
            c.set_lr(return_sentinel);
            constexpr std::uint32_t untouched = 0xdeadbeef;
            c.put32(slot, untouched);
            state.pc = item.entry;
            state.budget = state.executed;
            try {
                run_until(state, return_sentinel);
            } catch (const std::runtime_error& error) {
                if (std::string_view(error.what()) != "Native instruction budget exhausted") throw;
                const auto saved = c.u32(slot);
                if (saved == return_sentinel) send(Route::framed);
                else if (saved == untouched && c.sp() == sp && state.pc == item.entry) send(Route::stopped);
                else throw std::runtime_error("unexpected state on budget stop");
                return;
            }
            if (state.pc != return_sentinel || c.sp() != sp) throw std::runtime_error("invalid return");
            send(Route::returned);
        } catch (const std::exception& error) {
            std::cerr << context << " (" << item.label << "): " << error.what() << '\n';
            throw;
        }
    });
    if (routes.size() != 1) throw std::runtime_error(context + ": missing or duplicate outcome");
    return routes.front();
}

template<class Case>
int check_routes(aot::State& state, bool& declining, std::span<const std::uint32_t> entries,
                 const std::set<std::uint32_t>& only, const std::vector<Case>& cases, RouteSetup<Case> setup = nullptr) {
    std::map<std::uint32_t, const Case*> inputs;
    for (const auto& item : cases) inputs.try_emplace(item.entry, &item);
    unsigned returned = 0, framed = 0, controls = 0;
    for (const auto entry : entries) {
        if (!only.empty() && !only.contains(entry)) continue;
        if (!inputs.contains(entry)) throw std::runtime_error("Missing route fixture for " + aot::hex_address(entry));
        const auto& item = *inputs.at(entry);
        switch (probe_route(state, declining, false, item, setup)) {
            case Route::returned: ++returned; break;
            case Route::framed: ++framed; break;
            case Route::stopped: throw std::runtime_error("Generated code ran at " + aot::hex_address(entry));
        }
        if (probe_route(state, declining, true, item, setup) != Route::stopped)
            throw std::runtime_error("Original control did not stop at " + aot::hex_address(entry));
        ++controls;
    }
    const auto required = only.empty() ? entries.size() : only.size();
    if (!controls || controls != required) throw std::runtime_error("Incomplete production route selection");
    std::cout << "production entries=" << required << " returned_on_no_budget=" << returned
              << " framed_before_a_dependency=" << framed << " original_controls_stopped=" << controls << " failures=0\n";
    return 0;
}

} // namespace cm::checks
