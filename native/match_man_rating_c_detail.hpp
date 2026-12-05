#pragma once
// The rating_c block's record offsets, stack slots and the phases of 0x10211e70 (match_man_rating_c*.cpp).
// 0x10211e70 rates a person for one place of a side: the same appraisal as 0x10216830 (match_man_rating_b)
// with the place's own roles, the match's form and the human manager's tail added.
//
// Written native-first (2026-12-05; CLAUDE.md's per-reader contract): the values the original keeps in
// r13-r31 and f31 are native locals, the FPSCR's status bits are not kept (native_fp.hpp), no condition
// register is written, and volatile registers are set only as the arguments of calls out. Callers read only
// r3. What later stale reads find stays where they find it (ref-week stack audit, 2026-12-05):
// - the frame: the original's size, LR word, back chain and prologue saves (the caller's r13-r31 and f31,
//   reloaded at return), so every callee runs at the original stack pointer;
// - the frame's own slots, written as the original writes them (the int-to-double words, the truncated
//   results, the date copies, the slots it reads back); values are computed natively, never read back;
// - the registers callees save in their own frames: before each call out the locals are published to
//   r13-r31 and f31 as the original holds them there (publish()). Readers in SHORTLIST_MANAGER, GUI_UTILS
//   (0x1074acd4, which changes memory) and MAIN read those slots.
// Meanings marked "inferred" come from how the values are used; the offsets are the original's.
#include "match_man_rating_b_parts.hpp"
#include "native_fp.hpp"
#include <bit>
#include <optional>

namespace cm::aot::match_man::placement {
using guest::Cpu;
using guest::Frame;
using appraisal::i32;
using appraisal::u32;
using appraisal::bit;
using appraisal::s8;
using appraisal::s16;
using appraisal::reg;
using appraisal::half;
using appraisal::sign_bit;
using appraisal::magic_div;
namespace component = appraisal::component;

constexpr u32 entry = 0x10211e70;
constexpr i32 rejected = -0x2710;
// The stack frame (offsets from the new r1).
namespace at {
constexpr u32 ceiling = 0xb0, limit = 0xb2, has_floor = 0xb4, estimate = 0xb6, judged = 0xb8, judge = 0xbc;
constexpr u32 flag_4 = 0xc0, flag_800 = 0xc4, side_record = 0xc8, side_offset = 0xcc, side_index = 0xd0, player_flags = 0xd4;
// In the caller's frame: the home slots of r6 (low half) and r9.
constexpr u32 role = 0x186, side = 0x190;
// the caller's stack arguments: the floor and the place's words
constexpr u32 floor = 0x198, place_first = 0x19c, place_second = 0x1a0, place_role = 0x1a4, extra = 0x1a8, place_rating = 0x1ac, human = 0x1b0;
}

// ble / bge after fcmpo: the three flags as the original's branches read them (all false for NaN).
struct Compared { bool less, greater, equal; };
inline Compared fcompare(double a, double b) { return {a < b, b < a, a == b}; }

// Where one inlined "born before / within a year" date check keeps its copies (frame offsets) and what
// follows its `bl 0x10717b20`.
struct DateSlots { u32 judge_date, buffer, later_date, return_after_call; };

// The routine's state. The members named after the original's registers are reused as it reuses them
// (later phases read what earlier ones left there), so each keeps one variable.
struct Placement {
    Cpu& c;
    native_fp::Arithmetic fp;
    const u32 base;       // the frame's stack pointer
    u32 relation;         // r13: 0x10082f90's record of the person and the club, or 0; later the role and other records
    u32 adjust;           // r14: the place's first word; later the role, the adjustments, the result
    const u32 person;     // r15
    u32 data;             // r16: the player data (the argument); the human manager's loop counter at the end
    const u32 record;     // r17: the person's record on the side (the argument), or 0
    const u32 flags;      // r18: the components asked for
    const u32 club;       // r19
    u32 judge_arg;        // r20: the judge given; later working values
    u32 second_word;      // r21: the place's second word (low word of its mask); later working values
    u32 alt_role;         // r22: the place's rating halfword (an alternative role mask); later working values
    u32 age;              // r23: the person's age as a signed byte; later the staff fit's sum
    u32 total = 0;        // r24: the sum of the judged abilities
    u32 count = 0;        // r25: how many were summed (read as a signed byte)
    u32 staff;            // r26: the judge's staff data
    u32 second = 0;       // r27: the alternative role's value; later working values
    u32 position = 0;     // r28: the value of the role
    u32 worth;            // r29: the market's worth of the person
    u32 modifier = 0;     // r30
    const u32 doubles;    // r31: the pool at TOC -0x5278
    double f31;           // f31: the caller's, then the trend and form measures (trends(), form())
    const u32 singles;    // the pool at TOC -0x527c
    // Frame slots the original reads back, as locals (each store is made too).
    i32 role = 0;         // 0x186 (lha)
    i32 limit = 10000;    // 0xb2
    i32 ceiling = 100;    // 0xb0
    i32 estimate = 0;     // 0xb6
    i32 judged = -1;      // 0xb8
    bool floor_set = false;  // 0xb4
    u32 judge = 0;        // 0xbc
    u32 flag_4 = 0, flag_800 = 0, player_flags = 0;  // 0xc0, 0xc4, 0xd4
    u32 side_offset = 0, side_record = 0;            // 0xcc, 0xc8
    i32 side_index = 0;                              // 0xd0 (signed byte)

    Placement(Cpu& cpu, u32 frame_base, u32 person, u32 data, u32 record, u32 flags, u32 club, u32 judge);

    double D(u32 offset) const { return c.f64(doubles + offset); }
    double F(u32 offset) const { return double(c.f32(singles + offset)); }
    double conversion() const { return D(0x90); }
    u32 at(u32 offset) const { return base + offset; }
    i32 stat(u32 offset) const { return s8(c.u8(data + offset)); }
    u32 stat_raw(u32 offset) const { return c.u8(data + offset); }
    i32 staff_stat(u32 offset) const { return s8(c.u8(staff + offset)); }
    bool wants(u32 mask) const { return (flags & mask) != 0; }
    i32 counted() const { return s8(count); }
    u32 game() const { return c.toc(-0x7ba0); }
    u32 world() const { return c.toc(-0x7b3c); }
    static i32 divw(i32 a, i32 b) { return i32(u32(divide_signed<4>(reg(a), reg(b)))); }
    bool in_people_table() const;
    i32 floor() const { return c.i32(at(at::floor)); }
    bool floor_fails(bool by_count) const;
    bool inside_window(const DateSlots& slots);
    bool date_before_person(u32 date, u32 copy_at);
    bool judge_date_window(const DateSlots& slots);

    // The compiler's int-to-double idiom: the words 0x43300000 and value ^ 0x80000000 at sp+`offset`, the
    // double they spell (less the pool's 2^52 + 2^31 where the original subtracts it).
    static double biased(i32 value) { return std::bit_cast<double>(std::uint64_t(0x43300000u) << 32 | (reg(value) ^ 0x80000000u)); }
    double pair(u32 offset, i32 value) {
        c.put64(at(offset), std::uint64_t(0x43300000u) << 32 | (reg(value) ^ 0x80000000u));
        return biased(value);
    }
    // fctiwz of `value`, stored (stfd) at sp+`offset`; the low word.
    u32 truncate(u32 offset, double value) {
        const auto bits = fp.fctiwz(0, value);
        c.put64(at(offset), bits);
        return u32(bits);
    }
    // Slot stores of the values kept as locals.
    void store_estimate(i32 value) { estimate = s16(reg(value)); c.put16(at(at::estimate), reg(value)); }
    void store_judged(i32 value) { judged = s16(reg(value)); c.put16(at(at::judged), reg(value)); }
    // r13-r31 and f31 as the original holds them at a call: callees save them in their frames.
    void publish() {
        const u32 values[19] = {relation, adjust, person, data, record, flags, club, judge_arg, second_word, alt_role,
                                age, total, count, staff, second, position, worth, modifier, doubles};
        for (unsigned n = 0; n < 19; ++n) c.set(13 + n, values[n]);
        c.set_f(31, f31);
    }
    // A call out: the arguments the callee reads (tools/register_contract.py), then `bl`.
    u32 call(u32 target, u32 back, std::initializer_list<u32> arguments) {
        unsigned n = 3;
        for (const auto value : arguments) c.set(n++, value);
        publish();
        c.call(target, back);
        return c.r(3);
    }

    // The phases, in the original's order.
    std::optional<i32> begin(u32 role, u32 side);
    void load_context();
    void position_values();
    std::optional<i32> averages();
    void trends();
    void form();
    void overall();
    void place_bonuses();
    void club_factor();
    std::optional<i32> development();
    std::optional<i32> market();
    void staff_fit();
    void side_and_nation();
    void relations();
    void ending();
    i32 finish();

    // Parts.
    void position_value();
    void position_second();
    i32 role_bonus(i32 role);
    i32 wing_back() const;
    i32 average_type(u32 sum_at, u32 first_at, u32 again_at, u32 result_at);
    bool alt_applies() const;
    void form_of_match();
    bool human_manager_on_side(u32 match);
    void flag_4_measure();
    std::optional<i32> judged_estimates();
    template <u32 Site> void add_scaled(double a, double x, double b, bool single);
    template <u32 Site> double narrow(double noise, i32 days);
    bool place_has(u32 mask) const { return (second_word & mask) != 0; }
    bool extra_has(u32 mask) const { return (c.u32(at(at::extra)) & mask) != 0; }
    // The place's role byte (the low byte of the word at 0x1a4).
    bool role_byte_has(u32 mask) const { return (u32(c.u8(at(at::place_role) + 3)) & mask) != 0; }
    u32 scaled_term(u32 pair_at, i32 value, u32 divisor_offset, u32 result_at, double* quotient = nullptr);
    u32 three_attributes(u32 divisor_offset, const u32 (&pairs)[3], const u32 (&results)[3]);
    void scale_modifier(u32 pool_offset);
    void scale_single(double factor);
    void scale_by_age();
    void halves_of_ratings();
    void nation_bias();
    i32 ask_opinion(u32 back);
    void fit_groups();
    void after_groups();
    std::optional<i32> relation_share(u32 first_back, u32 second_back, u32 third_back);
    void scale_by_clock();
};
}
