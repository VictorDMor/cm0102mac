// 0x10211e70: the components of the running estimate (`total` over `count`): the ratings, the match's
// form, the judge's own views, and the trends and form measures that scale it.
#include "match_man_adapter.hpp"
#include "match_man_rating_c_detail.hpp"

namespace cm::aot::match_man::placement {

std::optional<i32> Placement::averages() {
    if (wants(component::dated_current)) {
        count = 1;
        total = reg(magic_div(c.i16(data + 0xa), 0x51eb851f, 4));  // / 50
        if (inside_window({0x60, 0x78, 0x58, 0x102128f0})) {
            // Still developing: the estimate shrinks with the person's age in days.
            const i32 days = appraisal::age_in_days(c, person);
            const double age_value = fp.fsubs(pair(0x98, days), conversion());
            const double total_before = pair(0x90, i32(total));
            const double factor = fp.multiply_add<0x102129a0>(D(0x2f0), age_value, D(0x2e8));
            const double rounded = fp.frsp(factor);
            const double total_value = fp.fsubs(total_before, conversion());
            total = truncate(0xa0, fp.fmuls(total_value, rounded));
        }
        if (floor_set && floor_fails(false)) return rejected;
    }
    if (wants(bit(0x1b))) {
        const u32 nation = c.u32(person + appraisal::person::nation);
        const bool checked = floor_set;
        ++count;
        const i32 rating = c.i16(data + 0x8);
        const double reputation = fp.fsub(pair(0x98, c.i16(nation + 0xac)), conversion());
        const double ratio = fp.fdiv(reputation, D(0x140));
        const double rating_value = fp.fsub(pair(0x90, rating), conversion());
        const double divisor = fp.fmul(D(0x1b8), fp.fsub(D(0x78), ratio));
        total += truncate(0xa0, fp.fdiv(rating_value, divisor));
        if (checked && floor_fails(true)) return rejected;
    }
    if (wants(bit(0x1a))) {
        const bool checked = floor_set;
        ++count;
        total += reg(magic_div(c.i16(data + 0xc), 0x51eb851f, 4));  // / 50
        if (checked && floor_fails(true)) return rejected;
    }
    form_of_match();
    flag_4_measure();
    return judged_estimates();
}

// Flag 1, for a person on the side being played (`record`, not at fault in the flags word): the
// match's own view of the person, from the side's form, his stamina and his condition, as an offset
// `alt_role` (r22) that moves the total by one more component.
void Placement::form_of_match() {
    if (!wants(bit(0x1f)) || !record) return;
    if (player_flags & 1) return;
    const u32 match = c.u32(record + 0x1a4);
    second = match;
    alt_role = 0;
    const bool special = c.i16(match + 0x794c) == 0x1ef || human_manager_on_side(match);
    if (special && s8(c.u8(record)) < 0xb) alt_role = reg(-0x7d0);
    // The player's own condition byte: -1 asks for the match's clock, a value for the time since.
    const i32 mark = s8(c.u8(record + 0x19));
    const i32 clock = c.i16(c.u32(record + 0x1a4) + 0x7948);
    if (mark == -1) {
        const i32 minutes = magic_div(clock, 0x2e8ba2e9, 1);  // / 11
        const i32 left = (0x3c - minutes) * 0x96;
        alt_role += reg(left >= 0xbb8 ? 0xbb8 : left);
        if (s8(c.u8(data + 0xf)) > 1) alt_role += 0xdac;
        else if (i32(alt_role) < -0x7d0) alt_role = reg(-0x7d0);
    } else if (mark >= 0) {
        const i32 minutes = magic_div(clock, 0x2e8ba2e9, 1);  // / 11
        const i32 since = s8(reg(minutes - i32(c.u8(record + 0x1f))));
        if (since < 0x3c) alt_role = reg(since * 0x28) + alt_role - 0x960;
    }
    ++count;
    total += reg(magic_div(c.i16(record + 0x36) - i32(alt_role), 0x51eb851f, 4));  // / 50
}

// Whether the side's human manager is in a state the original's four calls ask about (a person of the
// last 16 of the people table with the flag at +0x6b, not disqualified by 0x10147e70, who is the
// side's own or answers 0x100c7d00 / 0x101481d0).
bool Placement::human_manager_on_side(u32 match) {
    const u32 index_byte = c.u8(record + 0x27);
    c.put8(at(at::side_index), index_byte);
    side_index = s8(index_byte);
    side_offset = reg(side_index * 0xd8);
    c.put32(at(at::side_offset), side_offset);
    side_record = match + side_offset;
    c.put32(at(at::side_record), side_record);
    const u32 manager = c.u32(side_record + 0x7acc);
    if (!manager) return false;
    const i32 id = c.i32(manager), people = c.i32(c.toc(-0x7be4));
    if (!(id >= people - 0x10 && id < people && s8(c.u8(manager + 0x6b)) != 0)) return false;
    if (s8(call(0x10147e70, 0x10212b98, {c.u32(c.toc(-0x7a54)), manager})) != 0) return false;
    if (s8(c.u8(match + side_offset + 0x7ac7)) == 0) return true;
    const u32 team = c.u32(match + 0x3118);
    if (s8(call(0x100c7d00, 0x10212bd8, {c.u32(team + (side_index != 0 ? 0x20 : 0x1c))})) != 0) return true;
    return s8(call(0x101481d0, 0x10212bf4, {c.u32(c.toc(-0x7a54)), c.u32(side_record + 0x7acc)})) != 0;
}
}
