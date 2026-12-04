// MATCH_OFFICIAL.CPP, the foul judgement 0x1021c260 (5,864 instructions), native-first.
//
// The routine decides, for a contact by an `actor` against a `target` of kind `contact`, whether the referee punishes it and how
// hard. It writes three bytes through its out pointers: `harm` (the severity, which the default ending turns into an effect on the
// target), `kind` (the foul's class) and `hurt` (whether the contact hurt the target), and answers 0 (no foul), 1, or 7.
// Shape of the original: a prefix of 813 instructions (the referee's mood, the strictness it keeps, the modifier `f31` every case
// scales), a jump through the 98-word table at TOC -0x526c on the contact byte (indexes 0..0x61; anything else, and the 76 indexes
// the table sends to 0x10221d4c, take the default), the case bodies, and the default ending that all of them reach. The case bodies
// follow two templates, written here once each as `Row`s of the per-case table below (the numbers come from the listing by
// .local/rewrites/match_readers/block3/*.py; match_readers_checks runs every contact value on real actors against the original):
// - a gate: a draw below f30, which is `constant * f31` (scaled gates: the draw must not be 0) or `constant / f31` (divided gates: it
//   must be 0), after which a foul body draws a severity from the actor's rating and adds it to `harm`;
// - then the tail: nothing, a reduction of `harm` by a draw below it (when the match's level is low enough), or `harm` raised by
//   the target's skill band.
// 19 (with 33 and 34) has a body of its own. Names for what the original leaves unnamed are inferred from how the bytes are used.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module MATCH_OFFICIAL.CPP`, ref-week: no reader of this routine's bytes): the
// frame is the original's (0xc0 bytes, r15..r31, f30 and f31 saved) so the callees' own frames fall where the original's do; every
// local is native and nothing else is filled. Registers and FPSCR follow the original: every floating-point operation runs through
// `Fpu` in the original's order.
#include "match_official.hpp"
#include "match_official_detail.hpp"
#include "guest_fpu.hpp"
#include "guest_values.hpp"
#include "match_eng_advance.hpp"
#include "match_eng_team_b.hpp"
#include "match_pl.hpp"
#include <array>
#include <bit>

namespace cm::aot::match_official {
namespace {
using guest::Fpu;
using guest::Frame;
using detail::biased;
using detail::low_word;
using detail::oriented_remainder;
using detail::Pool;

namespace field {
inline constexpr std::uint32_t referee_match = 0, referee_competition = 4, referee_strictness = 8;  // halfword
inline constexpr std::uint32_t competition_attack = 0x24, competition_tier = 0x25;  // signed bytes
inline constexpr std::uint32_t competition_trait = 0x27, competition_rating = 0x28;                                   // signed bytes
inline constexpr std::uint32_t match_level = 0x7948, match_fixture = 0x3118, match_side_bytes = 0x1c6, match_bands = 0xe049;
inline constexpr std::uint32_t fixture_record = 0x14, band_size = 0x36;
inline constexpr std::uint32_t actor_rating = 0x14, actor_edge = 0x24, actor_side = 0x27, actor_penalty = 0x32;  // bytes; a halfword
inline constexpr std::uint32_t target_penalty = 0x32, target_record = 0x6c, target_marker = 0x1ac, target_count = 0x102;
inline constexpr std::uint32_t record_skill = 0x68;  // signed byte
}
// The unit's table of doubles (TOC -0x5264). The rows below name their entries by offset (value in the comment).
namespace table {
inline constexpr std::uint32_t scale = 0x00, bias = 0x08, one = 0x10, one_and_half = 0x18, ten = 0x20, twenty = 0x28, three = 0x30,
                               half = 0x38, six = 0x40, tenth = 0x48, zero = 0x50, five = 0xa8;
}
namespace toc {
inline constexpr std::int32_t constants = -0x5264, rules = -0x7b54;
}
constexpr std::uint32_t power = 0x10780fc0, friendly = 0x10494d20;
constexpr std::uint8_t no_floor = 0xff;

enum class Tail : std::uint8_t { no_tail, reduce, skills };
// What can send a contact to its body when the gate says no, or take it away after the gate says yes.
enum class Detour : std::uint8_t {
    no_detour,
    goal_area,     // gate passed: an actor in the goal area gets no body unless a draw is a multiple of `modulus`
    role_nonzero,  // gate failed: a target in role 1 still gets the body unless a draw is a multiple of `modulus`
    role_zero,     // gate failed: a target in role 1 still gets the body when a draw is a multiple of `modulus`
};
// One case body of the jump table. `gate_site`, `detour_site`, `body_site` and `tail_site` are the addresses of the original's pooled
// draws (the pool's refill is called from there and the wide draw's second level 0x1021b2a0 from a fixed distance after it).
struct Row {
    std::uint32_t entry;                // the body's code in the original (the table's target; documentation and audit)
    bool divided = false;               // f30 = constant / f31 and a draw of 0 passes; else f30 = constant * f31 and a draw other than 0 passes
    std::uint8_t gate_constant = 0;
    std::uint8_t floor = no_floor;      // scaled gates: f30 is raised to this entry first
    std::int16_t penalty = 0;           // scaled gates: taken off the actor's halfword +0x32 before the draw
    std::uint32_t gate_site = 0;
    Detour detour = Detour::no_detour;
    std::uint8_t modulus = 0;
    std::uint32_t detour_back = 0, detour_site = 0;  // the typed call's return address (goal area or role), then the draw's site
    std::int32_t bound_extra = 0;       // the body draws below the actor's rating plus this
    bool tiered = false;                // the severity adds the referee's tier
    std::int8_t addition = 0;           // and this
    std::uint8_t kind = 0;              // written to the kind byte
    std::int32_t result = 1;            // what the routine answers when the body ran
    std::uint32_t body_site = 0;
    Tail tail = Tail::no_tail;
    std::int8_t level = 0;              // reduce: only while the match's level is below this
    std::array<std::int8_t, 3> bands{}; // skills: harm added for a target skill of 1, below 6, below 10
    std::uint32_t tail_site = 0;
};
using enum Tail;
using enum Detour;
// Scaled gates, then divided gates. Doubles: 0x20 10.0, 0x28 20.0, 0x40 6.0, 0x58 14.0, 0x60 50.0, 0x68 100.0, 0x70 2.0, 0x78 500.0,
// 0x80 1000.0, 0x98 150.0, 0xa0 10000.0.
constexpr Row row_42{.entry = 0x1021cf18, .gate_constant = 0x40, .penalty = 4, .gate_site = 0x1021cf40, .addition = 4, .kind = 4,
                     .body_site = 0x1021d0ec, .tail = reduce, .level = 10, .tail_site = 0x1021d26c};
constexpr Row row_43{.entry = 0x1021d3bc, .gate_constant = 0x58, .penalty = 3, .gate_site = 0x1021d3e4, .addition = 3, .kind = 4,
                     .result = 7, .body_site = 0x1021d590, .tail = reduce, .level = 15, .tail_site = 0x1021d710};
constexpr Row row_44{.entry = 0x1021d860, .gate_constant = 0x20, .floor = 0x60, .penalty = 12, .gate_site = 0x1021d89c,
                     .bound_extra = 20, .tiered = true, .addition = 9, .kind = 10, .body_site = 0x1021da48, .tail = skills,
                     .bands = {3, 2, 1}};
constexpr Row row_45{.entry = 0x1021dc18, .gate_constant = 0x28, .penalty = 4, .gate_site = 0x1021dc40, .detour = goal_area,
                     .modulus = 18, .detour_back = 0x1021dde0, .detour_site = 0x1021dde8, .tiered = true, .addition = 4, .kind = 7,
                     .body_site = 0x1021de5c, .tail = reduce, .level = 6, .tail_site = 0x1021dfe0};
constexpr Row row_46{.entry = 0x1021e130, .gate_constant = 0x40, .penalty = 1, .gate_site = 0x1021e158, .detour = role_nonzero,
                     .modulus = 100, .detour_back = 0x1021e2fc, .detour_site = 0x1021e308, .tiered = true, .addition = 1, .kind = 4,
                     .body_site = 0x1021e37c, .tail = reduce, .level = 10, .tail_site = 0x1021e500};
constexpr Row row_47{.entry = 0x1021e650, .gate_constant = 0x20, .floor = 0x68, .penalty = 9, .gate_site = 0x1021e68c, .tiered = true,
                     .addition = 9, .kind = 5, .body_site = 0x1021e838, .tail = skills, .bands = {5, 3, 1}};
constexpr Row row_95{.entry = 0x1021ea08, .gate_constant = 0x20, .penalty = 12, .gate_site = 0x1021ea30, .bound_extra = 7, .tiered = true,
                     .addition = 3, .kind = 5, .body_site = 0x1021ebdc};
constexpr Row row_96{.entry = 0x1021ed48, .gate_constant = 0x28, .penalty = 25, .gate_site = 0x1021ed70, .bound_extra = 20, .tiered = true,
                     .addition = 9, .kind = 5, .body_site = 0x1021ef1c, .tail = skills, .bands = {5, 3, 1}};
constexpr Row row_97{.entry = 0x1021f0ec, .gate_constant = 0x70, .penalty = 25, .gate_site = 0x1021f114, .tiered = true, .addition = 20,
                     .kind = 5, .body_site = 0x1021f2c0};
constexpr Row row_48{.entry = 0x1021f42c, .gate_constant = 0x78, .penalty = 100, .gate_site = 0x1021f454, .tiered = true, .addition = 20,
                     .kind = 11, .body_site = 0x1021f600};
constexpr Row row_49{.entry = 0x1021f76c, .gate_constant = 0x80, .penalty = 200, .gate_site = 0x1021f794, .bound_extra = 10, .tiered = true,
                     .addition = 20, .kind = 11, .body_site = 0x1021f940};
constexpr Row row_50{.entry = 0x1021faac, .gate_constant = 0x80, .penalty = 60, .gate_site = 0x1021fad4, .tiered = true, .addition = 18,
                     .kind = 11, .body_site = 0x1021fc80};
constexpr Row row_35{.entry = 0x1022051c, .divided = true, .gate_constant = 0x98, .gate_site = 0x10220538, .addition = 1, .kind = 4,
                     .body_site = 0x102206e4};
constexpr Row row_12{.entry = 0x1022084c, .divided = true, .gate_constant = 0x98, .gate_site = 0x10220868, .addition = 1, .kind = 4,
                     .result = 7, .body_site = 0x10220a14};
constexpr Row row_36{.entry = 0x10220b7c, .divided = true, .gate_constant = 0x98, .gate_site = 0x10220b98, .addition = 1, .kind = 4,
                     .body_site = 0x10220d44, .tail = skills, .bands = {3, 2, 1}};
constexpr Row row_21{.entry = 0x10220f10, .divided = true, .gate_constant = 0x98, .gate_site = 0x10220f2c, .detour = role_zero,
                     .modulus = 5, .detour_back = 0x102210d0, .detour_site = 0x102210dc, .addition = 1, .kind = 4,
                     .body_site = 0x10221150, .tail = reduce, .level = 15, .tail_site = 0x102212d0};
constexpr Row row_41{.entry = 0x10221420, .divided = true, .gate_constant = 0x68, .gate_site = 0x1022143c, .addition = 2, .kind = 7,
                     .body_site = 0x102215e8, .tail = reduce, .level = 10, .tail_site = 0x10221768};
constexpr Row row_1{.entry = 0x102218b8, .divided = true, .gate_constant = 0xa0, .gate_site = 0x102218d4, .addition = 1, .kind = 4,
                    .body_site = 0x10221a80, .tail = reduce, .level = 10, .tail_site = 0x10221c00};

// The jump table's 98 words as rows (nullptr: the default ending; 19, 33 and 34 run `special`).
const Row* row_of(std::int8_t kind) {
    switch (kind) {
    case 42: return &row_42; case 43: return &row_43; case 44: return &row_44; case 45: return &row_45; case 46: return &row_46;
    case 47: return &row_47; case 95: return &row_95; case 96: return &row_96; case 97: return &row_97; case 48: return &row_48;
    case 49: return &row_49; case 50: return &row_50; case 35: return &row_35; case 12: return &row_12; case 36: return &row_36;
    case 21: case 56: return &row_21; case 41: return &row_41; case 1: return &row_1;
    default: return nullptr;
    }
}
bool is_special(std::int8_t kind) { return kind == 19 || kind == 33 || kind == 34; }

// The signed `sum % 4` as the compiler writes it (rotates and the sign bit).
std::int32_t remainder_four(std::int32_t sum) {
    const auto total = std::uint32_t(sum);
    const auto sign = total >> 31;
    return std::int32_t(std::rotl((std::rotl(total, 30) & 0xc0000000u) - sign, 2) + sign);
}

// One call of the routine. The registers the original holds across the dispatch are members: r16 contact, r17 `passed` (the fifth
// argument), r18 `result`, r19 `level`, r24 `tier`, f30 and f31 the case's draw bound and the referee's modifier.
struct Judgement {
    Cpu& c;
    const Frame& frame;
    std::uint32_t referee, actor, target, contact, passed, kind_out, harm_out, hurt_out;
    std::uint32_t constants = c.toc(toc::constants);
    Fpu fp{c};
    Pool pool{c};
    std::int32_t result = 0, level = 0, tier = 0;
    double f30 = c.f64(constants + table::one), f31 = 0;

    Judgement(Cpu& cpu, const Frame& f, std::uint32_t ref, std::uint32_t act, std::uint32_t tgt, std::uint32_t kind, std::uint32_t pass,
              std::uint32_t kind_ptr, std::uint32_t harm_ptr, std::uint32_t hurt_ptr)
        : c(cpu), frame(f), referee(ref), actor(act), target(tgt), contact(kind), passed(pass), kind_out(kind_ptr), harm_out(harm_ptr),
          hurt_out(hurt_ptr) {}

    std::uint32_t match() const { return c.u32(referee + field::referee_match); }
    std::uint32_t competition() const { return c.u32(referee + field::referee_competition); }
    std::int8_t contact_kind() const { return std::int8_t(contact); }
    double constant_at(std::uint32_t offset) const { return c.f64(constants + offset); }
    // The double of a signed integer minus the bias (exactly the integer; the subtraction's flags are the original's).
    double convert(std::int32_t value) { return fp.fsub(biased(value), constant_at(table::bias)); }
    void strictness(std::int32_t change) const {
        c.put16(referee + field::referee_strictness, c.u16(referee + field::referee_strictness) + std::uint32_t(change));
    }
    void add_harm(std::int32_t change) const { c.put8(harm_out, c.u8(harm_out) + std::uint32_t(change)); }
    std::int32_t harm() const { return c.i8(harm_out); }

    // ---- the typed calls into other units
    bool in_goal_area(std::uint32_t player, std::uint32_t side, std::uint32_t back) {
        guest::enter(c, back, {player, side});
        return std::int8_t(match_pl::in_goal_area(c, player, std::int8_t(side))) != 0;
    }
    std::int16_t role_of(std::uint32_t player, std::uint32_t back) {
        guest::enter(c, back, {player});
        return std::int16_t(match_pl::current_role(c, player));
    }

    // ---- pooled draws (the original inlines each; `site` is the address of its first instruction, 0x20 before the return of the
    // refill call and 0xe8 (0x110 for the double form) before the return of the wide draw's second level)
    // A draw below a bound that is a byte, or a byte plus a small number: the small arm only (the scaled arm is for 0x10000 and more).
    std::int32_t draw_small(std::int32_t bound, std::uint32_t site) { return bound == 0 ? 0 : pool.draw(bound, site + 0x20); }

    // The scaled arm, for bounds of 0x10000 and more in magnitude: a fraction of the draw taken modulo 0xffff scaled to the bound,
    // plus a tenth (rounded) of the unit's own Random below a tenth of the bound; the answer never exceeds `top()` (the original
    // computes that after the second level returns).
    template <class Top> std::int32_t scaled_arm(std::int32_t bound, std::int32_t sum, std::uint32_t random_back, Top&& top) {
        const auto bias = constant_at(table::bias);
        const auto ratio = fp.fdiv(fp.fsub(biased(bound), bias), constant_at(table::scale));
        const auto quotient = sum / 0xffff;
        const auto remainder = std::int32_t(std::uint32_t(sum) - std::uint32_t(quotient) * 0xffffu);
        const auto smaller = std::int32_t(std::uint32_t(bound) * 10u) / 0xffff;
        const auto scaled = low_word(fp.fctiwz(0, fp.fmul(ratio, fp.fsub(biased(remainder), bias))));
        guest::enter(c, random_back, {std::uint32_t(smaller)});
        const auto second = match_official::random(c, smaller);
        const auto tenth = std::int32_t(std::uint32_t(second) + 5u) / 10;
        const auto answer = std::int32_t(std::uint32_t(scaled) + std::uint32_t(tenth));
        const auto limit = top();
        return answer > limit ? limit : answer;
    }
    // A draw below a bound held in a register: both arms, nothing for 0.
    std::int32_t draw_wide(std::int32_t bound, std::uint32_t site) {
        if (bound == 0) return 0;
        pool.advance(site + 0x20);
        const auto sum = pool.sum();
        if (bound <= 0xffff && bound >= -0xffff) return oriented_remainder(sum, bound);
        return scaled_arm(bound, sum, site + 0xe8, [&] { return std::int32_t(std::uint32_t(bound) - 1u); });
    }
    // A draw below the integer part of f30 (each conversion is run where the original runs it, so FPSCR ends as the original's);
    // nothing when f30 is 0.0, but a bound that truncates to 0 still draws (the remainder of a zero divisor is the sum, negated).
    std::int32_t draw_f30(std::uint32_t site) {
        const auto zero = constant_at(table::zero);
        fp.fcmp(0, f30, zero);
        if (f30 == zero) return 0;
        pool.advance(site + 0x20);
        const auto bound = low_word(fp.fctiwz(0, f30));
        const auto sum = pool.sum();
        if (bound <= 0xffff && bound >= -0xffff) return oriented_remainder(sum, bound);
        const auto repeated = low_word(fp.fctiwz(0, f30));
        return scaled_arm(repeated, sum, site + 0x110, [&] { return std::int32_t(std::uint32_t(low_word(fp.fctiwz(0, f30))) - 1u); });
    }
    // The sample the pool yields on the next advance, taken with the salt (`site` as for draw_small).
    std::int32_t advance_sum(std::uint32_t site) {
        pool.advance(site + 0x20);
        return pool.sum();
    }

    // ---- the prefix. Returns false where the original leaves with 0 before the case switch.
    bool prefix() {
        const auto comp = competition();
        if (comp != 0) {
            const auto drawn = draw_small(std::int32_t(c.i8(comp + field::competition_rating)) + 15, 0x1021c308);
            if (drawn == 0) {
                strictness(-0xfa);
                return false;
            }
        }
        strictness(0xaf);
        level = std::int8_t(std::int32_t(c.i16(match() + field::match_level)) / 11);
        const auto kind = contact_kind();
        if (comp != 0 && (kind == 0x2a || kind == 0xc || kind == 0x15) && !in_goal_area(actor, 0, 0x1021c4d0) &&
            !in_goal_area(actor, 1, 0x1021c4e4)) {
            const auto bound = 0x32 - std::int32_t(c.i8(comp + field::competition_attack));
            if (draw_small(bound, 0x1021c50c) == 0) {
                strictness(0x19);
                return false;
            }
        }
        if ((in_goal_area(actor, 0, 0x1021c67c) || in_goal_area(actor, 1, 0x1021c690)) &&
            (kind == 0x2a || kind == 0xc || kind == 0x2e || kind == 0x15)) {
            if (advance_sum(0x1021c6bc) % 3 != 0) return false;
        }
        draw_hurt();
        if (competition() != 0) competition_modifiers();
        else tier = 0;
        level_bonus();
        friendly_discount();
        clamp_modifier();
        return true;
    }
    // How hard the contact lands: the target's skill to the power 1.5, scaled by the actor's position and by whether the target
    // was marking the actor, is a bound; a draw of 0 below it means the target is hurt (`hurt`), which costs it 4 of +0x32.
    void draw_hurt() {
        const auto divisor = c.u32(target + field::target_marker) == actor ? 3 : 1;
        const auto base = in_goal_area(actor, c.u8(actor + field::actor_side), 0x1021c73c) ? 5 : 0x14;
        const auto skill = c.i8(c.u32(target + field::target_record) + field::record_skill);
        c.set_f(1, convert(skill));
        c.set_f(2, constant_at(table::one_and_half));
        c.call(power, 0x1021c77c);
        c.set(2, c.u32(frame.at(0x14)));  // `lwz r2,0x14(r1)`: the glue saved the table of contents there
        const auto weighted = fp.fmul(c.f(1), convert(base));
        const auto bound = low_word(fp.fctiwz(0, fp.fdiv(weighted, convert(divisor))));
        const auto drawn = draw_wide(bound, 0x1021c7d4);
        c.put8(hurt_out, drawn == 0 ? 1 : 0);
        if (c.i8(hurt_out) != 0) c.put16(target + field::target_penalty, c.u16(target + field::target_penalty) - 4);
    }
    // The competition's say: f30 from its tier, the pitch band's rating of the actor, then the harm the actor's edge and the hurt
    // target's competition rating change, and the referee's tier.
    void competition_modifiers() {
        const auto comp = competition();
        const auto grade = std::int32_t(c.i8(comp + field::competition_tier));
        if (grade > 10) f30 = fp.fdiv(convert(grade), constant_at(table::ten));
        else f30 = fp.fadd(constant_at(table::one), fp.fdiv(convert(grade - 10), constant_at(table::twenty)));
        guest::enter(c, 0x1021c9bc, {actor});
        const auto band = std::int32_t(std::int8_t(match_pl::side(c, actor)));
        const auto trait = std::int32_t(c.i8(comp + field::competition_trait));
        const auto counted = std::int32_t(c.i8(c.u32(referee + field::referee_match) + std::uint32_t(band) + field::match_side_bytes));
        const auto edge = std::int8_t(c.u8(actor + field::actor_edge));
        const auto stretch = fp.multiply_add(0x1021ca14, convert(trait), constant_at(table::half), constant_at(table::three));
        f30 = fp.fadd(f30, fp.fdiv(convert(counted), stretch));
        if (edge != 0) {
            const auto bound = 0x15 - std::int32_t(c.i8(competition() + field::competition_tier));
            const auto drawn = draw_small(bound, 0x1021ca48);
            c.put8(harm_out, c.u8(harm_out) - std::uint32_t(std::int8_t(drawn / 5)));
        }
        if (c.i8(hurt_out) != 0) {
            const auto bound = std::int32_t(c.i8(competition() + field::competition_rating));
            const auto drawn = draw_small(bound, 0x1021cbdc);
            f30 = fp.fmul(f30, fp.fsub(constant_at(table::one_and_half), fp.fdiv(convert(drawn), constant_at(table::twenty))));
        }
        const auto grade_again = std::int32_t(c.i8(competition() + field::competition_tier));
        tier = grade_again == 0x14 ? 2 : grade_again > 0x11 ? 1 : grade_again > 9 ? 0 : grade_again > 4 ? -1 : grade_again > 2 ? -2 : -3;
    }
    // A competition whose pitch band is rated above the actor's trait plus 5 lowers the strictness and brings one more tier;
    // the draw's remainder modulo 4 scales f30 between 1.3 and 1.6.
    void level_bonus() {
        const auto comp = competition();
        if (comp == 0) return;
        const auto band = std::int32_t(c.i8(actor + field::actor_side)) * std::int32_t(field::band_size);
        const auto rating = std::int32_t(c.u8(match() + field::match_bands + std::uint32_t(band)));
        if (rating <= std::int32_t(c.i8(comp + field::competition_trait)) + 5) return;
        ++tier;
        strictness(-0x96);
        const auto spread = remainder_four(advance_sum(0x1021ce08));
        const auto shift = fp.fsub(constant_at(table::six), convert(spread));
        f30 = fp.fmul(f30, fp.fadd(constant_at(table::one), fp.fdiv(shift, constant_at(table::ten))));
    }
    // The fixture rules object (FRIENDLY.CPP) may count the match as a friendly: one tier less.
    void friendly_discount() {
        const auto m = match();
        if (m == 0) return;
        const auto fixture = c.u32(m + field::match_fixture);
        if (fixture == 0 || c.u32(fixture + field::fixture_record) == 0) return;
        const auto rules = c.u32(c.toc(toc::rules));
        if (rules == 0) return;
        c.set({{3, rules}, {4, c.u32(fixture + field::fixture_record)}});
        c.call(friendly, 0x1021cec4);
        if (std::int8_t(c.r(3)) != 0) tier = std::int8_t(tier - 1);
    }
    // f31 is f30 held between 0.1 and 10.0 (a NaN passes through the lower test and the upper one as the compares branch).
    void clamp_modifier() {
        f31 = constant_at(table::tenth);
        fp.fcmp(0, f31, f30);
        if (f31 > f30) return;
        f31 = constant_at(table::ten);
        fp.fcmp(0, f31, f30);
        if (!(f31 < f30)) f31 = f30;
    }

    // ---- the case bodies
    // The foul body of a row: a draw below the actor's rating (plus `bound_extra`) is added to `harm`; the kind byte is written.
    void foul_body(const Row& row) {
        const auto bound = std::int32_t(c.u8(actor + field::actor_rating)) + row.bound_extra;
        result = row.result;
        const auto drawn = draw_small(bound, row.body_site);
        const auto severity = std::int8_t(drawn + (row.tiered ? tier : 0) + row.addition);
        add_harm(severity);
        c.put8(kind_out, row.kind);
    }
    // The harm a contact adds when it hurt a target of a given skill band.
    void skill_bands(const std::array<std::int8_t, 3>& bands) {
        if (c.i8(hurt_out) == 0 || target == 0) return;
        const auto skill = std::int32_t(c.i8(c.u32(target + field::target_record) + field::record_skill));
        if (skill == 1) add_harm(bands[0]);
        else if (skill < 6) add_harm(bands[1]);
        else if (skill < 10) add_harm(bands[2]);
    }
    void reduce_harm(const Row& row) {
        if (level >= row.level) return;
        const auto drawn = draw_small(harm(), row.tail_site);
        c.put8(harm_out, std::uint32_t(drawn));
    }
    void run_tail(const Row& row) {
        if (row.tail == reduce) reduce_harm(row);
        else if (row.tail == skills) skill_bands(row.bands);
    }
    void run_row(const Row& row) {
        if (row.divided) f30 = fp.fdiv(constant_at(row.gate_constant), f31);
        else {
            f30 = fp.fmul(constant_at(row.gate_constant), f31);
            c.put16(actor + field::actor_penalty, c.u16(actor + field::actor_penalty) - std::uint32_t(row.penalty));
            if (row.floor != no_floor) {
                const auto floor = constant_at(row.floor);
                fp.fcmp(0, f30, floor);
                if (!(f30 > floor)) f30 = floor;
            }
        }
        const auto drawn = draw_f30(row.gate_site);
        const bool passed_gate = row.divided ? drawn == 0 : drawn != 0;
        if (passed_gate) {
            if (row.detour == goal_area && in_goal_area(actor, c.u8(actor + field::actor_side), row.detour_back) &&
                advance_sum(row.detour_site) % row.modulus != 0) {
                run_tail(row);  // no body, but the tail still looks at harm
                return;
            }
        } else {
            if (row.detour != role_nonzero && row.detour != role_zero) return;
            if (target == 0 || role_of(target, row.detour_back) != 1) return;
            const auto remainder = advance_sum(row.detour_site) % row.modulus;
            if (row.detour == role_nonzero ? remainder == 0 : remainder != 0) return;
        }
        foul_body(row);
        run_tail(row);
    }
    // Contacts 19, 33 and 34: a gate on the passed kind, a second gate in the goal area, then a body that adds a draw below 5 to a
    // draw below the actor's rating (kinds 0x6c of `passed` are the ones the first gate lets by).
    void run_special() {
        f30 = fp.fdiv(constant_at(0x88), f31);  // 75.0
        if (draw_f30(0x1021fe08) != 0) {
            if (std::int8_t(passed) != 0x6c) return;
            const auto bound = c.i8(hurt_out) != 0 ? 2 : 6;
            if (draw_small(bound, 0x1021ffcc) != 0) return;
        }
        if (in_goal_area(actor, c.u8(actor + field::actor_side), 0x10220128)) {
            f30 = fp.fdiv(constant_at(0x90), f31);  // 18.0
            if (draw_f30(0x1022014c) != 0) return;
        }
        result = 1;
        // The original's two draws here are written in a different order from the usual stub (`li r18` sits among its instructions).
        pool.advance(0x10220304);
        const auto five = pool.sum() % 5;
        const auto rating = std::int32_t(c.u8(actor + field::actor_rating));
        const auto drawn = rating == 0 ? 0 : pool.draw(rating, 0x1022036c);
        add_harm(std::int8_t(five + drawn + tier));
        c.put8(kind_out, 7);
        skill_bands({5, 3, 1});
    }

    // ---- the default ending, every case's end: a contact of a protected kind pushes the target (its intensity by the harm) and
    // may make it the actor's mark.
    void ending() {
        guest::enter(c, 0x10221d58, {c.u32(referee + field::referee_match), contact});
        if (std::int8_t(match_eng::protected_action(c, c.u32(referee + field::referee_match), contact)) == 0) return;
        const auto factor = fp.frsp(fp.fadd(constant_at(table::one), fp.fdiv(convert(harm()), constant_at(table::five))));
        c.set_f(1, factor);
        guest::enter(c, 0x10221da0, {target});
        match_pl::scale_intensity(c, target, factor);
        guest::enter(c, 0x10221db0, {target, 1, 0});
        if (std::int8_t(match_pl::accepts_response(c, target, 1, 0)) == 0) return;
        c.put8(target + field::target_count, c.u8(target + field::target_count) + 1);
        guest::enter(c, 0x10221dd4, {target, 1, 0});
        if (std::int8_t(match_pl::accepts_response(c, target, 1, 0)) != 0) c.put32(target + field::target_marker, actor);
    }
};
}

std::uint32_t foul_judgement(Cpu& c, std::uint32_t referee, std::uint32_t actor, std::uint32_t target, std::uint32_t contact,
                             std::uint32_t passed, std::uint32_t kind_out, std::uint32_t harm_out, std::uint32_t hurt_out) {
    Frame frame(c, 0x1021c260, 0xc0, {.first_gpr = 15, .first_fpr = 30});
    Judgement j(c, frame, referee, actor, target, contact, passed, kind_out, harm_out, hurt_out);
    c.put8(harm_out, 0);
    const auto match = j.match();
    if (match == 0) return 0;
    guest::enter(c, 0x1021c2d4, {match});
    if (std::int8_t(match_eng::restart_still_valid(c, match)) != 0) return 0;
    if (!j.prefix()) return 0;
    const auto kind = j.contact_kind();
    if (const auto* row = row_of(kind)) j.run_row(*row);
    else if (is_special(kind)) j.run_special();
    j.ending();
    return std::uint32_t(j.result);
}
}
