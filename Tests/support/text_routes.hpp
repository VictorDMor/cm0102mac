#pragma once

#include "production_routes.hpp"

namespace cm::checks {

// Inputs for the UI checks can include a prepared scaler, a bitmap or a
// scan converter. Construct it in each child before the zero-budget probe.
// The probe uses the production dispatcher without answers or scripted imports.
template<class Case>
void prepare_text_input(aot::State& state, const Case& item) {
    if (!item.prepare) return;
    aot::guest::Cpu(state).set_lr(aot::return_sentinel);
    state.budget = state.executed + 4'000'000'000ULL;
    item.prepare(state);
}

template<class Case, class Scenario, class Blocks>
int check_text_routes(const Scenario& scenario, bool& declining, std::span<const std::uint32_t> entries,
                      const std::set<std::uint32_t>& only, const Blocks& blocks) {
    // Build one block at a time. Retain just one fixture per entry across
    // the forks, preferring a declared non-faulting input over an edge case.
    std::map<std::uint32_t, Case> selected;
    for (const auto& [name, list] : blocks) {
        std::vector<Case> block;
        list(scenario, block);
        for (auto& item : block) {
            if constexpr (requires { item.route_input; }) {
                if (item.route_input) {
                    selected.insert_or_assign(item.entry, std::move(item));
                    continue;
                }
            }
            selected.try_emplace(item.entry, std::move(item));
        }
    }
    std::vector<Case> inputs;
    for (auto& [entry, item] : selected) inputs.push_back(std::move(item));
    return check_routes(scenario.s, declining, entries, only, inputs, prepare_text_input<Case>);
}

} // namespace cm::checks
