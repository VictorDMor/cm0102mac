// 0x10211e70: the prologue's checks, the context it loads and the first components of the estimate
// (match_man_rating_c_detail.hpp).
#include "match_man_adapter.hpp"
#include "match_man_rating_c_detail.hpp"

namespace cm::aot::match_man::placement {

std::optional<i32> Placement::begin(u32 role_arg, u32 side_arg) {
    // The place's words and rating come from the caller's stack: r14 and r21 hold its two words, r22 the
    // halfword of the rating word (sign-extended).
    adjust = c.u32(at(at::place_first));
    second_word = c.u32(at(at::place_second));
    alt_role = reg(c.i16(at(at::place_rating) + 2));
    c.put16(at(at::judged), 0xffff);
    c.put8(at(at::has_floor), 0);
    c.put16(at(at::limit), 10000);
    c.put16(at(at::role), role_arg);
    c.put32(at(at::side), side_arg);
    c.put16(at(at::ceiling), 100);
    role = s16(role_arg);
    if (!person || !data) return rejected;
    return std::nullopt;
}

void Placement::load_context() {
    const u32 lookups = c.u32(c.toc(-0x7b7c));
    age = reg(s8(u32(c.i16(person + appraisal::person::age))));
    relation = lookups ? call(0x10082f90, 0x10211f38, {lookups, person, club}) : 0;
    flag_800 = flags & component::anchor;
    c.put32(at(at::flag_800), flag_800);
    // The game's own limits (0x101878d0) are asked unless the anchor flag alone is set.
    if (!flag_800 || (flags & bit(0xa)) || (flags & bit(0xf))) {
        limit = s16(call(0x101878d0, 0x10211f74, {c.u32(game()), person, 0}));
        c.put16(at(at::limit), reg(limit));
        ceiling = s16(reg(magic_div(limit, 0x51eb851f, 5)));  // / 100
        c.put16(at(at::ceiling), reg(ceiling));
    }
    // A human manager in the call (the last stack word) turns the floor into 0, in the caller's frame.
    if (c.u32(at(at::human))) c.put32(at(at::floor), 0);
    if (floor() > -1) {
        floor_set = true;
        c.put8(at(at::has_floor), 1);
    }
    // The judge: the side's (its record's +0x20, staff at +0x24), else the judge given, else the club's.
    const u32 side = c.u32(at(at::side));
    if (side) {
        staff = c.u32(side + 0x24);
        judge = c.u32(side + 0x20);
    } else if (judge_arg) {
        staff = c.u32(judge_arg + appraisal::person::staff);
        judge = judge_arg;
    } else {
        const u32 chosen = club ? c.u32(club + appraisal::club::default_judge) : 0;
        staff = chosen ? c.u32(chosen + appraisal::person::staff) : 0;
        judge = chosen;
    }
    c.put32(at(at::judge), judge);
    store_estimate(i32(call(appraisal::callee::estimate, 0x10212038, {person, judge, 0})));
    player_flags = call(appraisal::callee::rating_flags, 0x10212048, {data});
    c.put32(at(at::player_flags), player_flags);
    if (s16(player_flags) == 0) position = reg(-100);
}

// The alternative role (the place's rating halfword) counts when it is neither 0 nor the first role.
bool Placement::alt_applies() const { return s16(alt_role) != 0 && i32(alt_role) != role; }

// The value of the place's roles: the first role's value and bonus, the alternative role's own, blended
// as (2 * first + second) / 3. Flag 0x400 and 0x200 replace the first role's value and bonus by 100;
// the blend is skipped after the bonus's 100.
void Placement::position_values() {
    if (wants(bit(0x15))) {
        position += 100;
    } else {
        position_value();
        if (alt_applies()) position_second();
    }
    if (wants(bit(0x16))) {
        position += 100;
        return;
    }
    position += reg(role_bonus(role));
    if (!alt_applies()) return;
    second += reg(role_bonus(s16(alt_role)));
    // mulhw by 0x55555556 and the quotient's sign added: a division by 3.
    const i32 sum = i32(position * 2 + second);
    position = reg(sum / 3);
}
}
