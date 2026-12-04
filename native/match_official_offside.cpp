// MATCH_OFFICIAL.CPP, the offside call 0x10222290, native-first.
// Stack contract (CLAUDE.md; `tools/stack_contract.py module MATCH_OFFICIAL.CPP`, ref-week): this routine is the one of the unit that
// leaves bytes a reader reads: the import bridge 0x10bf7bbc (BlockMoveData) copies, at several of its calls, stack bytes that the
// prologue's stores at 0x10222290 left (8 bytes in the audit, effect "memory" when scrambled). The prologue is therefore written
// whole by `Frame`: f31 at -8, r19..r31 at -0x44, the link register and the back chain, the frame of 0xe0 bytes. The audit does not say
// which of those stores the 8 bytes are (the double f31 is the likely one); all are kept. Every other stack byte is free: the
// conversions' words and the saved doubles the original spills at sp+0x38..0x8c are native locals here, nothing is filled.
// Callees run at the original's stack pointer (the frame is the original's size), so their own leftovers fall where the original's do.
#include "match_official.hpp"
#include "match_official_detail.hpp"
#include "guest_fpu.hpp"
#include "guest_values.hpp"
#include "match_eng_advance.hpp"
#include "match_eng_team_b.hpp"
#include "match_pl.hpp"
#include <bit>
#include <stdexcept>

namespace cm::aot::match_official {
namespace {
using guest::Fpu;
using guest::Frame;
using detail::Pool;

namespace field {
inline constexpr std::uint32_t referee_match = 0, referee_competition = 4, referee_strictness = 8;  // halfword
inline constexpr std::uint32_t competition_rating = 0x29;                                           // signed byte
inline constexpr std::uint32_t match_first_line = 0x7925, match_second_line = 0x7926;               // signed bytes
inline constexpr std::uint32_t match_first_side = 0x311c, side_size = 0x2350, player_size = 0x1c4, side_players = 20;
inline constexpr std::uint32_t player_state = 0x19, player_row = 0x106, player_skill = 0x10a;       // signed bytes
}
// The unit's table of doubles (TOC -0x5264): the pooled draw's 65535.0 and the conversion bias, then this routine's exponent 3.0,
// zero and the 25.0 added to the cube of the skill.
namespace constant {
inline constexpr std::uint32_t scale = 0x00, bias = 0x08, exponent = 0x30, zero = 0x50, base = 0xb0;
}
namespace toc {
inline constexpr std::int32_t strings = -0x5270, constants = -0x5264, message_buffer = -0x7ba8, success_flag = -0x7bac;
}
constexpr std::uint32_t pitch_distance = 0x1022e760, power = 0x10780fc0, exit_game = 0x1076f7d0;

// The double the original builds on its frame from a signed integer: the high word 0x43300000 beside the integer with its sign bit
// flipped (the bias is subtracted by the caller).
double biased(std::int32_t value) {
    return std::bit_cast<double>((std::uint64_t(0x43300000u) << 32) | (std::uint32_t(value) ^ 0x80000000u));
}
std::int32_t low_word(std::uint64_t bits) { return std::int32_t(std::uint32_t(bits)); }
// divw as the generated pages lower it (a zero divisor faults; INT_MIN / -1 wraps), then mullw and subf, the sign of the bound last.
std::int32_t oriented_remainder(std::int32_t sum, std::int32_t bound) {
    if (bound == 0) throw std::runtime_error("Signed division by zero in translated code");
    const auto quotient = std::int32_t(std::uint32_t(std::int64_t(sum) / bound));
    const auto rest = std::int32_t(std::uint32_t(sum) - std::uint32_t(quotient) * std::uint32_t(bound));
    return bound > 0 ? rest : std::int32_t(0u - std::uint32_t(rest));
}

// One call of the routine: the registers it holds in the original are the parameters and the pool's cells.
struct Offside {
    Cpu& c;
    const Frame& frame;
    std::uint32_t referee;
    std::uint32_t constants = c.toc(toc::constants);
    Fpu fp{c};
    Pool pool{c};
    Offside(Cpu& cpu, const Frame& f, std::uint32_t ref) : c(cpu), frame(f), referee(ref) {}

    std::uint32_t match() const { return c.u32(referee + field::referee_match); }
    void strictness(std::int32_t change) const {
        c.put16(referee + field::referee_strictness, c.u16(referee + field::referee_strictness) + std::uint32_t(change));
    }
    double constant_at(std::uint32_t offset) const { return c.f64(constants + offset); }

    // A draw below a bound that is a byte, a byte times 6 plus 500, or a byte plus 25: none reaches 0x10000, so only the small arm is
    // written (as in the referee's draws); the original tests the bound for 0 first (nothing is drawn).
    std::int32_t draw_small(std::int32_t bound, std::uint32_t back) const { return bound == 0 ? 0 : pool.draw(bound, back); }

    // The draw below the integer part of `total` (25 + the cube of the skill: a word that may pass 0xffff in either direction). Small
    // arm for -0xffff..0xffff; otherwise the scaled form with the second level 0x1021b2a0 (typed, at `random_back`). Each conversion
    // of the double (`fctiwz f0,f31`) is run where the original runs it, so FPSCR ends as the original's.
    std::int32_t draw_power(double total, std::uint32_t refill_back, std::uint32_t random_back) {
        pool.advance(refill_back);
        const auto bound = low_word(fp.fctiwz(0, total));
        const auto sum = pool.sum();
        if (bound <= 0xffff && bound >= -0xffff) return oriented_remainder(sum, bound);
        const auto repeated = low_word(fp.fctiwz(0, total));
        const auto bias = constant_at(constant::bias);
        const auto ratio = fp.fdiv(fp.fsub(biased(repeated), bias), constant_at(constant::scale));
        const auto quotient = sum / 0xffff;
        const auto remainder = std::int32_t(std::uint32_t(sum) - std::uint32_t(quotient) * 0xffffu);
        const auto smaller = std::int32_t(std::uint32_t(repeated) * 10u) / 0xffff;
        const auto scaled = low_word(fp.fctiwz(0, fp.fmul(ratio, fp.fsub(biased(remainder), bias))));
        guest::enter(c, random_back, {std::uint32_t(smaller)});
        const auto second = match_official::random(c, smaller);
        const auto tenth = std::int32_t(std::uint32_t(second) + 5u) / 10;
        auto result = std::int32_t(std::uint32_t(scaled) + std::uint32_t(tenth));
        const auto top = std::int32_t(std::uint32_t(low_word(fp.fctiwz(0, total))) - 1u);
        return result > top ? top : result;
    }

    // The skill's cube plus 25, through the game's pow (the import glue): `pow(skill, 3.0)`, then the draw below it (nothing for 0).
    std::int32_t power_draw(std::int8_t skill, std::uint32_t call_back, std::uint32_t refill_back, std::uint32_t random_back) {
        c.set_f(1, fp.fsub(biased(skill), constant_at(constant::bias)));
        c.set_f(2, constant_at(constant::exponent));
        c.call(power, call_back);
        c.set(2, c.u32(frame.at(0x14)));  // `lwz r2,0x14(r1)`: the glue saved the table of contents there
        const auto total = fp.fadd(constant_at(constant::base), c.f(1));
        const auto zero = constant_at(constant::zero);
        fp.fcmp(0, total, zero);
        if (total == zero) return 0;
        return draw_power(total, refill_back, random_back);
    }

    // The three nearest rows to the offside line and the rows beyond it, for the candidate `player` of the side (see offside_call).
    // `distance` is how far the candidate stands behind the line it is judged against (line - row for the first side, row - line for
    // the second): 2 and 1 call it offside with the skill-weighted draws (the strictness falls), 0 with two draws (it rises), below
    // 0 with one. The back addresses are those of the original's copy of each site.
    struct Sites {
        std::uint32_t first_draw, call, power_refill, power_random, on_line, on_line_second, beyond;
        std::int32_t first_change;
    };
    // Returns whether the player is the answer.
    bool judge(std::uint32_t player, std::int32_t distance, const Sites& site) {
        const auto skill = [&] { return c.i8(player + field::player_skill); };
        if (distance == 2) {
            const auto bound = std::int32_t(skill()) * 6 + 500;
            if (draw_small(bound, site.first_draw) == 0) { strictness(site.first_change); return true; }
        } else if (distance == 1) {
            if (power_draw(skill(), site.call, site.power_refill, site.power_random) == 0) { strictness(-0xf); return true; }
        } else if (distance == 0) {
            pool.advance(site.on_line);
            if (pool.sum() % 3 != 0) {
                const std::int32_t held = skill();
                pool.advance(site.on_line_second);
                if (held < pool.sum() % 18) { strictness(0xf); return true; }
            }
        } else if (distance < 0) {
            const std::int32_t held = skill();
            pool.advance(site.beyond);
            if (held < pool.sum() % 100) return true;
        }
        return false;
    }
};
}

std::uint32_t offside_call(Cpu& c, std::uint32_t referee, std::uint32_t side_raw, std::uint32_t line_raw, std::uint32_t position_raw,
                           std::uint32_t passer) {
    Frame frame(c, 0x10222290, 0xe0, {.first_gpr = 19, .gpr_offset = -0x44, .first_fpr = 31});
    const auto match = [&] { return c.u32(referee + field::referee_match); };
    guest::enter(c, 0x102222dc, {match()});
    if (std::int8_t(match_eng::restart_still_valid(c, match())) != 0) return 0;
    const auto side = std::int8_t(side_raw), line = std::int8_t(line_raw), position = std::int8_t(position_raw);
    // The call concerns a position beyond the offside line of its side's attackers and the line the caller names (the first side
    // looks up the pitch: a position above its parameter and not behind its own line; the second side the other way).
    if (side == 0 && position <= line) return 0;
    if (side == 1 && position >= line) return 0;
    if (side == 0 && position < c.i8(match() + field::match_first_line)) return 0;
    if (side == 1 && position > c.i8(match() + field::match_second_line)) return 0;
    if (passer != 0) {
        guest::enter(c, 0x10222390, {match(), line_raw, side_raw, 0});
        if (std::int8_t(match_eng::count_players_ahead(c, match(), line_raw, side_raw, 0)) == 0) return 0;
    }
    Offside o(c, frame, referee);
    std::uint32_t held = line_raw;  // r19 until a draw replaces it
    if (const auto competition = c.u32(referee + field::referee_competition)) {
        const auto drawn = o.draw_small(std::int32_t(c.i8(competition + field::competition_rating)) + 25, 0x102223e4);
        held = std::uint32_t(drawn);
        if (drawn == 0) {
            o.strictness(-0x4b);
            return 0;
        }
    }
    auto player = match() + field::match_first_side;
    if (player == 0) {
        // The match pointer is the one that makes the first side's rows start at address 0: the original reports an assertion (line
        // 0x408) and ends the game. Its callees read the registers the original holds here (the audit lists r23, r24, r29 and f31 for
        // the report's formatting and the exit): r19..r31 are set as the original has them; f31 is still the caller's.
        const auto strings = c.toc(toc::strings);
        c.set({{19, held}, {20, player}, {21, position_raw}, {22, strings}, {23, c.toc(toc::message_buffer)}, {24, passer}, {25, side_raw},
               {26, referee}, {27, o.constants}, {28, o.pool.salt}, {29, o.pool.start}, {30, o.pool.end}, {31, o.pool.cursor}});
        guest::report_assertion(c, {0x10222548, strings, strings + 0x13, strings + 0x20, frame.at(0x40), frame.at(0x38), 0x408});
        c.set({{0, 0}, {3, 0xffffffffu}, {4, c.toc(toc::success_flag)}});
        c.call(exit_game, 0x10222590);  // the game ends here; an answered exit returns and the original carries on with the rows at 0
    }
    player += std::uint32_t(std::int32_t(side) * std::int32_t(field::side_size));
    const Offside::Sites first{0x102226c4, 0x10222854, 0x10222894, 0x10222984, 0x10222a58, 0x10222ab0, 0x10222b4c, -0x19};
    const Offside::Sites second{0x10222c00, 0x10222d90, 0x10222dd0, 0x10222ec0, 0x10222f94, 0x10222fec, 0x10223088, -0xf};
    for (std::uint32_t index = 0; index < field::side_players; ++index, player += field::player_size) {
        if (c.i8(player + field::player_state) < 0 || player == passer) continue;
        if (passer != 0) {
            // A passer: the candidate counts only when the passer stands in the goal area of the other side, and then a draw (below 4,
            // plus 1) is compared in single precision with the distance from the candidate (0x1022e760, a double) to the passer's cell.
            const auto flag = std::uint32_t(side == 0 ? 1 : 0);
            guest::enter(c, 0x102225d4, {passer, flag});
            if (std::int8_t(match_pl::in_goal_area(c, passer, std::int8_t(flag))) == 0) continue;
            o.pool.advance(0x102225fc);
            const auto total = std::uint32_t(o.pool.sum());
            const auto sign = total >> 31;
            const auto remainder = std::rotl((std::rotl(total, 30) & 0xc0000000u) - sign, 2) + sign;  // `total % 4` as the compiler writes it
            c.set({{3, player}, {4, 4}, {5, position_raw}});
            c.call(pitch_distance, 0x10222638);
            const auto limit = o.fp.fsubs(biased(std::int32_t(remainder + 1)), o.constant_at(constant::bias));
            const auto distance = c.f(1);
            o.fp.fcmp(0, distance, limit);
            if (distance > limit) continue;
        }
        if (side == 0) {
            if (o.judge(player, std::int32_t(c.i8(match() + field::match_first_line)) - c.i8(player + field::player_row), first)) return player;
        } else if (side == 1) {
            if (o.judge(player, std::int32_t(c.i8(player + field::player_row)) - c.i8(match() + field::match_second_line), second)) return player;
        }
    }
    return 0;
}
}
