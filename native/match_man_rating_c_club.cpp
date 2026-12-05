// 0x10211e70: what the club and the person's age do to the modifier (the club factor, the age scaling)
// and the person's development (match_man_rating_c_detail.hpp).
#include "match_man_adapter.hpp"
#include "match_man_rating_c_detail.hpp"

namespace cm::aot::match_man::placement {

// modifier = trunc(pool[offset] * modifier): the conversion words at 0x80, the result at 0x88.
void Placement::scale_modifier(u32 pool_offset) {
    const double value = fp.fsub(pair(0x80, i32(modifier)), conversion());
    modifier = truncate(0x88, fp.fmul(D(pool_offset), value));
}

// modifier = trunc(modifier * factor) in single precision steps (fsubs, fmuls).
void Placement::scale_single(double factor) {
    const double value = fp.fsubs(pair(0x80, i32(modifier)), conversion());
    modifier = truncate(0x88, fp.fmuls(value, factor));
}

// By the person's age and his caps (the byte at +0x5e): the modifier is scaled down for the old, the unused
// and the unfit, and set to 5 for those who have played too much.
void Placement::scale_by_age() {
    const i32 years = s8(age);
    const u32 caps = c.u8(person + appraisal::person::byte_5e);
    if (years > 0x22) {
        if (caps == 0) scale_modifier(0x1c0);
        else if (caps < 8) scale_modifier(0x210);
        else if (years > 0x23 && caps < 0x19) scale_modifier(0x380);
        else if (caps < 0xf) scale_modifier(0x190);
        else if (caps < 0x23) scale_modifier(0x370);
    } else if (years > 0x1b) {
        if (caps == 0) scale_modifier(0x210);
        else if (caps < 8) scale_modifier(0x380);
        else if (caps < 0xf) scale_modifier(0x290);
    } else if (years > 0x18) {
        if (caps == 0) scale_modifier(0x380);
        else if (caps < 8) scale_modifier(0x190);
        else if (caps < 0xf) scale_modifier(0x370);
        else if (caps > 0x14) modifier = 5;
    } else if (years > 0x15) {
        if (caps == 0) scale_modifier(0x370);
        else if (caps < 6) scale_modifier(0x198);
        else if (caps < 0xa) scale_modifier(0x378);
        else if (caps > 0x14) modifier = 5;
    } else if (caps > 0xa) {
        modifier = 5;
    }
}

// The club's reputation against the person's club's, the relation's rating (the byte at +0x44) and the
// person's age decide a factor for the modifier (single precision), narrowed again for goalkeepers.
void Placement::club_factor() {
    if (!relation || !club || !wants(bit(6)) || !in_people_table()) return;
    const u32 person_club = c.u32(person + appraisal::person::club);
    if (!person_club) {
        // A free agent for more than 60 days: the modifier scaled by the pool's factor.
        const i32 days = i32(call(appraisal::callee::date_days, 0x102140bc,
                                  {c.toc(appraisal::slot::date), c.u32(person + appraisal::person::birth_day),
                                   c.u32(person + appraisal::person::birth_day + 4)}));
        if (days > 0x3c) scale_modifier(0x190);
        scale_by_age();
        return;
    }
    const i32 years = s8(age);
    const i32 person_reputation = c.i16(person_club + appraisal::club::reputation);
    const i32 club_reputation = c.i16(club + appraisal::club::reputation);
    const i32 floor_reputation = person_reputation - 0x4e2;
    const auto narrowed = [&](double& factor, u32 offset) { factor = fp.frsp(fp.fmul(D(offset), factor)); };
    const auto goalkeeper_narrowing = [&](double& factor, i32 bound) {
        if (c.u8(data + 0xf) != 0x14) return;
        if (years < 0x12) narrowed(factor, 0x190);
        else if (years < bound) narrowed(factor, 0x370);
        else narrowed(factor, 0x378);
    };
    if (club_reputation > floor_reputation) {
        const i32 relation_rating = s16(reg(s8(c.u8(relation + 0x44)) + 100));
        if (relation_rating < 0x7d) {
            double f2 = F(0x3c);
            if (s16(reg(club_reputation)) != 0) {
                f2 = F(0x40);
                const double floor_value = fp.fsubs(pair(0x80, floor_reputation), conversion());
                const double reputation_value = fp.fsubs(pair(0x88, club_reputation), conversion());
                const double quotient = fp.fdivs(floor_value, reputation_value);
                const double rating_value = fp.fsubs(pair(0x90, relation_rating), conversion());
                const double product = fp.fmuls(quotient, rating_value);
                f2 = fp.fmuls(f2, product);
                if (fcompare(f2, D(0x0)).greater) f2 = F(0x44);
                else if (fcompare(f2, D(0x190)).less) f2 = F(0x3c);
            }
            if (years > 0x22) narrowed(f2, 0x190);
            else if (years > 0x1e) narrowed(f2, 0x370);
            else if (years > 0x1b) narrowed(f2, 0x378);
            goalkeeper_narrowing(f2, 0x14);
            scale_single(f2);
        }
    } else {
        const i32 relation_rating = s8(c.u8(relation + 0x44));
        if (relation_rating < 0x19 && years > 0x1e) {
            double f2;
            if (years > 0x25) f2 = F(0x28);
            else if (years > 0x22) f2 = F(0x3c);
            else f2 = F(0x48);
            // Never true: the branch already requires an age above 30 (the original's dead code, kept).
            if (club_reputation > 0x1482 && years < 0x14) {
                if (relation_rating < -0x4b) f2 = F(0x28);
                else if (relation_rating < -0x19) f2 = F(0x4c);
                else if (s16(reg(relation_rating)) < 0) f2 = F(0x48);
            }
            goalkeeper_narrowing(f2, 0x15);
            scale_single(f2);
        }
    }
    if (s8(call(0x100d3040, 0x1021437c, {person, 0})) != 0) scale_modifier(0x378);
    scale_by_age();
}

namespace {
// The jump table at TOC -0x528c holds the code address of each case of the nation bias (0 to 9):
// 0x10215044 for case 0 down to 0x10214c0c for case 9, the original's reverse order. The factors by which
// each case scales the modifier for a nation of region 14 and for the others.
struct NationFactor { u32 region_14, other; };
constexpr NationFactor nation_factors[10] = {{0x3f8, 0x3f0}, {0x3f0, 0x3e8}, {0x3e8, 0x3e0}, {0x3e0, 0x3d8}, {0x3d8, 0x3d0},
                                             {0x3d0, 0x3c8}, {0x3c8, 0x3c0}, {0x3c0, 0x3b8}, {0x3b8, 0x3a8}, {0x3a8, 0x3b0}};
constexpr u32 region_offset = 0x118;
}

// The person's development: the injury and the club's own ban on the age (a person older than 40 or 42
// is worth -1000000), the age's cost, the sum of half of each of ten ratings, and the nation's bias.
std::optional<i32> Placement::development() {
    constexpr i32 withdrawn = -1000000;
    if (!wants(bit(0x11))) return std::nullopt;
    if (const u32 injury = call(0x1018c340, 0x1021477c, {c.u32(game()), person})) modifier -= reg(c.i16(injury + 0x34));
    const u32 id = c.u32(person);
    const u32 marks = c.u8(c.u32(c.toc(-0x7b9c)) + id * 100 + 12);
    const i32 years = s8(age);
    if ((marks >> 2) & 3) {
        if (years > 0x28) return withdrawn;
        modifier -= years > 0x22 ? 0x4b : 0x19;
        if (s8(c.u8(c.u32(person + appraisal::person::player) + 0x3c)) < 0xa) modifier -= 0x32;
    }
    if (years > 0x2a) return withdrawn;
    // The age's cost: past 34 unless the player's flags word has bit 1 (which makes the young cost
    // instead), then past 32 for a role of 0x40.
    const bool flagged = (player_flags & 1) != 0;
    bool charged = false;
    if (years > 0x22 && !flagged) {
        modifier -= reg((years - 0x22) * 10);
        charged = true;
    }
    if (!charged && years < 0x17 && flagged) {
        modifier -= reg((0x17 - years) * 10);
        charged = true;
    }
    if (!charged && years > 0x20 && (role & 0x40)) modifier -= reg((years - 0x20) * 5);
    if (alt_role != 0) {
        const i32 bound = flagged ? 0x1d : 0x19;
        const double count_value = fp.fsub(pair(0x80, counted()), conversion());
        const double decay = fp.multiply_add<0x102148b4>(D(0x388), count_value, D(0x368));
        if (years > bound && fcompare(decay, D(0x178)).greater) {
            const double past = fp.fsub(pair(0x80, years - bound), conversion());
            modifier -= truncate(0x88, fp.fmul(decay, past));
        }
    }
    if (!(role & 1)) halves_of_ratings();
    nation_bias();
    return std::nullopt;
}

// The sum of half of each of the ratings 0x10..0x19 (signed bytes, halved toward zero): above 35 the
// excess over 20, squared, in 250ths, raises the modifier. The compiler's register use clobbers r24 and
// r25 (total and count); the sign bits go through the stack words 0xd8..0xf0.
void Placement::halves_of_ratings() {
    i32 s[0x1a];
    for (u32 n = 0x10; n < 0x1a; ++n) s[n] = stat(n);
    c.put32(at(0xd8), u32(sign_bit(s[0x13])));
    c.put32(at(0xdc), u32(sign_bit(s[0x14])));
    c.put32(at(0xe0), u32(sign_bit(s[0x16])));
    c.put32(at(0xe4), u32(sign_bit(s[0x15])));
    c.put32(at(0xe8), u32(sign_bit(s[0x18])));
    c.put32(at(0xec), u32(sign_bit(s[0x17])));
    c.put32(at(0xf0), u32(sign_bit(s[0x19])));
    i32 sum = 0;
    for (u32 n = 0x10; n < 0x1a; ++n) sum += half(s[n]);
    total = reg(s[0x19]);
    count = u32(sign_bit(s[0x12]));
    if (sum > 0x23) {
        const i32 over = sum - 0x14;
        modifier += reg(i32(reg(over) * reg(over)) / 250);  // mulhw by 0x10624dd3, srawi 4
    }
}

// The player's adaptability (attribute 0x2f), and for a club of another region than the person's nation
// 0x103092f0's opinion of the move, the person's caps and one case of the jump table scale the modifier.
void Placement::nation_bias() {
    modifier += scaled_term(0x80, stat(0x2f) - 10, 0x20, 0x88);
    const u32 club_nation = c.u32(club + appraisal::club::nation);
    if (!club_nation) return;
    const u32 nation = c.u32(person + appraisal::person::nation);
    const u32 club_region_raw = c.u8(club_nation + 0x119);
    if (s8(club_region_raw) == s8(c.u8(nation + 0x119))) return;
    // r6: the club's region byte (`lbz r6,0x119(r4)`), which 0x103092f0 reads.
    i32 opinion = s8(call(0x103092f0, 0x10214ad0, {c.u32(world()), person, club, club_region_raw, 1}));
    if (alt_role != 0) {
        const i32 base_age = half(s8(c.u8(person + appraisal::person::byte_61)));
        const i32 offset = s8(reg(s8(age) - base_age + 5));
        const double opinion_value = fp.fsub(pair(0x80, opinion), conversion());
        const double offset_value = fp.fsub(pair(0x88, offset), conversion());
        double chosen = fp.multiply_add<0x10214b34>(D(0x398), offset_value, D(0x390));
        if (fcompare(opinion_value, chosen).greater) chosen = fp.fsub(pair(0x90, opinion), conversion());
        opinion = i32(truncate(0x98, chosen));
    } else {
        const double modifier_value = fp.fsub(pair(0x88, i32(modifier)), conversion());
        const double bound = fp.multiply_add<0x10214b94>(D(0x3a0), modifier_value, D(0x100));
        const double opinion_value = fp.fsub(pair(0x80, opinion), conversion());
        if (fcompare(opinion_value, bound).less) opinion = i32(truncate(0x80, bound));
    }
    const u32 caps = c.u8(person + appraisal::person::byte_5e);
    if (caps != 0) {
        const i32 reputation = c.i16(c.u32(person + appraisal::person::nation) + 0xac);
        if (reputation + i32(caps * caps) > 0x1388) {
            const i32 clipped = s8(reg(opinion));
            opinion = s8(reg(clipped > 5 ? clipped : 5));
        }
    }
    const u32 chosen_case = reg(s8(reg(opinion)));
    if (chosen_case > 9) return;
    // The jump lands on case `chosen_case`'s code; the table is constant data.
    const u32 region = c.u8(c.u32(person + appraisal::person::nation) + region_offset);
    scale_modifier(region == 14 ? nation_factors[chosen_case].region_14 : nation_factors[chosen_case].other);
}
}
