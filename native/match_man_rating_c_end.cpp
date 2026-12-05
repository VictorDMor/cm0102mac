// 0x10211e70: the checks against the side, the relations with the club, the last adjustments, the result
// and the human manager's tail (match_man_rating_c_detail.hpp).
#include "match_man_adapter.hpp"
#include "match_man_rating_c_detail.hpp"

namespace cm::aot::match_man::placement {

// The side being played (the stack word 0x190) names the person as its captain (+0x40, +0x80000 for its
// next ones at +8, +0xc, +0x10), and a foreigner to the club's nation is worth less.
void Placement::side_and_nation() {
    if (wants(bit(0x12))) {
        const u32 side = c.u32(at(at::side));
        if (side && c.u32(side + 0x40) == person) modifier += 0x64;
    }
    if (wants(bit(7)) && club) {
        const u32 club_nation = c.u32(club + appraisal::club::nation);
        if (c.u32(person + appraisal::person::nation) != club_nation && c.u32(person + appraisal::person::second_nation) != club_nation)
            modifier -= 0x32;
    }
    if (wants(bit(0xc))) {
        if (const u32 side = c.u32(at(at::side))) {
            if (c.u32(side + 8) == person) modifier += 0x1e;
            else if (c.u32(side + 0xc) == person) modifier += 0x14;
            else if (c.u32(side + 0x10) == person) modifier += 0xa;
        }
    }
}

// The three calls that find the person's relation record and the share (a signed byte, in percent) of two
// counts in it; the value returned is 50 less half the share (nullopt when a call or the share ends the
// lookup). `relation` takes the first call's record, `judge_arg` (r20) keeps the share.
std::optional<i32> Placement::relation_share(u32 first_back, u32 second_back, u32 third_back) {
    relation = call(0x103ecb00, first_back, {c.u32(c.toc(-0x7b40)), person});
    if (!relation) return std::nullopt;
    const u32 found = call(0x10082f20, second_back, {c.u32(c.toc(-0x7b7c)), person});
    c.put32(c.toc(-0x7b78), found);
    const u32 found_club = found ? c.u32(c.toc(-0x7be8)) + c.u32(found + 4) * 0x248 : 0;
    if (s8(call(0x103ecef0, third_back, {c.u32(c.toc(-0x7b40)), person, found_club, 1})) == 0) return std::nullopt;
    const u32 second_count = c.u16(relation + 6), first_count = c.u16(relation + 4);
    if (second_count + first_count != 0) judge_arg = reg(s8(reg(divw(i32(first_count * 100), i32(first_count + second_count)))));
    const i32 percent = s8(judge_arg);
    if (percent >= 0x46) return std::nullopt;
    return 0x32 - half(percent);
}

// The side's match clock scales the relation's adjustment (single precision): r14 = r14 * (0 - clock / pool).
void Placement::scale_by_clock() {
    if (!record) return;
    const i32 clock = c.i16(c.u32(record + 0x1a4) + 0x7948);
    const double clock_value = fp.fsub(pair(0x88, clock), conversion());
    const double adjust_pair = pair(0x80, i32(adjust));
    const double ratio = fp.fsub(D(0x0), fp.fdiv(clock_value, D(0x420)));
    const double adjust_value = fp.fsubs(adjust_pair, conversion());
    adjust = truncate(0x90, fp.fmuls(adjust_value, fp.frsp(ratio)));
}

// Flag 0x10000: the relation record (the one looked up at the start) adds to the modifier by its kind byte
// (+0x60) and its mood; flag 0x20000: the kind alone, with the share. Both are then scaled by the match's
// clock; the first by the human manager's weight too.
void Placement::relations() {
    const auto mood = [&](u32 divisor, u32 cap) {
        const double mood_value = fp.fsub(pair(0x80, s8(c.u8(relation + 0x4c))), conversion());
        double chosen = D(cap);
        const double scaled = fp.fdiv(mood_value, D(divisor));
        if (!fcompare(chosen, scaled).less) chosen = scaled;
        adjust = truncate(0x88, chosen);
    };
    if (wants(bit(0xf))) {
        adjust = 0;
        judge_arg = 0;
        if (!relation) return;
        const u32 relation_flags = c.u32(relation + 0x50);
        if (relation_flags & 0x2808) mood(0x20, 0x408);
        else if (relation_flags) mood(0x80, 0x410);
        const u32 kind = c.u8(relation + 0x60) & 0xf;
        const auto add_share = [&](std::optional<i32> value) { if (value) adjust += reg(*value); };
        if (kind == 3) {
            if (wants(bit(8))) {
                adjust += 0xa;
            } else {
                const i32 diff = (s8(c.u8(relation + 0x45)) - s8(c.u8(relation + 0x46))) * 5;
                const double ceiling_value = fp.fsub(pair(0x80, ceiling), conversion());
                const double diff_pair = pair(0x88, diff);
                const double mixed = fp.multiply_add<0x102160cc>(D(0x80), ceiling_value, D(0x418));
                const double diff_value = fp.fsub(diff_pair, conversion());
                adjust += truncate(0x90, fp.fadd(mixed, diff_value));
                add_share(relation_share(0x102160f4, 0x1021610c, 0x1021614c));
            }
        } else if (kind > 3) {
            if (kind == 7) adjust -= 0x14;
        } else if (kind == 1) {
            adjust += 0x19;
            if (!wants(bit(8))) add_share(relation_share(0x10215f04, 0x10215f1c, 0x10215f5c));
        } else if (kind > 1) {
            adjust += 0xf;
            if (!wants(bit(8))) add_share(relation_share(0x10215fc4, 0x10215fdc, 0x1021601c));
        }
        scale_by_clock();
        if (c.u32(at(at::human))) {
            const double value = fp.fsub(pair(0x98, i32(adjust)), conversion());
            adjust = truncate(0xa0, fp.fmul(D(0x1c0), value));
        }
        modifier += adjust;
        return;
    }
    if (!wants(bit(0xe))) return;
    judge_arg = 0;
    if (relation) {
        const u32 kind = c.u8(relation + 0x60) & 0xf;
        if (kind >= 6) {
            adjust = kind == 8 ? 0x19u : 0u;
        } else if (kind >= 4) {
            adjust = 0x19;
        } else if (kind >= 1) {
            adjust = reg(-0x19);
            if (!wants(bit(8)))
                if (const auto value = relation_share(0x102162a4, 0x102162bc, 0x102162fc)) adjust = reg(-0x19 - *value);
        } else {
            adjust = 0;
        }
        scale_by_clock();
        modifier += adjust;
    }
    if (flag_800 != 0) return;
    // The game's opinion of the person: a very low one lowers the modifier by the pool's scale of it, a
    // high one (over 500) by another.
    if (ask_opinion(0x102163d8) < -0x3e8) {
        const double value = fp.fsub(pair(0x80, ask_opinion(0x102163f4)), conversion());
        modifier -= truncate(0x88, fp.multiply_add<0x1021641c>(D(0x428), value, D(0x348)));
    } else if (ask_opinion(0x10216444) > 0x1f4) {
        const double value = fp.fsub(pair(0x80, ask_opinion(0x10216460)), conversion());
        modifier -= truncate(0x88, fp.multiply_add<0x10216488>(D(0x158), value, D(0x28)));
    }
}

// The last adjustments: caps (flag 0x100000), or the unrated player of a club (flag 4: a person of the
// table with no club under 5000, or his club's other record scaled), the people table's bound, and the
// club's own player raised.
void Placement::ending() {
    if (wants(bit(0xb))) {
        const i32 capped = i32(c.u8(person + appraisal::person::byte_5e)) * 5;
        modifier -= reg(capped >= 0x32 ? 0x32 : capped);
    } else if (flag_4 != 0 && in_people_table()) {
        const u32 person_club = c.u32(person + appraisal::person::club);
        if (!person_club) {
            if (c.i16(data + 8) < 0x1388) modifier -= 0x1e;
        } else if (const u32 record_of_club = c.u32(person_club + 0x30)) {
            const double value = fp.fsub(pair(0x80, c.i16(record_of_club + 0x18) - 0x10), conversion());
            modifier += truncate(0x88, fp.fmul(D(0x100), value));
        }
    }
    // A person beyond the people table with a club whose nation has a flag at +0x120 costs more.
    if (person && c.i32(person) >= c.i32(c.toc(-0x7be4)) && club) {
        const u32 nation = c.u32(club + appraisal::club::nation);
        if (nation && s8(c.u8(nation + 0x120)) != 0) {
            modifier -= 0x46;
            position -= 0x78;
        }
    }
    if (c.u32(person + appraisal::person::club) == club) {
        // The club's own player: the modifier is raised to 0x2d8 times itself or five more.
        const i32 value = i32(modifier);
        const double current_pair = pair(0x88, value);
        const double raised_pair = pair(0x80, value + 5);
        const double current = fp.fsub(current_pair, conversion());
        double chosen = fp.fmul(D(0x2d8), current);
        const double raised = fp.fsub(raised_pair, conversion());
        if (fcompare(raised, chosen).greater) chosen = fp.fsub(pair(0x90, value + 5), conversion());
        modifier = truncate(0x98, chosen);
    }
}

// The result (r14): the position's value and the modifier: unmixed for the anchor flag, otherwise the two
// multiplied, added or scaled by what is left of 500 (a negative position); then the human manager's
// slot for the person raises or lowers it.
i32 Placement::finish() {
    if (i32(flags) == 0x800) adjust = position;
    else if (i32(position) < 0) adjust = (500 - modifier) * position;
    else if (i32(modifier) < 1) adjust = position + modifier;
    else adjust = position * modifier;
    const u32 human = c.u32(at(at::human));
    if (!human) return i32(adjust);
    relation = reg(role);
    if ((relation & 1) && !(player_flags & 1)) return i32(adjust);
    u32 entry_at = human;
    data = 0;
    for (; s8(data) < 0x10; entry_at += 8, ++data) {
        if (c.i32(person) != c.i32(entry_at)) continue;
        bool strong = false;
        if (s8(data) < 0xb) {
            if (s8(call(0x10149df0, 0x102166a8, {c.u32(c.toc(-0x7a54)), 2, c.u32(club + 0x90)})) == 0) {
                strong = true;
            } else {
                const i32 holder = c.i32(c.u32(at(at::human)) + u32(s8(data)) * 8 + 4);
                strong = i32(relation) == holder || holder == -1;
            }
        }
        const i32 weighted = i32(position * 200);
        i32 extra_value;
        if (strong) {
            extra_value = (weighted < 0x2710 ? 0x2710 : weighted) + 0x9c40;
            if (i32(adjust) < 0) adjust = 0;
        } else {
            extra_value = weighted < 0 ? 0 : weighted;
            if (i32(adjust) < 0) adjust = reg(half(i32(adjust)));
        }
        if (flag_800 == 0) {
            const i32 w = i32(worth);
            double ratio = fp.fdiv(fp.fsub(pair(0x80, w), conversion()), D(0x430));
            if (w < 0x251c) {
                ratio = fp.fmul(ratio, fp.fsub(pair(0x80, w), conversion()));
                if (w < 0x222e) ratio = fp.fmul(ratio, fp.fsub(pair(0x80, w), conversion()));
                else ratio = fp.fmul(ratio, D(0x140));
            } else {
                ratio = fp.fmul(ratio, D(0x430));
            }
            const double scaled = fp.fdiv(ratio, D(0x1a8));
            const double extra_pair = fp.fsub(pair(0x80, extra_value), conversion());
            const double shifted = fp.fsub(scaled, D(0x0));
            extra_value = i32(truncate(0x88, fp.fmul(extra_pair, shifted)));
        }
        if (extra_value > 0) adjust += reg(extra_value);
        break;
    }
    return i32(adjust);
}
}
