// GAME.CPP block `develop`: 0x10131e10 (9,124 instructions, ends 0x1013aca0), the daily development of one person: the person's character bytes drift, the
// current ability (the halfword at +4 of the person's player record) moves by a rate drawn from the person's age, the club's and the competition's levels, a run of
// draws from the pooled generator and the injury and morale queries, and the person's favourites and the contract's review follow. It returns one byte in r3; its one
// caller is the generated 0x1011c330 (at 0x10130ac4), which reads r3 only.
//
// Written in three passes (A, B, C) by separate agents, each continuing from the previous one's code (.local/rewrites/game_unit/big_notes.md has the address map
// and every decision):
//   A  0x10131e10..0x10135614  the opening (the sort tables of the first call, the record, the peak age), the character drift, the rate of progress and its effect
//                              on the ratings, the four player values, the noise and the step table, the injury and morale draws, the club's and staff's scaling of a
//                              positive rate, the draws on a young or old person's rate, the rate applied to the ability, the contract review, the last draw
//   B  0x10135614..0x10138a00  the branch on the rate of progress (f30) against the single 5: near the peak (f30 below 5) the ratings move by draws below the step
//                              limit; before it (f30 from 5) by draws below two or three times the limit and the morale count, then by draws below the rate
//   C  0x10138a00..0x1013ac84  from the age test `age > 29` to the epilogue: the ageing of the person's ratings and ability by age band (30-32, 33-34, 35-37, 38 and
//                              over), the two closing calls (0x100c2800, 0x100da5b0) and the return byte (the rate is not 0)
// While part C was still to write the rewrite handed the routine back to the generated body at the part's first instruction and ran it (a draft, never in production);
// pass C wrote it, and the routine is routed.
//
// Registers. The original keeps its TOC cells and constants in r13-r31 for the whole routine and several variables in r13, r14, r16, r18, r20-r22 and f25-f31; a
// callee saves them, and the call trace compares r13-r31 and f14-f31 at every call through the dispatcher, so each variable that the original holds in a register is
// kept in `k` (the GPRs, Kept) or in the FPR itself (c.set_f) and updated where the original's instruction writes it. r15 the person (the argument), r17 the club
// (person +0x24), r19 the person's player record (person +0x14, never null past the opening: its absence is the assertion at 0x1013207c), r24 the table of singles
// (TOC -0x54f8), r25 the table of doubles (the unit's constants, TOC -0x54f4), r26-r29 the pool's salt, start, end and cursor, r30 the injury manager's cell, r31 the
// unit's string pool. r13: the skip-flag address until the age, a signed byte, replaces it (and the last draw's result replaces that); r14: the statistics cell until
// the first noise draw, then the rate; r16 the ability before the change; r18 the morale count; r20 the peak age, then the step bound; r21, r22 scratch.
//
// Callees go through the dispatcher at the original's return addresses (`owner`), never typed: a check leaves the other units' hooks off, so the original runs their
// generated bodies, and a typed owner would leave other r4-r10 than the generated body does (0x100c2800 in part C reads r9 and r10 that 0x10187650 leaves).
#include "aot_runtime.hpp"
#include "game_unit.hpp"
#include "game_unit_detail.hpp"
#include "game_unit_pool.hpp"
#include "rule_fixes.hpp"
#include <bit>

namespace cm::aot::game_unit {
namespace {
// TOC slots of this routine beyond the unit's (game_unit_detail.hpp's toc::).
namespace develop_toc {
inline constexpr std::int32_t
    skip_flag = -0x7bac,          // the address of the byte an assertion report clears
    message_buffer = -0x7ba8,     // the shared message buffer
    progress_values = -0x7458,    // cell: the halfwords (+4 of each 0x48-byte row), sorted, built on the first call
    progress_count = -0x74d4,     // cell: how many rows the table at -0x7b38 has
    progress_pointers = -0x7454,  // cell: pointers to the rows, built on the first call
    progress_rows = -0x7b38,      // cell: the cell holding the first of the 0x48-byte rows
    singles = -0x54f8,            // the table of singles (the slot holds the table's address)
    statistics = -0x7b3c,         // cell: the statistics object (player_stats' first argument, +0x10 and +0x18 two doubles)
    injuries = -0x7ba0,           // cell: the injury manager
    value_steps = -0x5508,        // the table of halfwords the rate indexes
    sort_by_halfword = -0x5504;   // the descriptor of the qsort comparator 0x1013acf0
}
// The person (database_detail.hpp has the full row; these are the bytes this routine reads).
namespace person_field {
inline constexpr std::uint32_t id = 0x00, record_ptr = 0x14, club = 0x24, age = 0x5c /* halfword (its low byte, signed, is the age) */,
                               temperament = 0x63, form = 0x64, drive = 0x65, bearing = 0x66, ambition = 0x67, loyalty = 0x68, professionalism = 0x69;
}
// The person's player record (person +0x14).
namespace player_record {
inline constexpr std::uint32_t current = 0x04, limit = 0x06, rating_b = 0x08, rating_a = 0x0a, rating_c = 0x0c, kind = 0x0f, attribute_10 = 0x10, attribute_11 = 0x11,
                               attribute_12 = 0x12, attribute_13 = 0x13, attribute_14 = 0x14, attribute_15 = 0x15, years = 0x34, level = 0x3c;
}

struct Develop {
    Cpu& c;
    Kept& k;
    Fpu fp;
    Pool pool;
    std::uint32_t person, club, record;
    bool flag_98 = false;  // the byte at sp+0xe8: set when an injured person's draw came out above 30; read once, in apply_rate (dead in parts B and C)

    Develop(Cpu& cpu, Kept& regs) : c(cpu), k(regs), fp(cpu), pool{0, 0, 0, 0}, person(0), club(0), record(0) {}

    // The unit's tables.
    double cn(unsigned index) { return c.f64(k[25] + 8 * index); }
    double fl(unsigned index) { return double(c.f32(k[24] + 4 * index)); }
    static double bits(std::uint32_t low) { return std::bit_cast<double>(std::uint64_t(0x43300000) << 32 | low); }
    double from_signed(std::int32_t value) { return fp.fsub(bits(std::uint32_t(value) ^ 0x80000000u), cn(1)); }
    double from_signed_single(std::int32_t value) { return fp.fsubs(bits(std::uint32_t(value) ^ 0x80000000u), cn(1)); }
    std::int32_t truncated(double value) { return std::int32_t(std::uint32_t(fp.fctiwz(0, value))); }
    double f(unsigned n) { return c.f(n); }
    void put_f(unsigned n, double value) { c.set_f(n, value); }
    std::int32_t age() { return std::int32_t(k[13]); }
    std::int32_t byte_of(std::uint32_t offset) { return sext8(c.u8(person + offset)); }
    void set_byte(std::uint32_t offset, std::int32_t value) { c.put8(person + offset, std::uint32_t(value)); }
    std::int32_t sample(std::uint32_t back) { return next_sample(c, k, pool, back); }
    // The draw below a signed byte or halfword limit (the original's large arm cannot run): nothing is drawn for a limit of 0.
    std::int32_t below(std::int32_t limit, std::uint32_t back) { return limit == 0 ? 0 : draw_small(c, k, pool, limit, back); }
    // The draw below a limit computed from a double (a word: both arms); `result` is the register that holds the first level's quotient at the second call.
    std::int32_t below_word(std::int32_t limit, unsigned result, std::uint32_t refill_back, std::uint32_t call_back) {
        // The limit of a double truncated to 0 reaches the original's small arm, whose divw by 0 is one of the generated pages' quotient-free divisions (its quotient only
        // feeds a mullw by the same divisor: tools/compile_recomp.py's divisions.cpp lists 0x10132d20, 0x101339e4 and 0x101355d4): the quotient is 0, the remainder the
        // sample itself, and a limit that is not above 0 negates it. No fault.
        if (limit == 0) return std::int32_t(0u - std::uint32_t(sample(refill_back)));
        return draw_word(c, k, pool, limit, result, k[25], refill_back, call_back);
    }
    // The draw below a limit that may reach beyond +-0xffff and that the original tests against zero first (a limit of 0 draws nothing and gives 0): a larger one takes the
    // large arm (a double's quotient, then the second level 0x10119e90 called at `call_back`); `result` is the register that holds the quotient at that call.
    std::int32_t below_nonzero(std::int32_t limit, unsigned result, std::uint32_t refill_back, std::uint32_t call_back) {
        return limit == 0 ? 0 : draw_word(c, k, pool, limit, result, k[25], refill_back, call_back);
    }
    // `value + change` at a byte of the player record, held between `minimum` and `maximum` (0x1013aca0, called as the original does: record byte, change, bounds).
    void grow(std::uint32_t offset, std::int32_t change, std::int32_t minimum, std::int32_t maximum) {
        c.put8(record + offset, std::uint32_t(std::uint8_t(add_clamped(c, std::int8_t(c.u8(record + offset)), std::int8_t(change), std::int8_t(minimum), std::int8_t(maximum)))));
    }
    // `bl` to another unit's routine (an owner the original's page calls in place, or a generated one): through the dispatcher at the original's return address, the
    // non-volatile registers as held. A typed call would run the owner's C++ on both sides of a check, where the original's callee runs generated (the checks leave the
    // other units' hooks off) and leaves other volatile registers (0x100c2800 in part C reads r9 and r10, which these callees leave): the dispatcher keeps both alike.
    std::uint32_t owner(std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> args) {
        k.sync();
        return invoke(c, entry, back, args);
    }
    // `bl pow` through the import glue: f1 the base, f2 the exponent; the glue clobbers r2, which the caller reloads from sp+0x14.
    double power(double base, double exponent, std::uint32_t back) {
        c.set_f(1, base);
        c.set_f(2, exponent);
        k.sync();
        invoke(c, 0x10780fc0, back);
        c.set(2, c.u32(c.sp() + 0x14));
        return c.f(1);
    }

    // Opening, assertions and the first call's tables (0x10131e10..0x10132138). Returns false at the missing record's assertion (r3 = 0).
    bool open(Frame& frame, std::uint32_t argument);
    // The character drift (0x10132138..0x10132960): on one draw in ten, the person's character bytes move by draws.
    void drift_character();
    // The rate of progress `f30` from the peak age and its effect on the player record (0x10132960..0x10132fd4).
    void progress_rate();
    // The four player values and the factors f26..f31 from them (0x10132fd4..0x1013329c), the morale count r18 and the growth of the ratings (0x1013329c..0x1013339c).
    void player_values();
    // The noise draws, the table lookups of the rate and its bound (0x1013339c..0x101335d8).
    void noise_and_steps();
    // The injury manager's draws against the person's condition and injury (0x101335d8..0x10133d94): they move the morale count r18 and the rate r14.
    void injury_draws();
    // A positive rate scaled by the club (0x10133d94..0x10134418).
    void scale_rate();
    // The young person's and the old person's draws on the rate (0x10134418..0x10134db0).
    void age_adjust();
    // The rate applied to the ability, and the competition's pull on it (0x10134db0..0x10135228).
    void apply_rate();
    // The contract review the gain may ask for, and the ability held to its limit (0x10135228..0x1013541c).
    void contract_review();
    // The draw that replaces f30 (0x1013541c..0x10135614), the last of part A.
    void close_part_a();
    // Part B (0x10135614..0x10138a00): the branch on the rate of progress f30 against the single 5.
    void part_b();
    // f30 below 5: the person is near or past the peak (0x10135620..0x10136904): the ratings of the record move by draws bounded by the step limit r20.
    void near_peak();
    // f30 above the constant cn(3): far before the peak (0x10136914..0x101375d4): draws bounded by three times the step limit.
    void far_before_peak();
    // f30 between 5 and cn(3) (0x101375d4..0x101382f0): the morale count and the ratings, on draws bounded by twice the step limit.
    void before_peak();
    // The tail of both arms before the peak (0x101382f0..0x10138a00): two draws below the rate r14 against a draw below 100 move two signed ratings.
    void rate_draws();
    // Part C (0x10138a00..0x1013ac84): the ageing of the ratings by the person's age; then the closing calls and the return byte (0x1013ac60..0x1013ac84).
    std::uint32_t part_c();
    // Age 38 and over (0x10138a1c..0x1013943c).
    void age_38_and_over();
    // Ages 35 to 37 (0x1013943c..0x10139c28).
    void ages_35_to_37();
    // Ages 33 and 34 (0x10139c28..0x1013a518).
    void ages_33_to_34();
    // Ages 30 to 32 (0x1013a518..0x1013ac60).
    void ages_30_to_32();

    // The record's signed byte at `offset`.
    std::int32_t rating(std::uint32_t offset) { return sext8(c.u8(record + offset)); }
    // The ability falls by a draw: a draw below the ability (a signed halfword, none for 0) is above the level plus the ambition plus `bonus`; then the ability drops by a
    // sample modulo `modulus`. `draw_back` is the first draw's refill return address, `sample_back` the second one's.
    void ability_falls(std::int32_t bonus, std::int32_t modulus, std::uint32_t draw_back, std::uint32_t sample_back) {
        const auto ability = sext16(c.u16(record + player_record::current));
        k[16] = std::uint32_t(ability);
        k[13] = std::uint32_t(below(ability, draw_back));
        if (std::int32_t(k[13]) <= rating(player_record::level) + byte_of(person_field::ambition) + bonus) return;
        const auto drop = sample(sample_back) % modulus;
        c.put16(record + player_record::current, std::uint32_t(sext16(c.u16(record + player_record::current)) - drop));
    }
    // The rating at `offset` loses a sample modulo `modulus` (plus `plus`): the low byte of the difference.
    void fade(std::uint32_t offset, std::int32_t modulus, std::int32_t plus, std::uint32_t refill_back) {
        const auto lost = sext8(std::uint32_t(sample(refill_back) % modulus + plus));
        c.put8(record + offset, std::uint32_t(rating(offset) - lost));
    }
    // The rating at `offset` loses 1 when a sample is (or, for `when_zero` false, is not) a multiple of three.
    void fade_one_in_three(std::uint32_t offset, std::uint32_t refill_back, bool when_zero = true) {
        if ((sample(refill_back) % 3 == 0) == when_zero) c.put8(record + offset, std::uint32_t(rating(offset) - 1));
    }
    // A sample modulo 2 (-1, 0 or 1; none when 0) moves the signed rating at `offset` (held in -125..125).
    void nudge(std::uint32_t offset, std::uint32_t refill_back) {
        const auto change = sext8(std::uint32_t(sample(refill_back) % 2));
        if (change != 0) grow(offset, change, -0x7d, 0x7d);
    }
};

bool Develop::open(Frame& frame, std::uint32_t argument) {
    // The prologue's loads, in the original's order (r15 the argument; r13..r31 are written here and nowhere else before their later uses).
    k[15] = argument;
    k[13] = c.toc(develop_toc::skip_flag);
    k[20] = c.toc(develop_toc::message_buffer);
    k[21] = c.toc(develop_toc::progress_values);
    k[22] = c.toc(develop_toc::progress_count);
    k[23] = c.toc(develop_toc::progress_pointers);
    k[24] = c.toc(develop_toc::singles);
    k[14] = c.toc(develop_toc::statistics);
    k[25] = c.toc(toc::constants);
    k[26] = c.toc(toc::rng_salt);
    k[27] = c.toc(toc::rng_start);
    k[28] = c.toc(toc::rng_end);
    k[29] = c.toc(toc::rng_cursor);
    k[30] = c.toc(develop_toc::injuries);
    k[31] = c.toc(toc::pool);
    pool = Pool{k[26], k[27], k[28], k[29]};
    person = k[15];
    // The statics: the first call builds the tables (the guard byte starts it).
    const auto guard = c.r(2) - 0x3958, fresh = c.r(2) - 0x3957;
    if (std::int8_t(c.u8(guard)) == 0) {
        c.put8(fresh, 1);
        c.put8(guard, 1);
    }
    k[18] = 0;
    put_f(25, fl(0x16));
    k[17] = c.u32(person + person_field::club);
    club = k[17];
    const auto assertion = [&](std::uint32_t at, std::uint32_t name, std::uint32_t extension, std::uint32_t line) {
        k.sync();
        guest::report_assertion(c, {at, k[31] + 0x34, k[31] + 0x3d, k[31] + 0x4a, frame.at(std::int32_t(name)), frame.at(std::int32_t(extension)), line});
    };
    if (std::int8_t(c.u8(fresh)) != 0) {
        // The values (+4 of each row, a signed halfword) of the table's rows, sorted by value.
        k.sync();
        const auto values = invoke(c, 0x10775130, 0x10131eac, {c.u32(k[22]) << 1});
        c.put32(k[21], values);
        if (c.u32(k[21]) == 0) {
            assertion(0x10131ed0, 0x90, 0x48, 0x166b);
            k.sync();
            invoke(c, 0x1076f7d0, 0x10131f14, {0xffffffffu});
        }
        k[19] = cell(c, develop_toc::progress_rows);
        for (std::int32_t index = 0; index < c.i32(k[22]); ++index, k[19] += 0x48) c.put16(c.u32(k[21]) + std::uint32_t(index) * 2, c.u16(k[19] + 4));
        k.sync();
        invoke(c, 0x10768300, 0x10131f60, {c.u32(k[21]), c.u32(k[22]), 2, c.toc(develop_toc::sort_by_halfword)});
        // The rows' addresses, in the table's order.
        k.sync();
        const auto pointers = invoke(c, 0x10775130, 0x10131f6c, {c.u32(k[22]) << 2});
        c.put32(k[23], pointers);
        if (c.u32(k[23]) == 0) {
            assertion(0x10131f90, 0x70, 0x40, 0x167a);
            k.sync();
            invoke(c, 0x1076f7d0, 0x10131fd4, {0xffffffffu});
        }
        k[19] = cell(c, develop_toc::progress_rows);
        for (std::int32_t index = 0; index < c.i32(k[22]); ++index, k[19] += 0x48) c.put32(c.u32(k[23]) + std::uint32_t(index) * 4, k[19]);
        c.put8(fresh, 0);
    }
    // f28: the statistics object's two doubles' quotient, or the unit's constant when the divisor equals its sentinel.
    const auto object = c.u32(k[14]);
    fp.fcmp(0, c.f64(object + 0x18), cn(0x18));
    put_f(28, c.f64(object + 0x18) == cn(0x18) ? cn(0x17) : fp.fdiv(c.f64(object + 0x10), c.f64(object + 0x18)));
    k[19] = c.u32(person + person_field::record_ptr);
    record = k[19];
    if (record == 0) {
        assertion(0x10132058, 0x50, 0x38, 0x1695);
        return false;
    }
    // The peak age (a signed byte) from the record's attribute bytes, then the age (the signed low byte of the halfword at +0x5c).
    k[20] = 0x1f;
    k[13] = std::uint32_t(sext8(c.u16(person + person_field::age)));
    using namespace player_record;
    if (sext8(c.u8(record + attribute_15)) >= 0xf) k[20] = 0x1c;
    else if (sext8(c.u8(record + attribute_14)) >= 0xf) k[20] = 0x1c;
    else if (sext8(c.u8(record + attribute_13)) >= 0xf) k[20] = 0x1d;
    else if (sext8(c.u8(record + attribute_12)) >= 0xf) k[20] = 0x1e;
    if (c.u8(record + kind) == 0x14) k[20] = 0x21;
    // The sweeper (+0x10) of 15 or more, or the defender (+0x11): the original tests the defender against 0
    // (0x10132128: `extsb.; beq`), so any defender rating gives 31 over the attackers' and midfielders' peaks. The game
    // asks 15, as for the sweeper (rule_fixes.hpp; docs/original-logic-quirks.md, B4). The byte is read only after a
    // sweeper below 15, as the original does.
    else if (sext8(c.u8(record + attribute_10)) >= 0xf ||
             (rule_fixes_enabled() ? sext8(c.u8(record + attribute_11)) >= 0xf : sext8(c.u8(record + attribute_11)) != 0))
        k[20] = 0x1f;
    return true;
}


void Develop::drift_character() {
    namespace pf = person_field;
    using pf::temperament; using pf::drive; using pf::form; using pf::bearing; using pf::ambition; using pf::loyalty; using pf::professionalism;
    // One draw in ten: the person's character bytes move.
    if (sample(0x10132158) % 10 != 0) return;
    // The temperament: up one in three while younger than 25 and below 20, down one in three past 25 and above 1.
    bool older = true;
    if (age() < 0x19 && byte_of(temperament) < 0x14) {
        if (sample(0x101321d0) % 3 == 0) {
            set_byte(temperament, byte_of(temperament) + 1);
            older = false;
        }
    }
    if (older && age() > 0x19 && byte_of(temperament) > 1) {
        if (sample(0x10132254) % 3 == 0) set_byte(temperament, byte_of(temperament) - 1);
    }
    // The drive: one draw in four moves it, up on an even sample (at the cap, through a favourite club instead), down on an odd one (at the floor, the favourite goes).
    if (sample(0x101322b8) % 4 == 0) {
        if (sample(0x10132308) % 2 == 0) {
            if (byte_of(drive) < 0x14) set_byte(drive, byte_of(drive) + 1);
            else {
                const auto replace = sample(0x10132374) % 2;
                owner(0x100da110, 0x101323ac, {person, club, std::uint32_t(replace)});
            }
        } else if (byte_of(drive) < 2) {
            owner(0x100da530, 0x101323dc, {person, club});
        } else set_byte(drive, byte_of(drive) - 1);
    }
    const auto plain = [&](std::uint32_t offset, std::uint32_t first_back, std::uint32_t second_back) {
        if (sample(first_back) % 4 != 0) return;
        if (sample(second_back) % 2 == 0) {
            if (byte_of(offset) < 0x14) set_byte(offset, byte_of(offset) + 1);
        } else if (byte_of(offset) > 1) set_byte(offset, byte_of(offset) - 1);
    };
    plain(form, 0x101323fc, 0x1013244c);
    // The bearing: up by two when the record's rating (+0xa) is at least 0x1a5f, the ambition at least 11, the bearing at most 9 and the age 23 or more; else up by one
    // while the ambition is above 5. Down by two when the bearing is at least 3, the age at most 20 and the rating at least 0x1483, else by one while the ambition is
    // under 15. (The record pointer is read again from the person at each test, as the original does.)
    const auto rating = [&] { return sext16(c.u16(c.u32(person + pf::record_ptr) + 10)); };
    if (sample(0x101324d4) % 4 == 0) {
        if (sample(0x10132524) % 2 == 0) {
            if (byte_of(bearing) < 0x14) {
                if (c.u32(person + pf::record_ptr) == 0 || age() < 0x17 || byte_of(ambition) < 0xb || byte_of(bearing) > 9 || rating() < 0x1a5f) {
                    if (byte_of(ambition) > 5) set_byte(bearing, byte_of(bearing) + 1);
                } else set_byte(bearing, byte_of(bearing) + 2);
            }
        } else if (byte_of(bearing) > 1) {
            if (byte_of(bearing) < 3 || age() > 0x14 || c.u32(person + pf::record_ptr) == 0 || rating() < 0x1483) {
                if (byte_of(ambition) < 0xf) set_byte(bearing, byte_of(bearing) - 1);
            } else set_byte(bearing, byte_of(bearing) - 2);
        }
    }
    // The ambition: up by two below 10 past 28, else by one; down by two when the club exists, the age is at most 22, the ambition at least 3 and the record's rating
    // exceeds both 0x109a and the club's reputation, else by one.
    if (sample(0x1013266c) % 4 == 0) {
        if (sample(0x101326bc) % 2 == 0) {
            if (byte_of(ambition) < 0x14) {
                if (byte_of(ambition) < 10 && age() > 0x1c) set_byte(ambition, byte_of(ambition) + 2);
                else set_byte(ambition, byte_of(ambition) + 1);
            }
        } else if (byte_of(ambition) > 1) {
            if (club == 0 || c.u32(person + pf::record_ptr) == 0 || byte_of(ambition) < 3 || age() > 0x16 || rating() < 0x109b ||
                rating() <= sext16(c.u16(club + club_row::reputation)))
                set_byte(ambition, byte_of(ambition) - 1);
            else set_byte(ambition, byte_of(ambition) - 2);
        }
    }
    plain(professionalism, 0x101327d8, 0x10132828);
    plain(loyalty, 0x101328b0, 0x10132900);
}

void Develop::progress_rate() {
    // f30: how far the age is from the peak, as a single; above 0 it is scaled by the constant 15 (rounded to single).
    put_f(30, from_signed_single(sext8(k[20]) - age()));
    fp.fcmp(0, f(30), fl(5));
    if (f(30) > fl(5)) put_f(30, fp.frsp(fp.fmul(f(30), cn(15))));
    fp.fcmp(0, f(30), fl(5));
    if (!(f(30) < fl(5))) return;
    // Past the peak: the record's years (a signed byte) bound a draw, which when above 14 moves f30 towards 0 (the draw is the numerator of a tenth of a single).
    k[21] = std::uint32_t(sext8(c.u8(record + player_record::years)));
    k[20] = std::uint32_t(below(std::int32_t(k[21]), 0x101329e8));
    if (std::int32_t(k[20]) > 14) {
        const auto product = fp.fmuls(fl(10), f(30));
        fp.fcmp(0, product, fl(5));
        if (product == fl(5)) k[20] = 0;
        else k[20] = std::uint32_t(below_word(truncated(product), 20, 0x10132b68, 0x10132c90));
        put_f(30, fp.fdivs(from_signed_single(std::int32_t(k[20])), fl(10)));
    }
    // The record's three ratings (+0xa, +0x8, +0xc, halfwords) lose ground with age: set to 1 past 45, scaled by constants past 41, by other ones while the age is under
    // the threshold constant 0x17 of the singles, and by a power of the rate (pow(constant, -f30)) otherwise.
    const auto scale = [&](std::uint32_t offset, double factor) {
        c.put16(record + offset, std::uint32_t(truncated(fp.fmul(factor, from_signed(sext16(c.u16(record + offset)))))));
    };
    using namespace player_record;
    if (age() > 0x2d) {
        c.put16(record + rating_a, 1);
        c.put16(record + rating_b, 1);
        c.put16(record + rating_c, 1);
    } else if (age() > 0x29) {
        scale(rating_a, cn(0x3c));
        scale(rating_b, cn(0x3c));
        scale(rating_c, cn(0x34));
    } else {
        fp.fcmp(0, f(30), fl(0x17));
        if (f(30) < fl(0x17)) {
            scale(rating_a, cn(0x3d));
            scale(rating_b, cn(0x3d));
            scale(rating_c, cn(0x3e));
        } else {
            const auto lower = [&](std::uint32_t offset, double base, std::uint32_t back) {
                const auto factor = power(base, -f(30), back);
                c.put16(record + offset, std::uint32_t(truncated(fp.fmul(from_signed(sext16(c.u16(record + offset))), factor))));
            };
            lower(rating_a, cn(0x3f), 0x10132f0c);
            lower(rating_b, cn(0x3f), 0x10132f54);
            lower(rating_c, cn(0x37), 0x10132f9c);
        }
    }
}

void Develop::player_values() {
    using namespace player_record;
    // The four values of the person's player record from the statistics object (0x10303560, the singles' fifth as the prior): f27 (6, 1), f29 (6, 0x11), f31 (1, 0x11),
    // f26 (1, 1). Each lands in its register before the next call, as the original's fmr does.
    const auto value = [&](std::uint32_t back, std::uint32_t category, std::uint32_t kind, unsigned target) {
        c.set_f(1, fl(4));
        owner(0x10303560, back, {c.u32(k[14]), record, category, kind});
        put_f(target, c.f(1));
    };
    value(0x10132fec, 6, 1, 27);
    value(0x1013300c, 6, 0x11, 29);
    value(0x1013302c, 1, 0x11, 31);
    value(0x1013304c, 1, 1, 26);
    // f26 = the share cn(0x40) * f30 + cn(0x30) over cn(8), times the fourth value, held between cn(0x18) and cn(8); the original recomputes it at each test.
    const auto share = [&](std::uint32_t site) { return fp.fmul(fp.fdiv(fp.multiply_add(site, cn(0x40), f(30), cn(0x30)), cn(8)), f(26)); };
    auto bounded = share(0x1013305c);
    fp.fcmp(0, cn(8), bounded);
    bounded = cn(8) >= bounded ? share(0x1013308c) : cn(8);
    fp.fcmp(0, cn(0x18), bounded);
    if (cn(0x18) > bounded) put_f(26, cn(0x18));
    else {
        const auto again = share(0x101330b4);
        fp.fcmp(0, cn(8), again);
        put_f(26, cn(8) >= again ? share(0x101330e0) : cn(8));
    }
    put_f(26, fp.frsp(f(26)));
    // f29: the blend of the values with the club's quality f28 (and the single 0x18 as the weight to reach).
    const auto sum = fp.fadds(f(27), f(26));
    fp.fcmp(0, sum, fl(5));
    if (sum == fl(5)) put_f(29, fp.frsp(fp.fsub(f(28), cn(15))));
    else {
        fp.fcmp(0, sum, fl(0x18));
        if (sum < fl(0x18)) {
            auto part = fp.fmuls(f(31), f(26));
            const auto missing = fp.fsubs(fl(0x18), sum);
            part = fp.multiply_add(0x1013312c, f(29), f(27), part);
            part = fp.fdivs(part, sum);
            part = fp.fmuls(sum, part);
            part = fp.multiply_add(0x10133138, f(28), missing, part);
            put_f(29, fp.frsp(fp.fdiv(part, cn(10))));
        } else {
            auto part = fp.fmuls(f(31), f(26));
            part = fp.multiply_add(0x1013314c, f(29), f(27), part);
            put_f(29, fp.fdivs(part, sum));
        }
    }
    // Before the peak (f30 above 0) f29 gains a share of the first value, and the morale count r18 grows on two draws.
    fp.fcmp(0, f(30), fl(5));
    if (f(30) > fl(5)) {
        const auto top = fp.frsp(fp.fdiv(fp.fmuls(f(30), f(27)), cn(8)));
        put_f(29, fp.fadds(f(29), top));
        const auto roll = sample(0x10133194);
        const auto boost = fp.multiply_add(0x101331b8, f(26), fl(0x16), f(27));
        const auto threshold = from_signed_single(roll % 10 + 5);
        fp.fcmp(0, boost, threshold);
        if (boost > threshold) k[18] = std::uint32_t(sext8(k[18] + 1));
        fp.fcmp(0, f(27), fl(5));
        if (f(27) != fl(5) && sext8(c.u8(record + level)) < 10 && byte_of(person_field::ambition) > 5) {
            if (byte_of(person_field::ambition) > sample(0x10133250) % 26) k[18] += 1;
        }
    }
    // The ratings +0xa and +0x8 scale down by cn(0x41) or cn(0x42) while the age is under 22.
    if (age() < 0x16) {
        const auto total = fp.fadds(f(26), f(27));
        fp.fcmp(0, total, fl(0));
        const auto factor = total > fl(0) ? cn(0x41) : cn(0x42);
        c.put16(record + rating_a, std::uint32_t(truncated(fp.fmul(factor, from_signed(sext16(c.u16(record + rating_a)))))));
        c.put16(record + rating_b, std::uint32_t(truncated(fp.fmul(factor, from_signed(sext16(c.u16(record + rating_b)))))));
    }
    put_f(31, fp.frsp(fp.fmul(cn(0x43), fp.fsub(f(29), f(28)))));
}

void Develop::noise_and_steps() {
    using namespace player_record;
    // Two draws below ten: their difference (in tenths, single) is the noise f29 (r14 holds the first's remainder until the sums below).
    k[14] = std::uint32_t(sample(0x101333cc) % 10);
    const auto second = sample(0x10133424) % 10;
    const auto first_part = fp.frsp(fp.fdiv(from_signed_single(std::int32_t(k[14])), cn(10)));
    const auto second_part = fp.frsp(fp.fdiv(from_signed_single(second), cn(10)));
    put_f(29, fp.fsubs(first_part, second_part));
    // The potential: above the constant cn(0x18) the single of cn(0x44) times pow(the record's limit, cn(0xe)); else the single 5.
    fp.fcmp(0, f(30), cn(0x18));
    double potential;
    if (f(30) > cn(0x18)) {
        const auto grown = power(from_signed(sext16(c.u16(record + limit))), cn(14), 0x101334e4);
        potential = fp.frsp(fp.fmul(cn(0x44), fp.frsp(grown)));
    } else potential = fl(5);
    // The two sums as the original adds them: r20 gets cn(0x45) + f30 + f29, r14 gets ((cn(0x1a) + f31) + potential) added to f30 and then f29.
    auto low = fp.fadd(cn(0x1a), f(31));
    auto high = fp.fadd(cn(0x45), f(30));
    low = fp.fadd(low, potential);
    high = fp.fadd(high, f(29));
    low = fp.fadd(f(30), low);
    k[20] = std::uint32_t(truncated(high));
    low = fp.fadd(f(29), low);
    k[14] = std::uint32_t(truncated(low));
    // Both held to 0..12 by their halfword (a value in range keeps its raw word), then looked up in the table of steps; r20's step is held at -8.
    for (const auto reg : {14u, 20u}) {
        if (sext16(k[reg]) > 12) k[reg] = 12;
        else if (sext16(k[reg]) < 0) k[reg] = 0;
    }
    const auto steps = c.toc(develop_toc::value_steps);
    const auto step_20 = sext16(c.u16(steps + std::uint32_t(sext16(k[20])) * 2));
    k[14] = std::uint32_t(sext16(c.u16(steps + std::uint32_t(sext16(k[14])) * 2)));
    k[20] = std::uint32_t(step_20 < -8 ? -8 : step_20);
}

void Develop::injury_draws() {
    using namespace player_record;
    const auto manager = [&] { return c.u32(k[30]); };
    const auto condition = [&](std::uint32_t back) {
        return sext16(owner(0x10187650, back, {manager(), c.u32(person + person_field::id)}));
    };
    // The injury manager's condition of the person (a halfword, 0x10187650) against a draw: well below it (more than 500 under the draw below 1000) the morale count
    // r18 falls by a draw below 3 (the age over 28) or below 2 (over 24); else, past a second and a third test, the rate (r14) falls by a draw bounded by f30.
    k[21] = std::uint32_t(sample(0x101335dc) % 1000);
    if (condition(0x10133620) < -500 - std::int32_t(k[21])) {
        if (age() > 0x1c) k[18] -= std::uint32_t(sext8(sample(0x1013365c) % 3));
        else if (age() > 0x18) k[18] -= std::uint32_t(sext8(sample(0x101336c8) % 2));
    } else {
        k[21] = std::uint32_t(sample(0x1013371c) % 0x2ee);
        if (condition(0x10133760) > std::int32_t(k[21]) + 0x2ee) {
            fp.fcmp(0, f(30), fl(5));
            if (f(30) > fl(5)) {
                k[21] = std::uint32_t(sample(0x1013379c) % 200);
                if (condition(0x101337e0) > std::int32_t(k[21]) + 1000) {
                    const auto product = fp.fmuls(fl(0x19), f(30));
                    fp.fcmp(0, product, fl(5));
                    if (product == fl(5)) k[21] = 0;
                    else k[21] = std::uint32_t(below_word(truncated(product), 21, 0x1013382c, 0x10133954));
                    k[14] = k[14] - std::uint32_t(sext16(k[21]));
                    if (age() < 0x13) { if (sext16(k[14]) < -8) k[14] = std::uint32_t(-8); }
                    else if (age() < 0x17) { if (sext16(k[14]) < -5) k[14] = std::uint32_t(-5); }
                    else if (age() < 0x1e) { if (sext16(k[14]) < -3) k[14] = std::uint32_t(-3); }
                    else if (sext16(k[14]) < -0x14) k[14] = std::uint32_t(-0x14);
                }
            }
            k[18] -= std::uint32_t(sext8(sample(0x10133aa0) % 3));
        }
    }
    // A person who is injured (0x1018c340 names the injury): a draw below its length (the halfword at +0x34) above 30 sets the rate to minus a draw modulo 5, may lower
    // the count by a draw modulo 2 (one in ten), and marks the byte at sp+0xe8.
    if (manager() != 0) {
        if (owner(0x1018c340, 0x10133af4, {manager(), person}) != 0) {
            const auto injury = owner(0x1018c340, 0x10133b08, {manager(), person});
            k[22] = std::uint32_t(sext16(c.u16(injury + 0x34)));
            k[21] = std::uint32_t(below(std::int32_t(k[22]), 0x10133b3c));
            if (std::int32_t(k[21]) > 0x1e) {
                const auto first = sample(0x10133ca0);
                k[14] = std::uint32_t(sext16(std::uint32_t(-(first % 5))));
                if (sample(0x10133d00) % 10 == 0) k[18] -= std::uint32_t(sext8(sample(0x10133d5c) % 2));
                flag_98 = true;
            }
        }
    }
}

void Develop::scale_rate() {
    // A positive rate is scaled (0x10133d94..0x10134418): without a club by cn(0x12); with one, by a factor f25 (the single the prologue loaded, times the club's
    // standing, the staff's views and the club's competition) bounded between cn(0x22) and cn(0x10), then moved at most five from where it was and held in 2..25.
    if (sext16(k[14]) <= 0) return;
    if (club == 0) {
        k[14] = std::uint32_t(truncated(fp.fmul(cn(0x12), from_signed(sext16(k[14])))));
        return;
    }
    const auto standing = [&](std::int32_t numerator, unsigned divisor_index) { return fp.frsp(fp.fadd(cn(0x34), fp.fdiv(from_signed(numerator), cn(divisor_index)))); };
    if (sext8(c.u8(club + 0x240)) != 0) put_f(25, fp.fmuls(f(25), standing(sext8(c.u8(club + 0x240)), 0x46)));
    else put_f(25, fp.fmuls(f(25), standing(sext16(c.u16(club + club_row::reputation)), 0x47)));
    const bool human = std::int8_t(owner(0x1014c2e0, 0x10133e78, {club, 1, 1, 0, 0})) != 0;
    const auto manager_of_club = c.u32(club + 0x90);
    if (!human && manager_of_club != 0 && c.u32(manager_of_club + 0x1c) != 0)
        put_f(25, fp.fmuls(f(25), standing(sext8(c.u8(c.u32(manager_of_club + 0x1c) + 0x42)), 0x46)));
    else put_f(25, fp.fmuls(f(25), fl(0x1a)));
    // The club's main staff and the five others (r21 from -1 to 4; r16 keeps the last one found): each staff member's ability views move the factor.
    using namespace player_record;
    for (k[21] = std::uint32_t(-1); sext8(k[21]) < 5; k[21] += 1) {
        const auto slot = std::uint32_t(sext8(k[21])) * 4;
        if (sext8(k[21]) == -1) k[16] = c.u32(club + 0x94);
        else if (c.u32(club + slot + 0x160) != 0) k[16] = c.u32(club + slot + 0x160);
        if (k[16] == 0 || c.u32(k[16] + 0x1c) == 0) continue;
        const auto staff = c.u32(k[16] + 0x1c);
        if (c.u32(person + person_field::record_ptr) == 0) {
            k[22] = 5;
        } else {
            if (c.u8(c.u32(person + person_field::record_ptr) + kind) == 0x14) {
                k[22] = owner(0x100d2f50, 0x10133f70, {staff, c.u8(staff + 0x31)});
            } else {
                k[22] = owner(0x100d2f50, 0x10133f84, {staff, c.u8(staff + 0x30)});
            }
            if (std::int8_t(owner(0x100d2f50, 0x10133f98, {staff, c.u8(staff + 0x3b)})) > 0xf)
                k[22] = std::uint32_t(sext8(k[22] + std::uint32_t(sample(0x10133fc4) % 3)));
            if (byte_of(person_field::ambition) < 6) {
                if (sext8(c.u8(staff + 0x34)) < 6) k[22] -= std::uint32_t(sext8(std::uint32_t(sample(0x10134044) % 5 + 1)));
                else if (sext8(c.u8(staff + 0x34)) < 0xf) k[22] -= 1;
            }
            if (byte_of(person_field::bearing) < 6 && sext8(c.u8(staff + 0x34)) > 10) {
                if (std::int8_t(owner(0x100d2f50, 0x101340d8, {staff, c.u8(staff + 0x39)})) < 6) {
                    k[22] -= std::uint32_t(sext8(std::uint32_t(sample(0x10134104) % 5 + 1)));
                } else {
                    if (std::int8_t(owner(0x100d2f50, 0x1013415c, {staff, c.u8(staff + 0x39)})) < 0xf) k[22] -= 1;
                }
            }
        }
        double views;
        if (age() < 0x14) views = fp.frsp(fp.fmul(cn(0x48), fp.fsubs(bits(std::uint32_t(sext8(k[22]) + sext8(c.u8(staff + 0x42)) * 2) ^ 0x80000000u), cn(1))));
        else if (age() < 0x17) views = fp.frsp(fp.fmul(cn(0x48), fp.fsubs(bits(std::uint32_t(sext8(c.u8(staff + 0x42)) + sext8(k[22]) * 2) ^ 0x80000000u), cn(1))));
        else views = fp.fsubs(bits(std::uint32_t(sext8(k[22])) ^ 0x80000000u), cn(1));
        put_f(25, fp.fmuls(f(25), fp.frsp(fp.fadd(cn(0x3c), fp.fdiv(views, cn(0x49))))));
    }
    // The club's competition tier (or, without one, its reputation) over a divisor; above cn(3) it is the single 6.
    double tier;
    if (c.u32(club + 0x30) != 0) tier = fp.frsp(fp.fadd(cn(0x1d), fp.fdiv(from_signed(sext16(c.u16(c.u32(club + 0x30) + 0x18))), cn(0x4a))));
    else tier = fp.frsp(fp.fadd(cn(0x1d), fp.fdiv(from_signed(sext16(c.u16(club + club_row::reputation))), cn(0x4b))));
    fp.fcmp(0, tier, cn(3));
    if (tier > cn(3)) tier = fl(6);
    put_f(25, fp.fmuls(f(25), tier));
    if (sample(0x10134310) % 5 == 0) put_f(25, fl(6));
    fp.fcmp(0, cn(0x22), f(25));
    if (cn(0x22) > f(25)) put_f(25, cn(0x22));
    else {
        fp.fcmp(0, cn(0x10), f(25));
        if (cn(0x10) < f(25)) put_f(25, cn(0x10));
    }
    put_f(25, fp.frsp(f(25)));
    const auto before = sext16(k[14]);
    k[14] = std::uint32_t(truncated(fp.fmuls(from_signed_single(before), f(25))));
    const auto after = sext16(k[14]);
    std::int32_t held;
    if (before - 5 > after) held = before - 5;
    else held = before + 5 >= after ? after : before + 5;
    k[14] = std::uint32_t(sext16(std::uint32_t(held)));
    k[14] = std::uint32_t(sext16(std::uint32_t(sext16(k[14]) < 2 ? 2 : sext16(k[14]) > 0x19 ? 0x19 : sext16(k[14]))));
}

void Develop::age_adjust() {
    // The rate (r14) of a young person (the age under the person's id modulo 4 plus 24) that is negative: a draw below the ambition and, if it is nonzero, a draw below
    // the rate itself, which replaces the rate (a draw below a negative limit is negative or zero). Otherwise the later tests (each a draw against a byte).
    const std::int32_t id = c.i32(person + person_field::id);
    namespace pf = person_field;
    if (age() < id % 4 + 0x18 && sext16(k[14]) < 0) {
        k[21] = std::uint32_t(byte_of(pf::ambition));
        k[16] = std::uint32_t(below(std::int32_t(k[21]), 0x1013447c));
        if (std::int32_t(k[16]) != 0) {
            k[16] = std::uint32_t(below(sext16(k[14]), 0x101345f0));
            k[14] = std::uint32_t(sext16(k[16]));
            return;
        }
    }
    // Younger than 30 with an ambition above 10: a draw below the ambition against a draw below 200 (a hit moves the rate up by a draw below 20, capped at 25).
    if (age() < 0x1e && byte_of(pf::ambition) > 10) {
        k[21] = std::uint32_t(byte_of(pf::ambition));
        k[16] = std::uint32_t(below(std::int32_t(k[21]), 0x101347a0));
        if (std::int32_t(k[16]) > sample(0x101348fc) % 200) {
            const auto bonus = sample(0x1013495c) % 20;
            const auto sum = sext8(k[14] + std::uint32_t(bonus));
            const auto old = sext16(k[14]);
            if (old > (sum <= 0x19 ? sum : 0x19)) k[14] = std::uint32_t(old);
            else k[14] = std::uint32_t(sum <= 0x19 ? sum : 0x19);
            return;
        }
    }
    // Older than the id's remainder plus 26 with an ambition under 6: two draws below the ambition plus 6 (both must be 0), then the rate falls by up to 20, bounded at -25.
    if (age() > id % 4 + 0x1a && byte_of(pf::ambition) < 6) {
        const auto below_ambition = [&](std::uint32_t back) {
            k[21] = std::uint32_t(byte_of(pf::ambition) + 6);
            k[16] = std::uint32_t(below(std::int32_t(k[21]), back));
            return std::int32_t(k[16]) == 0;
        };
        if (below_ambition(0x10134a50) && below_ambition(0x10134bcc)) {
            const auto fall = sample(0x10134d30) % 20;
            const auto sum = sext8(k[14] - std::uint32_t(fall));
            const auto old = sext16(k[14]);
            if (old >= (sum >= -0x19 ? sum : -0x19)) k[14] = std::uint32_t(sum >= -0x19 ? sum : -0x19);
            else k[14] = std::uint32_t(old);
        }
    }
}

void Develop::apply_rate() {
    using namespace player_record;
    namespace pf = person_field;
    const auto manager = [&] { return c.u32(k[30]); };
    // A person of 30 or less, not injured now, whose club exists: when the person's condition is above 0x41a and the rate is negative and large compared with the
    // current ability, the rate is held at -1 or a share of the ability.
    if (age() < 0x1e && !flag_98 && club != 0 && manager() != 0) {
        if (sext16(owner(0x10187650, 0x10134de8, {manager(), c.u32(person + pf::id)})) > 0x41a && sext16(k[14]) < 0) {
            const auto rate_share = fp.fmul(cn(0x4c), from_signed(sext16(k[14])));
            const auto limit_share = fp.fmul(cn(0x38), from_signed(sext16(c.u16(record + current))));
            const auto rate_single = fp.frsp(rate_share);
            fp.fcmp(0, rate_single, limit_share);
            if (rate_single > limit_share) {
                const auto held = [&] { return sext16(std::uint32_t(truncated(fp.fmul(cn(0x38), from_signed(-sext16(c.u16(record + current))))))); };
                k[14] = std::uint32_t(held() >= -1 ? -1 : held());
            }
        }
    }
    // The ability changes by a draw below the rate (r13), held to the player record's limit below.
    k[16] = std::uint32_t(sext16(c.u16(record + current)));
    k[13] = std::uint32_t(below(sext16(k[14]), 0x10134f18));
    c.put16(record + current, std::uint32_t(sext16(c.u16(record + current)) + sext16(k[13])));
    // A club of a competition whose level is under 12000 over the person's gain: on four draws in five the ability is pulled back towards pow(...) of the competition's
    // level, the new value at 0.5 and the difference at 0.1 added up, never below where it was.
    if (club != 0 && c.u32(club + 0x30) != 0 && sext16(c.u16(club + club_row::reputation)) + sext16(c.u16(c.u32(club + 0x30) + 0x18)) * 500 < 12000 &&
        sext16(c.u16(record + current)) > sext16(k[16])) {
        if (sample(0x101350e0) % 5 != 0) {
            const auto grown = power(from_signed(sext16(c.u16(c.u32(club + 0x30) + 0x18))), cn(14), 0x10135148);
            const auto wanted = fp.fdiv(fp.multiply_add(0x1013517c, cn(0x40), grown, from_signed(sext16(c.u16(club + club_row::reputation)))), cn(8));
            const auto target = std::uint32_t(truncated(wanted));
            if (sext16(c.u16(record + current)) > sext16(target)) {
                const auto share_now = fp.fmul(cn(0x19), from_signed(sext16(c.u16(record + current))));
                const auto share_target = fp.fmul(cn(0x22), from_signed(sext16(target)));
                c.put16(record + current, std::uint32_t(truncated(share_now)));
                c.put16(record + current, std::uint32_t(sext16(c.u16(record + current)) + truncated(share_target)));
                if (sext16(c.u16(record + current)) < sext16(k[16])) c.put16(record + current, k[16]);
            }
        }
    }
}

void Develop::contract_review() {
    using namespace player_record;
    namespace pf = person_field;
    const auto manager = [&] { return c.u32(k[30]); };
    // A gain above a draw below 20 (the draw is taken every time) of a person past 80 whose club's news is on, who is not yet known to the human managers (a byte of the
    // 100-byte row of the person under 10), whose club has a manager, who is not injured and not absent, and whose contract (0x10082f90) is of the kind that
    // 0x38 >> 2 == 2 names with a flag byte below zero or above 5: when the club values the person (0x10216830) above the contract's worth (0x102fd640), the
    // review 0x100eba60 is asked for.
    const auto roll = sample(0x10135248) % 20;
    if (sext16(c.u16(record + current)) - sext16(k[16]) > roll && sext16(c.u16(record + current)) > 0x50 && club != 0) {
        if (std::int8_t(owner(0x102cdbf0, 0x101352b8, {cell(c, -0x7bf0), club})) != 0 && c.u8(cell(c, -0x7b9c) + c.u32(person + pf::id) * 100 + 0xa) < 10 &&
            c.u32(club + 0x94) != 0 && manager() != 0) {
            if (owner(0x1018c340, 0x10135304, {manager(), person}) == 0) {
                if (std::int8_t(owner(0x10003dc0, 0x10135320, {cell(c, -0x7b24), person, 0})) == 0) {
                    const auto contract = owner(0x10082f90, 0x1013533c, {cell(c, toc::contract_manager), person, club});
                    if (contract != 0 && (sext8(c.u8(contract + 0x38)) >> 2) == 2 && (sext8(c.u8(contract + 0x44)) < 0 || sext8(c.u8(contract + 0x45)) > 5)) {
                        const auto worth = owner(0x102fd640, 0x10135388, {club, 0, 0});
                        put_f(25, fp.fmul(cn(0x4d), from_signed(std::int32_t(worth))));
                        const auto rated = from_signed(std::int32_t(owner(0x10216830, 0x101353cc, {person, 0xffffffffu, 0x41e88, club, 0xffffffffu, c.u32(club + 0x94)})));
                        fp.fcmp(0, rated, f(25));
                        if (rated > f(25)) owner(0x100eba60, 0x10135404, {person, c.u32(club + 0x94), club, 1});
                    }
                }
            }
        }
    }
    if (sext16(c.u16(record + current)) > sext16(c.u16(record + limit))) c.put16(record + current, c.u16(record + limit));
}

void Develop::close_part_a() {
    // The last of part A: above the single 0x17 the rate of progress f30 is replaced by a draw below its integer part (none when it equals the single 5), as a single.
    fp.fcmp(0, f(30), fl(0x17));
    if (!(f(30) > fl(0x17))) return;
    fp.fcmp(0, f(30), fl(5));
    if (f(30) == fl(5)) k[13] = 0;
    else k[13] = std::uint32_t(below_word(truncated(f(30)), 13, 0x1013545c, 0x10135564));
    put_f(30, from_signed_single(std::int32_t(k[13])));
}

void Develop::part_b() {
    fp.fcmp(0, f(30), fl(5));
    if (!(f(30) >= fl(5))) {
        near_peak();
        return;
    }
    fp.fcmp(0, f(30), cn(3));
    if (f(30) > cn(3)) far_before_peak();
    else before_peak();
    rate_draws();
}

void Develop::near_peak() {
    using namespace player_record;
    // f25: a single from the record's years: cn(0x30) * single(cn(0x25) * years + cn(0x2a)) / cn(8), at least cn(3) (below it the single 6).
    put_f(25, fp.frsp(fp.multiply_add(0x10135658, cn(0x25), from_signed(sext8(c.u8(record + years))), cn(0x2a))));
    put_f(25, fp.frsp(fp.fdiv(fp.fmul(cn(0x30), f(25)), cn(8))));
    fp.fcmp(0, f(25), cn(3));
    if (!(f(25) >= cn(3))) put_f(25, fl(6));
    const auto limit = [&] { return sext16(k[20]); };
    // A draw below the step limit, divided by f25, moves a rating up (held in 1..20).
    const auto step = [&](std::uint32_t offset, std::uint32_t refill_back, std::uint32_t call_back) {
        k[13] = std::uint32_t(below_nonzero(limit(), 13, refill_back, call_back));
        grow(offset, truncated(fp.fdivs(from_signed_single(std::int32_t(k[13])), f(25))), 1, 0x14);
    };
    step(0x1b, 0x101356a8, 0x10135790);
    step(0x1d, 0x10135870, 0x10135958);
    step(0x2e, 0x10135a38, 0x10135b20);
    step(0x34, 0x10135c00, 0x10135ce8);
    step(0x36, 0x10135dc8, 0x10135eb0);
    // The rating at +0x3c also takes the morale count (a single) with the draw.
    k[13] = std::uint32_t(below_nonzero(limit(), 13, 0x10135f90, 0x10136078));
    grow(0x3c, truncated(fp.fadds(from_signed_single(sext8(k[18])), fp.fdivs(from_signed_single(std::int32_t(k[13])), f(25)))), 1, 0x14);
    step(0x3d, 0x1013617c, 0x10136264);
    // A draw below the rate (a signed halfword) moves the signed rating at +0x3a (held in -125..125).
    k[13] = std::uint32_t(below_nonzero(sext16(k[14]), 13, 0x10136344, 0x1013642c));
    grow(0x3a, std::int32_t(k[13]), -0x7d, 0x7d);
    // A rating below 100 (the one at +0x43 also above 0) becomes the larger of cn(0x26) times itself and itself plus five.
    const auto stretch = [&](std::uint32_t offset, bool positive_only) {
        const auto value = sext8(c.u8(record + offset));
        if ((positive_only && value <= 0) || value >= 100) return;
        const auto scaled = fp.fmul(cn(0x26), from_signed(value));
        const auto plus_five = from_signed(value + 5);
        fp.fcmp(0, scaled, plus_five);
        // Both arms compute their value again (the floating-point status follows the last operation).
        const auto chosen = scaled > plus_five ? fp.fmul(cn(0x26), from_signed(value)) : from_signed(value + 5);
        c.put8(record + offset, std::uint32_t(truncated(chosen)));
    };
    stretch(0x43, true);
    // A draw below the person's ambition against a draw modulo 50: a hit moves the rating at +0x21 by a draw modulo 2.
    k[16] = std::uint32_t(byte_of(person_field::ambition));
    k[13] = std::uint32_t(below(std::int32_t(k[16]), 0x101365c8));
    if (std::int32_t(k[13]) > sample(0x10136724) % 50) grow(0x21, sample(0x10136784) % 2, 1, 0x14);
    if (sext8(c.u8(record + attribute_11)) > sample(0x101367e4) % 5 + 15) stretch(0x39, false);
}

void Develop::far_before_peak() {
    // Draws below three times the step limit: tenths of them move the ratings at +0x21, +0x42 and +0x2c; the +0x2f one follows a sample modulo 2 that scales its limit.
    const auto triple = [&](std::uint32_t offset, std::uint32_t refill_back, std::uint32_t call_back) {
        k[13] = std::uint32_t(below_nonzero(3 * sext16(k[20]), 13, refill_back, call_back));
        grow(offset, std::int32_t(k[13]) / 10, 1, 0x14);
    };
    triple(0x21, 0x1013694c, 0x10136a40);
    k[13] = std::uint32_t(sample(0x10136b14) % 2);
    k[16] = std::uint32_t(below_nonzero(sext16(k[20]) * (std::int32_t(k[13]) + 2), 16, 0x10136b74, 0x10136c7c));
    grow(0x2f, std::int32_t(k[16]) / 10, 1, 0x14);
    triple(0x42, 0x10136d74, 0x10136e68);
    triple(0x2c, 0x10136f54, 0x10137048);
    // r13 holds the address of the record's row in the table the game's cell -0x7a7c leads to (+0x6328, eight bytes a row) across the next draw. The row's byte at +4 has
    // a signed nibble in its high half: above a draw modulo 4 plus 3 the morale count rises.
    k[13] = c.u32(cell(c, -0x7a7c) + 0x6328) + (c.u32(c.u32(person + person_field::record_ptr)) << 3);
    const auto roll = sample(0x10137138) % 4;
    const auto nibble = sext8(c.u8(k[13] + 4)) >> 4;
    if (nibble > roll + 3) k[18] = std::uint32_t(sext8(k[18] + 1));
    // A club with a flag byte above a draw modulo 31 forgives a negative morale count.
    if (club != 0) {
        const auto chance = sample(0x101371ac) % 31;
        if (sext8(c.u8(club + 0x240)) > chance && sext8(k[18]) < 0) k[18] = 0;
    }
    using namespace player_record;
    const auto share = [&](std::uint32_t offset, std::uint32_t refill_back, std::uint32_t call_back) {
        k[13] = std::uint32_t(below_nonzero(3 * sext16(k[20]), 13, refill_back, call_back));
        grow(offset, divide(std::int32_t(k[13]), 10 - 2 * sext8(k[18])), 1, 0x14);
    };
    if (sext8(c.u8(record + level)) < sext8(c.u8(record + years)) + 5) share(0x3c, 0x10137258, 0x1013734c);
    share(0x3d, 0x10137430, 0x10137524);
}

void Develop::before_peak() {
    using namespace player_record;
    // A negative morale count: reset to 0 when the years exceed the level by more than 2, or on a draw below the years above a draw modulo 20; else the count moves up by a
    // draw below itself plus one.
    if (sext8(k[18]) < 0) {
        if (sext8(c.u8(record + years)) > sext8(c.u8(record + level)) + 2) k[18] = 0;
        else {
            k[16] = std::uint32_t(sext8(c.u8(record + years)));
            k[13] = std::uint32_t(below(std::int32_t(k[16]), 0x10137634));
            if (std::int32_t(k[13]) > sample(0x10137790) % 20) k[18] = 0;
            else {
                const auto limit = sext8(k[18]) + 1;
                k[13] = std::uint32_t(limit == 0 ? 0 : below(limit, 0x1013780c));
                k[18] = std::uint32_t(sext8(k[18] + k[13]));
            }
        }
    }
    // A positive count with the level above 15 becomes a draw below itself; the count moves the level.
    if (sext8(k[18]) > 0 && sext8(c.u8(record + level)) > 15) {
        k[13] = std::uint32_t(below(sext8(k[18]), 0x101379c4));
        k[18] = std::uint32_t(sext8(k[13]));
    }
    grow(level, std::int32_t(k[18]), 1, 0x14);
    // A level more than five above the years: on a draw below the ambition that comes out 0, a draw modulo 2 lowers it.
    if (sext8(c.u8(record + level)) > sext8(c.u8(record + years)) + 5) {
        k[16] = std::uint32_t(byte_of(person_field::ambition));
        k[13] = std::uint32_t(below(std::int32_t(k[16]), 0x10137b88));
        if (k[13] == 0) c.put8(record + level, std::uint32_t(sext8(c.u8(record + level)) - sample(0x10137cec) % 2));
    }
    const auto doubled = [&](std::uint32_t offset, std::uint32_t refill_back, std::uint32_t call_back) {
        k[13] = std::uint32_t(below_nonzero(2 * sext16(k[20]), 13, refill_back, call_back));
        grow(offset, std::int32_t(k[13]) / 10, 1, 0x14);
    };
    doubled(0x21, 0x10137d58, 0x10137e4c);
    k[13] = std::uint32_t(below_nonzero(2 * sext16(k[20]), 13, 0x10137f30, 0x10138024));
    grow(0x2f, divide(std::int32_t(k[13]), sample(0x101380c4) % 6 + 10), 1, 0x14);
    doubled(0x42, 0x1013814c, 0x10138240);
}

void Develop::rate_draws() {
    // The rate r14 (a signed halfword) bounds a draw (the zero rate draws nothing); a draw modulo 100 below it lets a second draw below the rate move a signed rating (held
    // in -125..125), twice: the ratings at +0x1e and +0x24.
    const auto move = [&](std::uint32_t offset, std::uint32_t first_refill, std::uint32_t first_call, std::uint32_t roll_refill, std::uint32_t second_refill,
                          std::uint32_t second_call) {
        k[13] = std::uint32_t(below_nonzero(sext16(k[14]), 13, first_refill, first_call));
        if (std::int32_t(k[13]) > sample(roll_refill) % 100) {
            k[13] = std::uint32_t(below_nonzero(sext16(k[14]), 13, second_refill, second_call));
            grow(offset, std::int32_t(k[13]), -0x7d, 0x7d);
        }
    };
    move(0x1e, 0x10138320, 0x10138408, 0x10138498, 0x10138508, 0x101385f0);
    move(0x24, 0x101386a8, 0x10138790, 0x10138820, 0x10138890, 0x10138978);
}

void Develop::age_38_and_over() {
    using namespace player_record;
    // A person with the record's byte +0x14 or +0x15 at 20 and an ability above 50: the ability falls by a sample modulo 20 when a draw below it is above the level plus the
    // ambition plus 10; with another byte of +0x10..+0x13 at 20 and such an ability, by a sample modulo 10 when the draw is above the level plus the ambition.
    if (c.u8(record + attribute_14) == 0x14 || c.u8(record + attribute_15) == 0x14) {
        if (sext16(c.u16(record + current)) > 0x32) ability_falls(10, 20, 0x10138a78, 0x10138bf4);
    } else if (c.u8(record + attribute_11) == 0x14 || c.u8(record + attribute_13) == 0x14 || c.u8(record + attribute_10) == 0x14 || c.u8(record + attribute_12) == 0x14) {
        if (sext16(c.u16(record + current)) > 0x32) ability_falls(0, 10, 0x10138cac, 0x10138e24);
    }
    if (rating(0x2e) > 15) fade(0x2e, 3, 0, 0x10138e98);
    else if (rating(0x2e) > 5 && sample(0x10138f10) % 3 == 0) fade(0x2e, 2, 0, 0x10138f68);
    if (rating(0x1b) > 8) fade(0x1b, 3, 1, 0x10138fd0);
    if (rating(0x1b) > 4) fade_one_in_three(0x1b, 0x10139048);
    if (rating(0x36) > 8) fade(0x36, 3, 1, 0x101390bc);
    if (rating(0x36) > 4) fade_one_in_three(0x36, 0x10139134);
    if (rating(0x1d) > 10) fade_one_in_three(0x1d, 0x101391a8);
    if (rating(0x34) > 4) fade_one_in_three(0x34, 0x1013921c);
    if (rating(0x3c) > 7) fade(0x3c, 3, 0, 0x10139290);
    else if (rating(0x3c) > 4) fade_one_in_three(0x3c, 0x10139308);
    if (rating(0x3d) > 7) fade(0x3d, 3, 0, 0x1013937c);
    else if (rating(0x3d) > 4) fade_one_in_three(0x3d, 0x101393f4);
}

void Develop::ages_35_to_37() {
    using namespace player_record;
    if ((c.u8(record + attribute_14) == 0x14 || c.u8(record + attribute_15) == 0x14) && sext16(c.u16(record + current)) > 0x32)
        ability_falls(10, 10, 0x101394a4, 0x10139620);
    if (rating(0x2e) > 17) fade(0x2e, 2, 0, 0x10139694);
    else if (rating(0x2e) > 10 && sample(0x10139700) % 3 == 0) fade(0x2e, 2, 0, 0x10139758);
    if (rating(0x1b) > 15) fade(0x1b, 3, 0, 0x101397c0);
    else if (rating(0x1b) > 5) fade_one_in_three(0x1b, 0x10139838);
    if (rating(0x36) > 15) fade(0x36, 3, 0, 0x101398ac);
    if (rating(0x36) > 5) fade_one_in_three(0x36, 0x10139920);
    if (rating(0x1d) > 10) fade_one_in_three(0x1d, 0x10139994);
    if (rating(0x34) > 8) fade_one_in_three(0x34, 0x10139a08);
    if (rating(0x3c) > 15) fade(0x3c, 3, 0, 0x10139a7c);
    else if (rating(0x3c) > 8) fade_one_in_three(0x3c, 0x10139af4);
    if (rating(0x3d) > 15) fade(0x3d, 3, 0, 0x10139b68);
    else if (rating(0x3d) > 10) fade_one_in_three(0x3d, 0x10139be0);
}

void Develop::ages_33_to_34() {
    using namespace player_record;
    // A person with a kind byte (+0x0f) or +0x11 / +0x12 at 20: an ambition above a sample modulo 11 plus 10 and the record's byte +0x44 above a sample modulo 15 plus 6
    // let a draw below the ambition (not 0) nudge the signed ratings at +0x1e and +0x39 by a sample modulo 2 each.
    if (c.u8(record + attribute_11) == 0x14 || c.u8(record + attribute_12) == 0x14 || rating(kind) != 0) {
        if (byte_of(person_field::ambition) > sample(0x10139c7c) % 11 + 10 && rating(0x44) > sample(0x10139ce8) % 15 + 6) {
            const auto ambition = byte_of(person_field::ambition);
            k[16] = std::uint32_t(ambition);
            k[13] = std::uint32_t(below(ambition, 0x10139d6c));
            if (k[13] != 0) {
                nudge(0x1e, 0x10139ed0);
                nudge(0x39, 0x10139f34);
            }
        }
    }
    if ((c.u8(record + attribute_14) == 0x14 || c.u8(record + attribute_15) == 0x14) && sext16(c.u16(record + current)) > 100) {
        const auto ability = sext16(c.u16(record + current));
        k[16] = std::uint32_t(ability);
        k[13] = std::uint32_t(below(ability, 0x10139fd0));
        if (std::int32_t(k[13]) > rating(level) + byte_of(person_field::ambition) + 0x32) {
            const auto drop = sample(0x1013a14c) % 6;
            c.put16(record + current, std::uint32_t(sext16(c.u16(record + current)) - drop));
        }
    }
    if (rating(0x1b) > 15) fade(0x1b, 2, 0, 0x1013a1bc);
    else if (rating(0x1b) > 10) fade_one_in_three(0x1b, 0x1013a228);
    if (rating(0x36) > 15) fade(0x36, 2, 0, 0x1013a29c);
    else if (rating(0x36) > 10) fade_one_in_three(0x36, 0x1013a308);
    if (c.u8(record + 0x1d) == 0x14) fade_one_in_three(0x1d, 0x1013a378);
    if (rating(0x34) > 15) fade_one_in_three(0x34, 0x1013a3ec);
    if (rating(0x3c) > 18) fade_one_in_three(0x3c, 0x1013a460);
    // The rating at +0x3d loses 1 when the sample is NOT a multiple of three (the other tests lose on a multiple).
    if (c.u8(record + 0x3d) == 0x14) fade_one_in_three(0x3d, 0x1013a4d0, false);
}

void Develop::ages_30_to_32() {
    using namespace player_record;
    // A person with +0x10, +0x11, +0x12 or the kind byte at 20: an ambition above a sample modulo 11 plus 10 and the byte +0x44 above a sample modulo 10 plus 6 let a draw
    // below the ambition (not 0) nudge the signed ratings at +0x1e and +0x39 (each only below 15) by a sample modulo 2.
    if (c.u8(record + attribute_11) == 0x14 || c.u8(record + attribute_12) == 0x14 || c.u8(record + kind) == 0x14 || c.u8(record + attribute_10) == 0x14) {
        if (byte_of(person_field::ambition) > sample(0x1013a578) % 11 + 10 && rating(0x44) > sample(0x1013a5e4) % 10 + 6) {
            const auto ambition = byte_of(person_field::ambition);
            k[16] = std::uint32_t(ambition);
            k[13] = std::uint32_t(below(ambition, 0x1013a664));
            if (k[13] != 0) {
                if (rating(0x1e) < 15) nudge(0x1e, 0x1013a7d8);
                if (rating(0x39) < 15) nudge(0x39, 0x1013a84c);
            }
        }
    } else if (c.u8(record + attribute_15) == 0x14 || c.u8(record + attribute_14) == 0x14 || c.u8(record + attribute_13) == 0x14) {
        // +0x13..+0x15 at 20: an ambition above a sample modulo 6 plus 15 and the byte +0x44 above a sample modulo 11 plus 10; then only the rating at +0x1e (below 15).
        if (byte_of(person_field::ambition) > sample(0x1013a8d8) % 6 + 15 && rating(0x44) > sample(0x1013a940) % 11 + 10) {
            const auto ambition = byte_of(person_field::ambition);
            k[16] = std::uint32_t(ambition);
            k[13] = std::uint32_t(below(ambition, 0x1013a9c0));
            if (k[13] != 0 && rating(0x1e) < 15) nudge(0x1e, 0x1013ab34);
        }
    }
    if (rating(0x1b) > 18) fade_one_in_three(0x1b, 0x1013aba8);
    if (rating(0x36) > 18) fade_one_in_three(0x36, 0x1013ac1c);
}

std::uint32_t Develop::part_c() {
    // The person's age is the signed low byte of the halfword at +0x5c (the original reloads and tests it at each band).
    const auto person_age = [&] { return sext8(c.u16(person + person_field::age)); };
    if (person_age() > 29) {
        if (person_age() > 37) age_38_and_over();
        else if (person_age() > 34) ages_35_to_37();
        else if (person_age() > 32) ages_33_to_34();
        else ages_30_to_32();
    }
    // The closing calls (0x1013ac60), then the byte the caller tests: the rate (a signed halfword in r14) is not 0.
    owner(0x100c2800, 0x1013ac68, {person});
    owner(0x100da5b0, 0x1013ac70, {person});
    return sext16(k[14]) != 0 ? 1u : 0u;
}
}  // namespace

std::uint32_t develop_person(Cpu& c, std::uint32_t person) {
    // The original's frame (stmw r13 at -0x8c, f25-f31 saved by 0x107737fc, 0x180 bytes): a callee saves r13-r31 and f14-f31 below it.
    Kept k(c);
    Frame frame(c, 0x10131e10, 0x180, {.first_gpr = 13, .gpr_offset = -0x8c, .first_fpr = 25});
    Develop d(c, k);
    if (!d.open(frame, person)) return 0;
    d.drift_character();
    d.progress_rate();
    d.player_values();
    d.noise_and_steps();
    d.injury_draws();
    d.scale_rate();
    d.age_adjust();
    d.apply_rate();
    d.contract_review();
    d.close_part_a();
    d.part_b();
    return d.part_c();
}
}
