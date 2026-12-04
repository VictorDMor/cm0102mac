// MATCH_OFFICIAL.CPP, the discipline routines 0x1021bec0 (229 instructions), 0x10221e00 (292) and 0x10223100 (485), native-first.
// They replace the builder transcriptions of the older `match_discipline` family (native/match_discipline_*.cpp), which production never ran.
//
// After the foul judgement (0x1021c260) has found a foul, the game asks the referee object what it does about it:
// - 0x1021bec0, a foul by one actor alone (counted for his team and himself, no victim): a rare red card (a draw below 3000), else a booking
//   or nothing;
// - 0x10221e00, a foul in a contact (counted for his team, the actor and the victim): the same, with a regular branch that draws against the
//   `chance` the caller computed, and a "response" branch for the incident kind 7 (a team foul);
// - 0x10223100, the referee's response to a booked or sent-off actor (its caller names the incident kind): it derives the chance from the
//   actor's fouls, the competition's tier and the incident kind, and decides between a direct red, a booking and a second yellow.
// Each writes the incident cell (`*incident`: 2 first yellow, 3 second yellow, 4 and 5 or 6 red, 9 none), the reason bytes of the actor's
// cards (+0x25 first, +0x26 second) and the actor's discipline halfword (+0x36), and the first two the effect float of the table at TOC -0x5268.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module MATCH_OFFICIAL.CPP`, ref-week: no reader of these routines' bytes). The frames
// are the originals' (0x80 with r21..r31, 0x80 with r19..r31, 0x90 with r17..r31, each with the return address), so the callees' own frames
// fall where the originals' do; the conversion words the originals spill at sp+0x38..0x48 are native locals. Two things are read from outside:
// - 0x10221e00 reads a byte of the caller's parameter area at caller sp + 0x3b (the ninth argument's low byte, `lbz r25,0xbb(r1)`); the
//   hook reads the same byte and passes it in;
// - 0x10223100 returns, for an incident kind outside 1..6, the live-in r28 as its reason byte: the original never sets r28 on that path, so
//   the caller's value is stored (`stb r28`) and compared. The hook passes r28 in. Callers pass 1..6 (the three facades 0x101f5110, 0x101f5180
//   and 0x101f51e0 forward a byte of their callers' frames); the checker runs other kinds with several r28 values.
// Every other stack byte is free. Registers: no result (void); r4-r10 at return are free (no caller reads them: the facades
// 0x101f5110, 0x101f5180 and 0x101f51e0 pop their frames), r13-r31 and FPSCR as the original (every floating-point operation goes through `Fpu`
// in the original's order; lfs/stfs set no status).
//
// Divisions: the modulo of a pooled draw by 15, 5, 3000, 6 and the time by 11 are the compiler's multiplications by a magic number; each
// equals the C++ `%` and `/` for every int32 (exhaustive run, .local/rewrites/match_readers/block8/magic_divisions.txt). The three `divw`
// draws (below the actor's foul count, the competition's byte and 3 * the actor's cards + 5, all in `quotient_free_divisions`) follow
// `oriented_remainder`; their divisors are tested for 0 first. The original also has, at each of them, the scaled arm of the unit's draw for
// bounds of 0x10000 and more in magnitude, which no input reaches: a byte (0..255), a signed byte (-128..127) and 3 * a signed byte + 5
// (-379..386) are all inside +-0xffff, so only the small arm is written.
#include "match_official.hpp"
#include "match_official_detail.hpp"
#include "guest_fpu.hpp"
#include "guest_values.hpp"
#include "match_eng_space.hpp"
#include "match_pl.hpp"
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
inline constexpr std::uint32_t referee_match = 0, referee_competition = 4;
inline constexpr std::uint32_t competition_attack = 0x24, competition_tier = 0x25;       // signed bytes
inline constexpr std::uint32_t match_stopped = 0x7929, match_time = 0x7948;               // a signed byte; a signed halfword (time / 11 = the minute)
inline constexpr std::uint32_t match_team_fouls = 0x10000 - 0x1fb7, team_size = 0x36;     // one counter byte per side
inline constexpr std::uint32_t actor_fouls = 0x14, actor_flag = 0x16;                     // bytes (the flag: set by a flagged regular foul)
inline constexpr std::uint32_t actor_position = 0x19;                                     // signed byte: the position, negative when off the pitch
inline constexpr std::uint32_t actor_earlier = 0x23, actor_bookings = 0x24;               // signed bytes
inline constexpr std::uint32_t actor_first_reason = 0x25, actor_second_reason = 0x26, actor_side = 0x27;
inline constexpr std::uint32_t actor_discipline = 0x36;                                   // halfword
inline constexpr std::uint32_t victim_suffered = 0x15;                                    // byte
}
// The table of singles (TOC -0x5268): the effect each incident writes beside its code, then the scaling of the booking.
namespace effect {
inline constexpr std::uint32_t none = 0x00, red = 0x04, second = 0x08, first = 0x0c, rate = 0x10, numerator = 0x14, scale = 0x18, off_pitch = 0x1c,
                               team_foul = 0x20;
}
namespace toc {
inline constexpr std::int32_t effects = -0x5268, constants = -0x5264;
}

// What the three routines share: the pool, the floating-point unit and the two tables.
struct Discipline {
    Cpu& c;
    std::uint32_t referee;
    std::uint32_t effects, constants;
    Fpu fp{c};
    Pool pool{c};
    Discipline(Cpu& cpu, std::uint32_t ref) : c(cpu), referee(ref), effects(cpu.toc(toc::effects)), constants(cpu.toc(toc::constants)) {}

    std::uint32_t match() const { return c.u32(referee + field::referee_match); }
    // `lfs f0,slot(r27)` then `stfs f0,0(out)`: the single widens to a double and narrows back.
    void put_effect(std::uint32_t out, std::uint32_t slot) const {
        const double wide = float_value<4>(c.u32(effects + slot));
        c.put32(out, std::uint32_t(float_bits<4>(wide)));
    }
    // The foul counter of the actor's side (a byte at match + 0x10000 - 0x1fb7 + 0x36 * side).
    void count_team_foul(std::uint32_t actor) const {
        const auto at = match() + field::match_team_fouls + std::uint32_t(std::int32_t(c.i8(actor + field::actor_side)) * std::int32_t(field::team_size));
        c.put8(at, c.u8(at) + 1u);
    }
    void bump(std::uint32_t address) const { c.put8(address, c.u8(address) + 1u); }
    void add_discipline(std::uint32_t actor, std::uint32_t delta) const {
        c.put16(actor + field::actor_discipline, c.u16(actor + field::actor_discipline) + delta);
    }
    // A pooled draw below a bound that is not 0 and lies within +-0xffff (the small arm of the unit's draw).
    std::int32_t draw(std::int32_t bound, std::uint32_t back) const {
        pool.advance(back);
        return oriented_remainder(pool.sum(), bound);
    }
    // The booking's discipline cost, scaled by the match's minute: the single `rate`, or `numerator` over (minute - the conversion's bias) past
    // the 45th minute; times `scale`, truncated, added to the actor's halfword.
    void scale_discipline(std::uint32_t actor) {
        const auto minute = std::int16_t(c.i16(match() + field::match_time) / 11);
        double factor = float_value<4>(c.u32(effects + effect::rate));
        if (minute > 45) {
            const auto bias = c.f64(constants + 0x08);
            const auto difference = fp.fsubs(biased(std::int32_t(minute)), bias);
            factor = fp.fdivs(float_value<4>(c.u32(effects + effect::numerator)), difference);
        }
        const auto product = fp.fmuls(float_value<4>(c.u32(effects + effect::scale)), factor);
        add_discipline(actor, std::uint32_t(low_word(fp.fctiwz(0, product))));
    }
    // A booking: the first (code 2, effect `first`, the first reason byte) or, with one already, the second (code 3, effect `second`, the
    // second reason byte). The cards counter is a signed byte tested for 0 and stored plus one.
    void book(std::uint32_t actor, std::uint32_t incident, std::uint32_t out, std::uint32_t reason) {
        const auto bookings = c.u8(actor + field::actor_bookings);
        c.put8(actor + field::actor_bookings, bookings + 1u);
        if (std::int8_t(bookings) != 0) {
            c.put8(incident, 3);
            put_effect(out, effect::second);
            c.put8(actor + field::actor_second_reason, reason);
        } else {
            c.put8(incident, 2);
            put_effect(out, effect::first);
            c.put8(actor + field::actor_first_reason, reason);
        }
    }
    // The reason byte of a red card: beside the second booking when the actor has one, else beside the first.
    void red_reason(std::uint32_t actor, std::uint32_t reason) const {
        c.put8(actor + (std::int8_t(c.u8(actor + field::actor_bookings)) != 0 ? field::actor_second_reason : field::actor_first_reason), reason);
    }
};
}

// 0x1021bec0: a foul by one actor. `incident` is the byte cell the judgement left (1 for a foul to punish); `reason` the byte stored for a
// card; `chance` (signed) the caller's chance, `special` (signed byte) selects the strict branch; `severity_out` the effect cell.
void single_actor_penalty(Cpu& c, std::uint32_t referee, std::uint32_t actor, std::uint32_t incident, std::uint32_t reason, std::uint32_t chance_raw,
                          std::uint32_t special_raw, std::uint32_t severity_out) {
    Frame frame(c, 0x1021bec0, 0x80, {.first_gpr = 21});
    Discipline d(c, referee);
    d.put_effect(severity_out, effect::none);
    d.count_team_foul(actor);
    d.bump(actor + field::actor_fouls);
    if (c.u8(incident) != 1) return;
    const auto match = d.match();
    if (c.i8(match + field::match_stopped) != 0) return;
    bool strict = std::int8_t(special_raw) != 0;
    if (!strict) {
        guest::enter(c, 0x1021bf5c, {match, actor});
        strict = (match_eng::position_value_a(c, match, actor) & 1) != 0;
    }
    const auto discipline = actor + field::actor_discipline;
    if (strict) {
        // A draw below 3000: above 475 a red (7 sends off with the reason 9), up to 50 a red unless the actor is outside the goal area of
        // his side (the typed side and goal-area calls), the rest a booking at a flat cost.
        d.pool.advance(0x1021bf84);
        const auto drawn = std::int16_t(oriented_remainder(d.pool.sum(), 3000));
        if (drawn > 0x1db) {
            d.add_discipline(actor, std::uint32_t(-0x2ee));
            c.put8(incident, 6);
            d.put_effect(severity_out, effect::red);
            d.red_reason(actor, 9);
            return;
        }
        if (drawn <= 0x32) {
            guest::enter(c, 0x1021c018, {actor});
            const auto side = match_pl::side(c, actor);
            guest::enter(c, 0x1021c024, {actor, side});
            if (std::int8_t(match_pl::in_goal_area(c, actor, std::int8_t(side))) == 0) return;
        }
        c.put16(discipline, c.u16(discipline) - 0x177u);
        d.book(actor, incident, severity_out, reason);
        return;
    }
    // The regular branch: a draw below 15 (+9) against the chance sends the actor off for the flat 1000 (a red with the effect `red`), else
    // a draw below 5 (+3) against it makes a booking with the scaled cost, else 25 off the discipline halfword.
    const auto chance = std::int32_t(std::int8_t(chance_raw));
    d.pool.advance(0x1021c0a4);
    if (chance > oriented_remainder(d.pool.sum(), 15) + 9) {
        d.add_discipline(actor, std::uint32_t(-1000));
        c.put8(incident, 4);
        d.put_effect(severity_out, effect::red);
        return;
    }
    d.pool.advance(0x1021c12c);
    if (chance > oriented_remainder(d.pool.sum(), 5) + 3) {
        d.scale_discipline(actor);
        d.book(actor, incident, severity_out, reason);
    } else {
        c.put16(discipline, c.u16(discipline) - 25u);
    }
}

// 0x10221e00: a foul in a contact of `actor` against `victim`. `flag` is the low byte of the ninth argument (the caller's parameter area).
void contact_penalty(Cpu& c, std::uint32_t referee, std::uint32_t actor, std::uint32_t victim, std::uint32_t incident, std::uint32_t reason,
                     std::uint32_t chance_raw, std::uint32_t special_raw, std::uint32_t severity_out, std::uint32_t flag) {
    Frame frame(c, 0x10221e00, 0x80, {.first_gpr = 19});
    Discipline d(c, referee);
    d.put_effect(severity_out, effect::none);
    if (c.i8(actor + field::actor_position) < 0) {
        d.put_effect(severity_out, effect::off_pitch);
        return;
    }
    const auto kind = std::int8_t(c.u8(incident));
    if (kind == 7) {
        d.put_effect(severity_out, effect::team_foul);
        d.count_team_foul(actor);
        d.bump(actor + field::actor_fouls);
        d.bump(victim + field::victim_suffered);
        return;
    }
    if (kind != 1) return;
    const auto match = d.match();
    if (c.i8(match + field::match_stopped) != 0) return;
    d.count_team_foul(actor);
    const bool strict = std::int8_t(special_raw) != 0;
    const auto discipline = actor + field::actor_discipline;
    const auto book = [&] { d.book(actor, incident, severity_out, reason); };
    if (strict) {
        d.pool.advance(0x10221f1c);
        const auto drawn = std::int16_t(oriented_remainder(d.pool.sum(), 3000));
        if (drawn > 0x177) {
            d.add_discipline(actor, std::uint32_t(-0x2ee));
            c.put8(incident, 5);
            d.put_effect(severity_out, effect::red);
            d.red_reason(actor, 9);
        } else {
            bool booked = true;
            if (drawn <= 0x32) {
                guest::enter(c, 0x10221fb0, {actor});
                const auto side = match_pl::side(c, actor);
                guest::enter(c, 0x10221fbc, {actor, side});
                booked = std::int8_t(match_pl::in_goal_area(c, actor, std::int8_t(side))) != 0;
            }
            if (booked) {
                d.scale_discipline(actor);
                book();
            }
        }
    } else {
        const auto chance = std::int32_t(std::int8_t(chance_raw));
        d.pool.advance(0x102220a8);
        if (chance > oriented_remainder(d.pool.sum(), 15) + 7) {
            d.add_discipline(actor, std::uint32_t(-1000));
            c.put8(incident, 4);
            d.put_effect(severity_out, effect::red);
            d.red_reason(actor, reason);
            if (std::int8_t(flag) != 0) c.put8(actor + field::actor_flag, 1);
        } else {
            d.pool.advance(0x10222158);
            if (chance > oriented_remainder(d.pool.sum(), 6)) {
                d.scale_discipline(actor);
                book();
            } else {
                c.put16(discipline, c.u16(discipline) - 25u);
            }
        }
    }
    d.bump(actor + field::actor_fouls);
    d.bump(victim + field::victim_suffered);
}

// 0x10223100: the referee's response to the incident `kind` (1..6 name the card). `leftover_code` is the caller's r28 (see the header).
void referee_response(Cpu& c, std::uint32_t referee, std::uint32_t actor, std::uint32_t incident, std::uint32_t kind_raw, std::uint32_t flag_raw,
                      std::uint32_t leftover_code) {
    Frame frame(c, 0x10223100, 0x90, {.first_gpr = 17});
    Discipline d(c, referee);
    // The chance: a draw below the actor's foul count (a byte; none for 0), as a signed byte, shifted by the competition's tier and the kind.
    const auto fouls = c.u8(actor + field::actor_fouls);
    std::int32_t chance = std::int8_t(fouls == 0 ? 0 : d.draw(std::int32_t(fouls), 0x10223170));
    const auto competition = c.u32(referee + field::referee_competition);
    if (competition != 0) {
        const auto tier = c.i8(competition + field::competition_tier);
        if (tier > 0x12) chance += 2;
        else if (tier > 0xc) chance += 1;
        else if (tier <= 6) chance += tier > 2 ? -1 : -2;
    }
    const auto kind = std::int8_t(kind_raw);
    std::uint32_t code = leftover_code;
    switch (kind) {
    case 1: case 6: code = 5; chance += 4; break;
    case 2: code = 8; chance += 10; break;
    case 3: code = 1; chance += 7; break;
    case 4: case 5: code = 12; chance += 100; break;
    default: break;
    }
    const bool flagged = std::int8_t(flag_raw) != 0;
    const auto bookings = [&] { return std::int32_t(c.i8(actor + field::actor_bookings)) + c.i8(actor + field::actor_earlier); };
    // The actor's cards this match and earlier (signed bytes added), and whether he can still be carded (on the pitch, no flag).
    const auto on_pitch = [&] { return c.i8(actor + field::actor_position) >= 0 && !flagged; };
    if (std::int8_t(c.u8(actor + field::actor_bookings)) != 0 && (kind == 1 || kind == 6)) {
        // A booked actor of a serious incident may only be warned: a draw below the competition's byte (signed: a negative bound draws
        // the negated remainder; none for 0) that is not 0 ends the response with the incident 9. The competition is read even when null.
        const auto bound = std::int32_t(c.i8(competition + field::competition_attack));
        const auto drawn = bound == 0 ? 0 : d.draw(bound, 0x102233ac);
        if (drawn != 0) {
            c.put8(incident, 9);
            return;
        }
    }
    if (kind != 1) {
        d.pool.advance(0x10223518);
        if (std::int8_t(chance) > oriented_remainder(d.pool.sum(), 15) + 7) {
            if (on_pitch()) {
                d.add_discipline(actor, std::uint32_t(-1000));
                c.put8(incident, 4);
                const auto total = bookings();
                if (total == 0) c.put8(actor + field::actor_first_reason, code);
                else c.put8(actor + field::actor_second_reason, code);
                return;
            }
            if (std::int8_t(code) != 12 && std::int8_t(code) != 8) return;
            c.put8(bookings() < 2 ? actor + field::actor_first_reason : actor + field::actor_second_reason, code);
            return;
        }
    }
    // The booking: a draw below 3 * the actor's cards + 5 plus 2 against the chance. The original tests the bound for 0 (`addic.`), which
    // no signed byte reaches (3x + 5 is 0 only for x = -5/3), so it always draws.
    const auto drawn = d.draw(std::int32_t(c.i8(actor + field::actor_bookings)) * 3 + 5, 0x10223640);
    if (std::int8_t(chance) > drawn + 2) {
        if (c.i8(actor + field::actor_position) < 0 || flagged) return;
        d.scale_discipline(actor);
        const auto before = c.u8(actor + field::actor_bookings);
        c.put8(actor + field::actor_bookings, before + 1u);
        c.put8(incident, std::int8_t(before) != 0 ? 3 : 2);
        const auto total = bookings();
        if (total == 1) c.put8(actor + field::actor_first_reason, code);
        else if (total != 0) c.put8(actor + field::actor_second_reason, code);
        return;
    }
    if (on_pitch()) c.put8(incident, 9);
}
}
