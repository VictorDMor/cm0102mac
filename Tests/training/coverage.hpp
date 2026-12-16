#pragma once
#include "oracle.hpp"

namespace cm::checks::isolated {
Shape training_shape(Word root);
}

namespace cm::checks::training {
namespace coverage {

// The nine inline draws have limits in [-128, 270]. Loads are clamped
// to [0, 200], and twice (abs(signed byte) + 7) cannot exceed 270.
// Each skipped scaled arm contains 53 instructions, including its call.
constexpr bool unreachable(Word pc) {
    for (Word start :
         {0x103d1264, 0x103d13e0, 0x103d1558, 0x103d16dc, 0x103d18dc, 0x103d1aa0, 0x103d1c0c, 0x103d1d7c, 0x103d1f6c})
        if (pc - start < 53 * 4) return true;
    // None of these draws can have a zero bound: 210-load, two copies
    // of twice (abs(level)+7), load+60, and abs(negative progress).
    for (Word start : {0x103d1214, 0x103d1390, 0x103d1508, 0x103d168c, 0x103d1f1c})
        if (pc - start < 8) return true;
    // The non-inline correction divides a wrapped signed word by 65535.
    // Its magnitude is at most 32768, so a second scaled arm is impossible.
    if (pc >= 0x103d2278 && pc < 0x103d25e4) return true;
    // Coach area is 0..4. The last two template choices are 8 and 9.
    return pc == 0x103d2f00 || pc == 0x103d4dbc;
}

constexpr bool can_take(Word pc) {
    switch (pc) {
    // Each null test is dominated by the same pointer being non-null.
    case 0x103d0a3c:
    case 0x103d28c8:
    case 0x103d2a40:
    case 0x103d2c80:
    case 0x103d31b4:
    case 0x103d3dac:
    // Exhaustive switches over five areas. Values above four cannot occur.
    case 0x103d1114:
    case 0x103d2f0c:
    // The five nonzero bounds above are all strictly positive.
    case 0x103d135c:
    case 0x103d14d8:
    case 0x103d1650:
    case 0x103d17d4:
    case 0x103d2064:
        return false;
    default:
        return true;
    }
}
} // namespace coverage

// Count only completed original executions with identical C++ outcomes.
// Every exclusion is checked in both directions, so a stale proof fails too.
inline void check_coverage() {
    std::size_t instructions = 0, reached = 0, conditions = 0, outcomes = 0, calls = 0;
    for (const auto& [root, observed] : totals) {
        const auto [sites, branches, boundaries] = training_shape(root);
        for (Word pc : sites) {
            ++instructions;
            const bool expected = !coverage::unreachable(pc);
            require(expected == observed.sites.contains(pc), "training instruction coverage at " + hex_address(pc));
            reached += expected;
        }
        for (const auto& [site, taken, next] : branches) {
            ++conditions;
            for (Word destination : {taken, next}) {
                const bool expected = !coverage::unreachable(site) && !coverage::unreachable(destination) &&
                                      (destination != taken || coverage::can_take(site));
                require(expected == observed.edges.contains({site, destination}),
                        "training branch " + hex_address(site) + " to " + hex_address(destination));
                outcomes += expected;
            }
        }
        std::set<std::pair<Word, Word>> expected_calls;
        for (const auto& [site, target, back] : boundaries)
            if (!coverage::unreachable(site)) expected_calls.emplace(target, back);
        require(expected_calls == observed.continuations, "training call sites at " + hex_address(root));
        calls += observed.continuations.size();
    }
    std::cout << "Training manager: " << totals.size() << " entries, " << reached << "/" << instructions
              << " instructions, " << outcomes << "/" << 2 * conditions << " branch outcomes, " << calls
              << " call sites\n";
    require(totals.size() == 32 && instructions == 6129 && reached == 5421 && conditions == 545 && outcomes == 1005 &&
                calls == 389,
            "incomplete training coverage");
}
} // namespace cm::checks::training
