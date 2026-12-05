// 0x10211e70: the world's measures of the person (trend, form), the judge's own estimates and the
// overall average that becomes the modifier (match_man_rating_c_detail.hpp).
#include "match_man_adapter.hpp"
#include "match_man_rating_c_detail.hpp"

namespace cm::aot::match_man::placement {

// Flag 4: the world's measure (0x10303560, 5 / 0x12) of the player scaled by the pool.
void Placement::flag_4_measure() {
    flag_4 = flags & bit(0x1d);
    c.put32(at(at::flag_4), flag_4);
    if (!flag_4 || !in_people_table()) return;
    c.set_f(1, F(0x8));  // 0x10303560 reads f1
    call(0x10303560, 0x10212d64, {c.u32(world()), data, 5, 0x12});
    const i32 value = i32(truncate(0x90, fp.fmul(D(0xc0), c.f(1))));
    if (value != 0) {
        total += reg(value);
        ++count;
    }
}

// Flags 0x80 and 0x100: the judge's own ability estimate (0x10219e40, as current, then as potential) joins
// the total. The second recomputes the running estimate first (a quarter of the person's own potential
// when the club is the person's), and the person's attributes lower it.
std::optional<i32> Placement::judged_estimates() {
    const auto judged_ability = [&](u32 kind, u32 back) {
        c.set(3, judge);
        c.set(4, person);
        c.set(5, club);
        c.set(6, kind);
        c.set(7, reg(estimate));
        publish();
        match_man::call(c, appraisal::callee::judged_ability, back);
        return c.r(3);
    };
    if (wants(bit(0x18))) {
        if (counted() != 0) store_estimate(divw(i32(total * 50), counted()));
        store_judged(i32(judged_ability(2, 0x10212dc4)));
        const bool checked = floor_set;
        ++count;
        total += reg(judged);
        if (checked && floor_fails(true)) return rejected;
    }
    alt_role = flags & bit(0x17);
    if (!alt_role) return std::nullopt;
    if (counted() != 0) {
        const u32 found = call(0x10082f20, 0x10212e20, {c.u32(c.toc(-0x7b7c)), person});
        c.put32(c.toc(-0x7b78), found);
        const u32 found_club = found ? c.u32(c.toc(-0x7be8)) + c.u32(found + 4) * 0x248 : 0;
        if (found_club == club) {
            const i32 quotient = divw(i32(total * 25), counted());
            const u32 own = c.u32(person + appraisal::person::player);
            store_estimate(i32(reg(quotient) + reg(c.i16(own + 6) * 25)));
        } else {
            store_estimate(divw(i32(total * 50), counted()));
        }
    }
    const u32 answer = judged_ability(1, 0x10212ea8);
    i32 value = i32(answer);
    if (judged > -1 && s16(answer) < judged) value = judged;
    // Attributes of the person's own player data lower the estimate (a low 0x1b, a low 0x36).
    if (const u32 own = c.u32(person + appraisal::person::player)) {
        const i32 first = s8(c.u8(own + 0x1b));
        if (first < 6) value -= 10;
        else if (first < 0xa) value -= 5;
        const i32 second_value = s8(c.u8(own + 0x36));
        if (second_value < 6) value -= 15;
        else if (second_value < 0xa) value -= 10;
    }
    const bool checked = floor_set;
    ++count;
    total += reg(s16(reg(value)));
    if (checked && floor_fails(true)) return rejected;
    return std::nullopt;
}

// total += (the count) * (a * x - b) truncated, the count's words at 0x90 and the result at 0x98;
// `single` for the single-precision forms.
template <u32 Site>
void Placement::add_scaled(double a, double x, double b, bool single) {
    const double count_pair = pair(0x90, counted());
    const double mixed = fp.multiply_add<Site>(a, x, b);
    const double count_value = single ? fp.fsubs(count_pair, conversion()) : fp.fsub(count_pair, conversion());
    const double product = single ? fp.fmuls(mixed, count_value) : fp.fmul(mixed, count_value);
    total += reg(s8(truncate(0x98, product)));
}

// The noise mixed with the person's age in days: (0x2f8 * (0x300 - age) + noise * age) / 0x300.
template <u32 Site>
double Placement::narrow(double noise, i32 days) {
    const double first = fp.fsubs(pair(0x90, days), conversion());
    const double second_value = fp.fsubs(pair(0x98, days), conversion());
    const double flipped = fp.fsub(D(0x300), first);
    const double mixed = fp.fmuls(noise, second_value);
    return fp.frsp(fp.fdiv(fp.multiply_add<Site>(D(0x2f8), flipped, mixed), D(0x300)));
}

// The world's measure of the player's development (0x10303090) added in proportion to the count.
void Placement::trends() {
    if (!wants(bit(0xd)) || !in_people_table()) return;
    const i32 trend = s8(call(0x10303090, 0x10212f84, {c.u32(world()), data}));
    const double trend_value = fp.fsub(pair(0x90, trend), conversion());
    f31 = fp.frsp(fp.fdiv(trend_value, D(0x100)));
    if (inside_window({0x50, 0x70, 0x48, 0x10213030})) f31 = narrow<0x102130ec>(f31, appraisal::age_in_days(c, person));
    if (fcompare(f31, D(0x308)).greater) add_scaled<0x10213128>(D(0x310), f31, D(0x318), false);
    else if (fcompare(f31, D(0x178)).greater) add_scaled<0x1021317c>(D(0x320), f31, D(0x328), false);
}

// The judge's feel for the player's form (0x10303560, in three measures).
void Placement::form() {
    if (!wants(bit(0x1e)) || !in_people_table()) return;
    double f1 = F(0x20);
    // The judge's own estimate over 150: 0x20 plus the excess over 0x24, capped by 0x330 (single).
    const auto bounded = [&](i32 excess) {
        const double scaled = fp.fdivs(fp.fsubs(pair(0x90, excess), conversion()), F(0x24));
        const double sum = fp.fadds(F(0x20), scaled);
        double capped = D(0x330);
        if (!fcompare(capped, sum).less) capped = sum;
        f1 = fp.frsp(capped);
    };
    bool measured = false;
    if (counted() != 0) {
        const i32 average = divw(i32(total), counted());
        if (average > 0x96) {
            bounded(average - 0x96);
            measured = true;
        }
    }
    if (!measured && estimate > 0x96) bounded(estimate - 0x96);
    c.set_f(1, f1);  // 0x10303560 reads f1
    call(0x10303560, 0x1021329c, {c.u32(world()), data, 6, 0x12});
    f31 = c.f(1);
    // The world's own ratio (+0x10 over +0x18, or 1 for none).
    const auto ratio = [&](u32 object, double length) {
        return fcompare(length, D(0x178)).equal ? D(0x308) : fp.fdiv(c.f64(object + 0x10), length);
    };
    if (s8(age) > 0x21) {
        // Past 33 the form can improve by the world's ratio.
        const u32 object = c.u32(world());
        const double length = c.f64(object + 0x18);
        const double shift = D(0x338);
        if (fcompare(f31, fp.fadd(shift, ratio(object, length))).greater) f31 = fp.frsp(fp.fadd(shift, ratio(object, length)));
    }
    if (inside_window({0x40, 0x68, 0x38, 0x10213384})) {
        f31 = narrow<0x1021346c>(f31, appraisal::age_in_days(c, person));
        // Goalkeepers peak later: the threshold age is 34 plus a tenth of the goalkeeper rating (read through
        // the person's own player pointer here).
        const i32 threshold = magic_div(s8(c.u8(c.u32(person + appraisal::person::player) + 0xf)), 0x66666667, 2) + 0x22;  // / 10
        if (s8(age) > threshold) {
            const u32 object = c.u32(world());
            const double length = c.f64(object + 0x18);
            if (fcompare(f31, ratio(object, length)).greater) {
                const double single_ratio = fp.frsp(ratio(object, length));
                f31 = fp.multiply_add<0x102134e0>(f31, F(0x28), fp.fmuls(single_ratio, F(0x28)));
            }
        }
    }
    if (fcompare(f31, D(0x340)).greater) add_scaled<0x10213518>(F(0x2c), f31, F(0x30), true);
    else if (fcompare(f31, D(0x308)).greater) add_scaled<0x1021356c>(D(0x348), f31, D(0x248), false);
    else if (fcompare(f31, D(0x178)).greater) add_scaled<0x102135c4>(F(0x2c), f31, F(0x30), true);
    // The club's own player (or a countryman of its club's) is judged again with the club's bias.
    if (!club) return;
    const u32 person_club = c.u32(person + appraisal::person::club);
    if (club != person_club) {
        if (!person_club) return;
        if (c.u32(club + appraisal::club::nation) != c.u32(person_club + appraisal::club::nation)) return;
    }
    f31 = fp.frsp(fp.fmul(D(0x198), f31));
    c.set_f(1, f31);
    call(0x10303560, 0x10213638, {c.u32(world()), data, 1, 0x12});
    const double measure = c.f(1);
    if (fcompare(measure, D(0x308)).greater) {
        add_scaled<0x10213668>(D(0x320), measure, D(0x350), false);
    } else if (fcompare(measure, f31).less) {
        const double count_pair = pair(0x90, counted());
        const double scaled = fp.fdivs(fp.fmuls(F(0x34), measure), f31);
        const double count_value = fp.fsubs(count_pair, conversion());
        const double excess = fp.fsubs(scaled, F(0x34));
        total += reg(s8(truncate(0x98, fp.fmuls(count_value, excess))));
    }
    c.set_f(1, F(0x38));
    call(0x10303560, 0x10213700, {c.u32(world()), data, 6, 0x14});
    const double mixed = fp.multiply_add<0x10213718>(D(0xe0), c.f(1), D(0x358));
    const double count_value = fp.fsubs(pair(0x90, counted()), conversion());
    const double narrowed = fp.frsp(mixed);
    total += truncate(0x98, fp.fmuls(narrowed, count_value));
}

// The average of the judged abilities becomes the modifier: beyond 150 each point counts more (the
// pool's 0x20 per point over); then flag 8 adds the player's attribute 0x45 above ten.
void Placement::overall() {
    if (counted() != 0) {
        const i32 average = divw(i32(total), counted());
        modifier = reg(average);
        if (average > 0x96) {
            const double excess = fp.fsub(pair(0x90, average - 0x96), conversion());
            modifier = truncate(0x98, fp.multiply_add<0x10213784>(D(0x20), excess, D(0x360)));
        }
    }
    if (wants(bit(0x1c)) && in_people_table()) {
        const double rating = fp.fsub(pair(0x90, stat(0x45) - 10), conversion());
        modifier += truncate(0x98, fp.fmul(D(0x290), rating));
    }
}
}
