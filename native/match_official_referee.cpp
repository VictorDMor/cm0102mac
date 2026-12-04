// MATCH_OFFICIAL.CPP, the referee object: 0x1021b010, 0x1021b020, 0x1021b2a0, 0x1021b820 and 0x1021b860, native-first.
// Stack contract (CLAUDE.md; `tools/stack_contract.py module MATCH_OFFICIAL.CPP` on ref-week): none of these entries leaves bytes
// a reader reads (the one routine of the unit that does is 0x10222290), so locals are native, the frames are the entries' own
// size (callees' stack slots fall where the original's do) and nothing else is filled.
#include "match_official.hpp"
#include "comp_util.hpp"
#include "guest_values.hpp"
#include "match_eng_advance.hpp"
#include "match_eng_space.hpp"
#include "match_pl.hpp"
#include <bit>

namespace cm::aot::match_official {
namespace {
using guest::Frame;

namespace field {
inline constexpr std::uint32_t referee_match = 0, referee_competition = 4, referee_strictness = 8;  // halfword
inline constexpr std::uint32_t competition_reputation = 0x16, competition_bias = 0x28;             // halfword; signed byte
inline constexpr std::uint32_t actor_rating = 0x14, actor_side = 0x27;                              // bytes
inline constexpr std::uint32_t match_level = 0x791f;                                                // signed byte
}
namespace toc {
inline constexpr std::int32_t rng_salt = -0x7b90, rng_start = -0x7b8c, rng_end = -0x7b88, rng_cursor = -0x7b84;
}
constexpr std::uint32_t refill = 0x1077b770, delete_object = 0x107735a0;

// The pooled generator as this unit inlines it: the cursor (a cell holding the address of the next sample) moves two bytes;
// past the pool's last sample it returns to the first and the salt is renewed from the generator (its low 16 bits). A draw is
// the sample halfword plus the salt taken modulo the bound.
struct Pool {
    Cpu& c;
    std::uint32_t salt, start, end, cursor;
    explicit Pool(Cpu& cpu)
        : c(cpu), salt(cpu.toc(toc::rng_salt)), start(cpu.toc(toc::rng_start)), end(cpu.toc(toc::rng_end)), cursor(cpu.toc(toc::rng_cursor)) {}
    // `back` is the address after the original's `bl 0x1077b770` of this site (the callee saves it).
    void advance(std::uint32_t back) const {
        const auto next = c.u32(cursor) + 2;
        c.put32(cursor, next);
        if (next > c.u32(end)) {
            c.put32(cursor, start);
            c.call(refill, back);
            c.put32(salt, c.r(3) & 0xffff);
        }
    }
    std::int32_t sum() const { return std::int32_t(std::uint32_t(c.u16(c.u32(cursor))) + c.u32(salt)); }
    // The draw below a bound that is not 0 and below 0x10000 in magnitude (divw, mullw, subf, then the sign of the bound).
    // A bound of -1 divides everything (INT_MIN / -1 wraps to a remainder of 0).
    std::int32_t draw(std::int32_t bound, std::uint32_t back) const {
        advance(back);
        const auto total = sum();
        const std::int32_t rest = bound == -1 ? 0 : total % bound;
        return bound > 0 ? rest : std::int32_t(0u - std::uint32_t(rest));
    }
};
}

void clear(Cpu& c, std::uint32_t referee) {
    c.put32(referee + field::referee_match, 0);
    c.put32(referee + field::referee_competition, 0);
    c.set(0, 0);
}

void construct(Cpu& c, std::uint32_t referee, std::uint32_t match, std::uint32_t competition) {
    Frame frame(c, 0x1021b020, 0x50, {.first_gpr = 26});
    c.put32(referee + field::referee_match, match);
    c.put32(referee + field::referee_competition, competition);
    if (!competition) {
        c.put16(referee + field::referee_strictness, 5000);
        return;
    }
    // Each tier draws below its bound and compares the remainder with the competition's reputation: a higher reputation
    // takes the first tier it beats (the unit's strictest referees go with the lowest reputations).
    struct Tier { std::int32_t bound; std::uint16_t strictness; std::uint32_t back; };
    static constexpr Tier tiers[] = {{350, 0x1e46, 0x1021b074}, {300, 0x1c52, 0x1021b0e0}, {250, 0x1a5e, 0x1021b14c},
                                     {200, 0x186a, 0x1021b1b8}, {150, 0x1676, 0x1021b224}};
    const Pool pool(c);
    for (const auto& tier : tiers) {
        const auto drawn = pool.draw(tier.bound, tier.back);
        if (drawn < std::int32_t(c.i16(competition + field::competition_reputation))) {
            c.put16(referee + field::referee_strictness, tier.strictness);
            return;
        }
    }
    c.put16(referee + field::referee_strictness, 0x1482);
}

std::int32_t random(Cpu& c, std::int32_t bound) {
    return comp_util::pooled_draw(c, bound, comp_util::PooledCopy{0x1021b2a0, -0x5264});
}

std::uint32_t destroy(Cpu& c, std::uint32_t referee, std::int16_t flag) {
    Frame frame(c, 0x1021b820, 0x40, {.first_gpr = 31});
    if (referee != 0 && flag > 0) c.call(delete_object, 0x1021b844);
    return referee;
}

bool foul_decision(Cpu& c, std::uint32_t referee, std::uint32_t actor, std::int16_t contact, std::uint32_t kind_out,
                   std::uint32_t severity_out) {
    Frame frame(c, 0x1021b860, 0x90, {.first_gpr = 19});
    const auto match = c.u32(referee + field::referee_match);
    guest::enter(c, 0x1021b8a4, {match});
    if (std::int8_t(match_eng::restart_still_valid(c, match)) != 0) return false;
    guest::enter(c, 0x1021b8c0, {match, actor});
    const bool special = (match_eng::position_value_a(c, match, actor) & 1) != 0;
    const auto in_goal_area = [&](std::uint32_t back) {
        const auto side = c.u8(actor + field::actor_side);
        guest::enter(c, back, {actor, side});
        return std::int8_t(match_pl::in_goal_area(c, actor, std::int8_t(side))) != 0;
    };
    if (special && in_goal_area(0x1021b8d4)) return false;
    const Pool pool(c);
    // The competition's bias (a signed byte) plus 15 bounds a first draw; a zero bound draws nothing and counts as a miss.
    // The bound lies within -113..142, so the original's scaled arm for bounds of 0x10000 and more never runs here, nor in
    // the draws below (a byte's bound: 1..255): only the small arm is written.
    if (const auto competition = c.u32(referee + field::referee_competition)) {
        const auto bound = std::int32_t(std::int8_t(c.u8(competition + field::competition_bias))) + 15;
        const auto drawn = bound == 0 ? 0 : pool.draw(bound, 0x1021b928);
        if (drawn == 0) {
            c.put16(referee + field::referee_strictness, c.u16(referee + field::referee_strictness) - 0xfa);
            return false;
        }
    }
    if (in_goal_area(0x1021ba78)) {
        pool.advance(0x1021baa0);
        // `sum % 4` as the compiler writes it for a signed value (rotates and the sign bit); the sum is not negative with a salt
        // the game stored (a halfword), but a mutated cell is followed exactly.
        const auto total = std::uint32_t(pool.sum());
        const auto sign = total >> 31;
        if (std::rotl((std::rotl(total, 30) & 0xc0000000u) - sign, 2) + sign != 0) return false;
    }
    c.put16(referee + field::referee_strictness, c.u16(referee + field::referee_strictness) + 0xaf);
    // Both foul kinds end in the same draw of the severity (1 + a draw below the actor's rating).
    const auto give = [&](std::uint32_t back) {
        const auto rating = std::int32_t(c.u8(actor + field::actor_rating));
        const auto drawn = rating == 0 ? 0 : pool.draw(rating, back);
        c.put8(severity_out, std::uint32_t(drawn) + 1);
        c.put8(kind_out, 4);
        return true;
    };
    if (contact == 0x25) {
        pool.advance(0x1021bb14);
        return pool.sum() % 20 != 0 && give(0x1021bb84);
    }
    pool.advance(0x1021bce0);
    if (pool.sum() % 155 != 0 || std::int8_t(c.u8(c.u32(referee + field::referee_match) + field::match_level)) <= 1) return false;
    return give(0x1021bd64);
}
}
