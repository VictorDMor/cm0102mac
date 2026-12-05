// 0x10211e70: the player's worth on the market, and his fit with the judge's staff by role group
// (match_man_rating_c_detail.hpp).
#include "match_man_adapter.hpp"
#include "match_man_rating_c_detail.hpp"

namespace cm::aot::match_man::placement {

// The game's own opinion of the person's worth (0x10187650, the person's id): a high one lowers `worth`.
i32 Placement::ask_opinion(u32 back) { return s16(call(0x10187650, back, {c.u32(game()), c.u32(person)})); }

// The market's view: `worth` from the match form (a person on the side) or the limit, lowered by the
// game's opinion, then the worth turns the modifier (or, when low, ends the routine with the position
// scaled); a person withdrawn from the side (condition -2) ends it with -1000000.
std::optional<i32> Placement::market() {
    constexpr i32 withdrawn = -1000000;
    if (flag_800 == 0) {
        if (record) {
            if (s8(c.u8(record + 0x19)) == -2) return withdrawn;
            const double per_minute = double(c.f32(record + 0x5c));
            const double hours = fp.multiply_add<0x102150fc>(F(0x10), per_minute, double(c.f32(record + 0x50)));
            const i32 clock = c.i16(c.u32(record + 0x1a4) + 0x794c);
            worth = reg(s16(truncate(0x80, hours)));
            if (clock == 0x1ef) {
                const i32 raised = i32(worth) + 0x5dc;
                worth = reg(raised > 0x2710 ? 0x2710 : raised);
            }
        } else {
            worth = reg(limit);
        }
        if (!wants(bit(0xa)) && ask_opinion(0x10215154) > 0x3e8) worth -= reg(ask_opinion(0x10215170) - 0x1f4);
        if (i32(worth) < 0x1676) {
            const i32 result = i32(position * 100 + worth - 0x61a8);
            return i32(worth) >= 0xdac ? result : i32(reg(result) - 0x80000 + 0x5ee0);
        }
        if (place_has(0x8000) || (place_has(0x2000) && extra_has(0x100))) {
            const i32 value = i32(worth);
            const double first_pair = pair(0x80, value);
            const double again = pair(0x88, value);
            const double ratio = fp.fdiv(fp.fsub(first_pair, conversion()), D(0x140));
            worth = truncate(0x90, fp.fmul(ratio, fp.fsub(again, conversion())));
        }
        if (i32(worth) < 0x2328) modifier -= reg(0x118 - magic_div(i32(worth) * 3, 0x51eb851f, 5));  // / 100
        else modifier -= reg(magic_div(10000 - i32(worth), 0x51eb851f, 5));                           // / 100
        if (const u32 injury = call(0x1018c340, 0x10215290, {c.u32(game()), person})) {
            const i32 days = c.i16(injury + 0x30);
            modifier -= reg(days > 0xa ? days + 0x14 : days * 2);
        }
    }
    if (wants(bit(0xa))) {
        worth = reg(ceiling);
        bool lowered = false;
        if (i32(worth) >= 0x63 && stat(0x3c) > 0xe && stat(0x2d) < 8 && ask_opinion(0x102152fc) < 0x1f4) {
            modifier -= 200;
            lowered = true;
        }
        if (!lowered) modifier += reg(100 - i32(worth));
    }
    return std::nullopt;
}

// The player's fit with the judge's own staff (flag 0x1000, a role value of at least 100): a few small
// adjustments by the judge's coaching bytes, 0x100da050 / 0x100da0b0 scaling the modifier, then
// 0x100d9580 / 0x100d9520 and the role groups.
void Placement::staff_fit() {
    if (!wants(bit(0x13)) || !staff || !club || i32(position) < 0x64) return;
    if (s8(age) <= 0x17) modifier += scaled_term(0x80, staff_stat(0x42) - 10, 0x20, 0x88);
    if (s8(call(0x100da050, 0x1021538c, {person, club})) != 0) {
        // Held below 0x190 times itself or ten under (the smaller wins).
        const i32 value = i32(modifier);
        const double first = fp.fsub(pair(0x88, value), conversion());
        const double shifted_pair = pair(0x80, value - 10);
        double chosen = fp.fmul(D(0x190), first);
        const double shifted = fp.fsub(shifted_pair, conversion());
        if (fcompare(shifted, chosen).less) chosen = fp.fsub(pair(0x90, value - 10), conversion());
        modifier = truncate(0x98, chosen);
    } else if (s8(call(0x100da0b0, 0x10215404, {person, club})) != 0) {
        const i32 value = i32(modifier);
        const double first = fp.fsub(pair(0x88, value), conversion());
        const double shifted_pair = pair(0x80, value + 10);
        double chosen = fp.fmul(D(0x40), first);
        const double shifted = fp.fsub(shifted_pair, conversion());
        if (fcompare(shifted, chosen).greater) chosen = fp.fsub(pair(0x90, value + 10), conversion());
        modifier = truncate(0x98, chosen);
    }
    if (s8(call(0x100d9580, 0x10215478, {person, judge_arg})) != 0) {
        modifier -= 0x32;
    } else if (s8(call(0x100d9520, 0x10215494, {person, judge_arg})) != 0) {
        // 0x180 times the modifier, or twenty above it (the larger wins).
        const i32 value = i32(modifier);
        const double first = fp.fsub(pair(0x80, value), conversion());
        const double raised_pair = pair(0x88, value + 0x14);
        double chosen = fp.fmul(D(0x180), first);
        const double raised = fp.fsub(raised_pair, conversion());
        if (!fcompare(chosen, raised).greater) chosen = fp.fsub(pair(0x90, value + 0x14), conversion());
        modifier = truncate(0x98, chosen);
    }
    fit_groups();
    after_groups();
}

// The judge's coaching bytes (staff +0x2e..+0x3f) against the player's ratings, by the role's group
// (2 and 4, 8, 0x10, 0x20, 0x40; goalkeepers none): `age` (r23) becomes the sum of the group's terms,
// each a product over a constant (the compiler's multiply-high divisions, exact for the signed bytes).
// The original leaves r20, r21, r22 (the rating 0x44), r24 (1 unless the role has 0x80 or 0x800), r25, r27
// and r14 (the role) as below; the later phases read r14, r20 and r22.
void Placement::fit_groups() {
    const i32 d44 = stat(0x44), x = d44 - 10;
    alt_role = reg(d44);
    judge_arg = reg(x);
    const i32 s34 = staff_stat(0x34);
    const auto capped = [](i32 value) { return value >= 10 ? 10 : value; };  // `cmpwi r3,0xa; bge`: keep the 10
    const i32 t1 = capped(s34 * x / 3);
    const i32 t2 = capped(s34 * (s8(c.u8(person + appraisal::person::byte_67)) - 10) / 3);
    const i32 judge_byte = s8(c.u8(judge + 0x65)), product3 = judge_byte * (s8(c.u8(person + 0x65)) - 10);
    const i32 t3 = capped(product3 / 3);
    age = reg(t1 + t2 + t3);
    adjust = reg(role);
    if (role & 1) return;
    const i32 flag = role & (bit(0x14) | bit(0x18)) ? 0 : 1;
    total = reg(flag);
    const i32 s3a = staff_stat(0x3a), s3f = staff_stat(0x3f), s2e = staff_stat(0x2e);
    const i32 d32 = stat(0x32), d27 = stat(0x27), d28 = stat(0x28), d26 = stat(0x26), d43 = stat(0x43);
    i32 sum = i32(age) - 10;
    if (role & (4 | 2)) {
        sum += s3a * d32 / 40;
        sum += s3f * x / 8;
        sum += s2e * d27 / 350;
        sum += s2e * (d28 - 10) / 10;
        sum += s2e * d26 / 500;
        sum += s2e * d43 / 250;
        if (flag) sum += stat(0x2e) - 0xf;
    } else if (role & 8) {
        second_word = reg(s2e);
        count = reg(d43);
        second = 0x1b4f0000;
        sum += s3a * d32 / 40;
        sum += s3f * x / 6;
        sum += d27 / 15;
        sum += s2e * (d28 - 10) / 8;
        sum += s2e * d26 / 325;
        sum += s2e * d43 / 150;
        if (flag) sum += d44 - 0xf + stat(0x3e) / 15;
    } else if (role & 0x10) {
        second_word = reg(s3a * d32 / 60);
        judge_arg = reg(flag);
        sum += s3a * d32 / 60;
        sum += s3f * x / 6;
        sum += d27 / 10;
        sum += s2e * (d28 - 10) / 5;
        sum += s2e * d26 / 150;
        sum += s2e * d43 / 100;
        if (flag) sum += d44 - 0xf + stat(0x3e) / 15 + stat(0x37) / 15;
        else sum += stat(0x23) / 15;
    } else if (role & 0x20) {
        sum += s3a * d32 / 150;
        sum += s3f * x / 8;
        sum += d27 / 8;
        sum += s2e * (d28 - 10) / 4;
        sum += s2e * d26 / 150;
        sum += s2e * d43 / 75;
        if (flag) sum += stat(0x1a) - 0xf + d43 / 15;
        else sum += stat(0x23) / 15;
    } else if (role & 0x40) {
        second_word = u32((appraisal::mulhw(0x51eb851f, s3a * d32) >> 7) < 0 ? 1 : 0);
        judge_arg = reg(s2e * (d28 - 10));
        sum += s3a * d32 / 400;
        sum += s3f * x / 10;
        sum += d27 / 5;
        sum += s2e * (d28 - 10) / 3;
        sum += s2e * d26 / 175;
        sum += s2e * d43 / 200;
        if (flag) {
            sum += d27 / 15;
            sum += stat(0x33) / 15;
            sum += stat(0x40) - 10 + stat(0x36) - 10;
            if (d26 > 0x1e && stat(0x36) > 0xf) sum += stat(0x1b) * ((d26 / 3) * stat(0x36)) / 1500;
        }
    } else {
        return;
    }
    age = reg(sum);
}

// After the groups: the player's own flag 0x40 with a role of 0x40 adds the judge's byte 0x33 over the
// two ratings, and the sum scales the modifier, bounded to -80..80.
void Placement::after_groups() {
    if ((player_flags & 0x40) && (role & 0x40)) {
        const i32 product = stat(0x2e) * stat(0x36);
        age += reg(staff_stat(0x33) * (product - 200) / 500);
    }
    if (i32(age) == 0) return;
    const double modifier_value = fp.fsub(pair(0x88, i32(modifier)), conversion());
    const double sum_pair = pair(0x80, i32(age));
    const double scaled = fp.multiply_add<0x10215d0c>(D(0x400), modifier_value, D(0x0));
    const double sum_value = fp.fsub(sum_pair, conversion());
    const i32 bound = i32(truncate(0x90, fp.fmul(sum_value, scaled)));
    modifier += reg(bound < -0x50 ? -0x50 : bound > 0x50 ? 0x50 : bound);
}
}
