#pragma once
#include "isolated_oracle.hpp"

namespace cm::checks::isolated {
struct CoverageTotals {
    std::size_t entries, instructions, reached, conditions, outcomes, calls;
    constexpr bool operator==(const CoverageTotals&) const = default;
};

constexpr bool reachable(Word) {
    return true;
}

// Use only completed reference runs that produced identical C++ outcomes.
// Require every reachable instruction, both outcomes of each conditional
// branch, and the precise dependency/continuation pairs. A stale exclusion
// also fails if an original path reaches it.
inline CoverageTotals check_coverage(const char* label, const std::map<Word, Stats>& totals, Shape (*shape)(Word),
                                     bool (*can_reach)(Word) = reachable, bool (*can_take)(Word) = reachable,
                                     bool (*can_fall_through)(Word) = reachable) {
    CoverageTotals result{totals.size(), 0, 0, 0, 0, 0};
    for (const auto& [root, observed] : totals) {
        const auto [sites, branches, boundaries] = shape(root);
        for (Word pc : sites) {
            ++result.instructions;
            const bool expected = can_reach(pc);
            require(expected == observed.sites.contains(pc), "instruction coverage at " + hex_address(pc));
            result.reached += expected;
        }
        for (const auto& [site, taken, next] : branches) {
            ++result.conditions;
            for (Word destination : {taken, next}) {
                const bool expected =
                    can_reach(site) && can_reach(destination) &&
                    (destination == taken ? can_take(site) : can_fall_through(site));
                require(expected == observed.edges.contains({site, destination}),
                        "branch " + hex_address(site) + " to " + hex_address(destination));
                result.outcomes += expected;
            }
        }
        Edges expected_calls;
        for (const auto& [site, target, back] : boundaries)
            if (can_reach(site)) expected_calls.emplace(target, back);
        require(expected_calls == observed.continuations, "call sites at " + hex_address(root));
        result.calls += observed.continuations.size();
    }
    std::cout << label << ": " << result.entries << " entries, " << result.reached << "/" << result.instructions
              << " instructions, " << result.outcomes << "/" << 2 * result.conditions << " branch outcomes, "
              << result.calls << " call sites\n";
    return result;
}
} // namespace cm::checks::isolated
