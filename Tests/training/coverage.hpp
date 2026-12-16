#pragma once
#include "oracle.hpp"
#include "support/isolated_coverage.hpp"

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

inline void check_coverage() {
    const auto reached = [](Word pc) { return !coverage::unreachable(pc); };
    const auto result = isolated::check_coverage("Training manager", totals, training_shape, reached, coverage::can_take);
    require(result == CoverageTotals{32, 6129, 5421, 545, 1005, 389}, "incomplete training coverage");
}
} // namespace cm::checks::training
