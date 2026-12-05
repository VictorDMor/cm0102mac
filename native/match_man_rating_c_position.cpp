// 0x10211e70: the value of the place's role (and of the alternative role in the place's rating
// halfword), match_man_rating_c_detail.hpp.
#include "match_man_rating_c_detail.hpp"
#include <algorithm>

namespace cm::aot::match_man::placement {
// The table of values by rating (TOC -0x5288) at the signed byte `index`.
static u32 value_at(Cpu& c, i32 index) { return appraisal::value_of_rating(c, c.toc(-0x5288), index); }

// The first role's position value, added to `position`: goalkeepers by the square of their rating,
// outfield roles by a rating (or the best of a few), with the player's flags (0xd4) deciding a bad fit.
// Roles are bit masks: 0x800 and 0x80 (the original tests them as bits 0x14 and 0x18) choose the
// sweeper-like rating of a pair.
void Placement::position_value() {
    if (role & 1) {
        const i32 keeping = stat(0xf);
        position = reg(keeping * keeping) + position - 0x12c;
        return;
    }
    if (player_flags & 1) {
        position -= 200;
        return;
    }
    const auto add = [&](i32 index) { position += value_at(c, index); };
    constexpr i32 paired = bit(0x14) | bit(0x18);
    if (role & 2) { add(stat(0x10)); return; }
    if (role & 4) { add(stat(0x11)); return; }
    if (role == 8) {
        // The best of four neighbouring ratings.
        u32 best = stat_raw(0x16);
        for (const u32 offset : {0x11u, 0x12u, 0x13u}) {
            const u32 raw = stat_raw(offset);
            if (s8(raw) > s8(best)) best = raw;
        }
        add(s8(best));
    } else if (role & 8) {
        add(role & paired ? stat(0x16) : stat(0x12));
    } else if (role & 0x10) {
        if (role & paired) {
            const u32 first = stat_raw(0x13), second_raw = stat_raw(0x14);
            add(s8(s8(second_raw) > s8(first) ? second_raw : first));
        } else if (role == 0x10) {
            const u32 low = stat_raw(0x12), high = stat_raw(0x14), third = stat_raw(0x13);
            const u32 best = s8(high) > s8(low) ? high : low;
            add(s8(s8(best) > s8(third) ? best : third));
        } else {
            // The wing-back case: the last two ratings count five less.
            add(s8(reg(wing_back())));
        }
    } else if (role & 0x20) {
        if (role & paired) add(stat(0x14));
        else add(average_type(0xa0, 0xa8, 0x98, 0x90));
    } else if (role & 0x40) {
        add(stat(0x15));
    } else {
        position += 100;
    }
}

// The wing-back rating: the best of (rating 0x14 less 5), rating 0x13 and (rating 0x12 less 5), as a
// signed byte.
i32 Placement::wing_back() const {
    const i32 a = stat(0x14) - 5, b = stat(0x13), d = stat(0x12) - 5;
    i32 best = b;
    if (a > b) best = a;
    return best > d ? (a > b ? a : b) : d;  // not sign-extended (the table lookup extends it)
}

// The average-type value: the greater of the rating 0x14 and the pool's factor times the sum of the
// ratings 0x14 and 0x1a, truncated. The int-to-double words go to the stack slots the original uses:
// the sum's pair, the rating's pair, the rating's pair again, and the result's.
i32 Placement::average_type(u32 sum_at, u32 first_at, u32 again_at, u32 result_at) {
    const i32 first = stat(0x14), sum = first + stat(0x1a);
    const double sum_value = fp.fsub(pair(sum_at, sum), conversion());
    const double scaled = fp.fmul(D(0x210), sum_value);
    const double first_value = fp.fsub(pair(first_at, first), conversion());
    double chosen = scaled;
    if (fcompare(first_value, scaled).greater) chosen = fp.fsub(pair(again_at, first), conversion());
    return i32(truncate(result_at, chosen));
}

// The alternative role (the place's rating halfword, when it is not 0 and not the first role) gets its
// own value, assigned to `second`: fewer cases than the first (no best-of-four, one wing-back form).
void Placement::position_second() {
    const i32 alt = s16(alt_role);
    constexpr i32 paired = bit(0x14) | bit(0x18);
    if (alt & 1) {
        const i32 keeping = stat(0xf);
        second = reg(keeping * keeping - 0x12c);
    } else if (player_flags & 1) {
        second = reg(-200);
    } else if (alt & 2) {
        second = value_at(c, stat(0x10));
    } else if (alt & 4) {
        second = value_at(c, stat(0x11));
    } else if (alt & 8) {
        second = value_at(c, alt & paired ? stat(0x16) : stat(0x12));
    } else if (alt & 0x10) {
        second = value_at(c, s8(reg(wing_back())));
    } else if (alt & 0x20) {
        second = value_at(c, alt & paired ? stat(0x14) : average_type(0x98, 0x90, 0xa0, 0xa8));
    } else if (alt & 0x40) {
        second = value_at(c, stat(0x15));
    } else {
        second = 100;
    }
}

// What the role's upper bits add to a position value: the rating above ten in tens (some roles take the
// better of half of one rating and another, plus a third rating, less 20), or 100 for none of them.
i32 Placement::role_bonus(i32 mask) {
    const auto above_ten = [](i32 rating) { return (rating - 10) * 10; };
    if (mask & bit(0x13)) return above_ten(stat(0x1a));
    if (mask & bit(0x18)) return above_ten(stat(0x18));
    if (mask & bit(0x17)) return above_ten(std::max(half(stat(0x18)), stat(0x19))) + stat(0x30) - 20;
    if (mask & bit(0x16)) return above_ten(stat(0x19));
    if (mask & bit(0x15)) return above_ten(std::max(half(stat(0x17)), stat(0x19))) + stat(0x3b) - 20;
    if (mask & bit(0x14)) return above_ten(stat(0x17));
    return 100;
}
}
