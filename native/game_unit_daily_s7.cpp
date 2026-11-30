// GAME.CPP block `daily`, section `s7` (0x1012d948..0x10130f5c, 3,461 instructions): the last part of one person's day. Entries 0x1012d948 (a person with a
// player record: the contract review, then the tail), 0x1012f430 (a person without one: the staff arm, then the tail) and 0x1012faa4 (the tail); the one exit is
// 0x10130f5c (the next person).
//
//   arrival         0x1012d948  a manager-job person (job 11) on a contract: an ability draw against the player record's +0xa, the injury, duty, morale and kind
//                               queries, the id-and-day test, and the draws that may end in 0x10649fb0
//   flags           0x1012dfac  the contract's flag word +0x50: for each of seven bits a draw or a query that may clear the bit through 0x1037f7d0
//   review          0x1012eb48  the contract's counter (the high nibble of +0x60) below 10: a draw that raises it and asks 0x10309680 or 0x10309940
//   contract_age    0x1012eda4  else the days since the contract started against a threshold from the person's character (0x1037fa80, 0x10003dc0, 0x10006900)
//   staff_arm       0x1012f430  without a player record: the counter again, then the person's record at +0x1c (two draws, a clamp, 0x100c3870)
//   tail            0x1012faa4  a person without a club: the days since he joined, the player record's ratings lowered by a draw, the record at +0x1c;
//                   0x101303d4  then the injury and advice draws (0x103d4390, 0x10187680, pow, 0x1018c340, 0x101877e0, 0x10186a20, 0x102b7c70, 0x100090a0),
//                   0x10130aac  the day's test and the develop call (this unit's typed routines), and the closing draws (0x10363ca0)
//
// Registers. r13, r15 and r16 are the only non-volatile registers the original writes here: a draw's result and limit, and a few values; each is kept in `k`
// where the original writes it (a callee saves them and the call trace compares them). r7..r10 are leftovers that callees and the loop's last sort read
// (0x10309680 reads r3..r10, 0x10309940 all but r8, 0x103d5e80 r8..r10): the large arm of a draw (draw_word's leave_registers), the bytes loaded at 0x1012ef38.. and
// 0x1012f048.., and the samples at 0x10130998 and 0x10130e14 write them as the original does. Every callee not of this unit goes through the dispatcher at the
// original's return address (d.owner), with the routine's own stack pointer; the day's test and develop are this unit's typed routines.
//
// Dead code of the original that is not written: the test (flags & 1) == 0x10000 at 0x1012e518 never holds (the draw at 0x1012e540 and its refill at 0x1012e560
// never run); the zero tests of the limits at 0x1012fb00 (days above the bound), 0x1012fecc (days above 360) and 0x1013061c (a limit of at least 20) never hold.
#include "game_unit_daily.hpp"
#include "game_unit.hpp"
#include "game_unit_pool.hpp"
#include <stdexcept>

namespace cm::aot::game_unit::daily {

namespace {
// TOC slots this section reads beyond game_unit_detail.hpp's toc:: (each holds the address of a cell; cell(slot) is the cell's word).
namespace s7_toc {
inline constexpr std::int32_t
    injuries = -0x7ba0,     // the injury manager (0x10187680, 0x1018c340, 0x101877e0, 0x10186a20)
    duty = -0x7aa4,         // 0x100e7920's object
    morale = -0x7b40,       // 0x103f43b0's object; its +0x988 is 0x10363ca0's
    counters = -0x7b94,     // 0x10658480 and 0x10649fb0's object
    scheduler = -0x7a7c,    // 0x103d5e80 and 0x103d4390's object
    advisers = -0x7b24,     // 0x10003dc0, 0x10006900 and 0x100090a0's object
    statistics = -0x7b3c,   // 0x10309680 and 0x10309940's object
    league_id = -0x7a70,    // a cell: an id compared with a league record's +8
    transfers = -0x7a64;    // 0x102b7c70's object
}
namespace person_at {
inline constexpr std::uint32_t id = 0x00, nation = 0x0c /* word: a nation's record */, second_nation = 0x10, player = 0x14, record = 0x1c /* word: a record whose halfwords
    +0x24..+0x2c this section changes (null: none) */, second_record = 0x20, club = 0x24, joined_day = 0x4c /* signed halfword */, joined_year = 0x4e /* unsigned halfword */,
    age = 0x5c /* halfword whose low byte, signed, is the age */, years_here = 0x5e /* unsigned byte */, form = 0x61 /* signed byte */, job = 0x62, temperament = 0x63,
    drive = 0x65, bearing = 0x66, ambition = 0x67, professionalism = 0x69;
}
namespace club_at {
inline constexpr std::uint32_t nation = 0x2c /* word: the club's nation record (+0x74, +0x117, +0x119) */, competition = 0x30, reputation = 0x1ec /* signed halfword */;
}
namespace contract_at {
inline constexpr std::uint32_t level = 0x45 /* signed byte */, day = 0x28 /* signed halfword: its start */, year = 0x2a /* unsigned halfword */, morale = 0x4c /* signed byte: held in +-100 */,
    flags = 0x50 /* word */, counter = 0x60 /* byte: the high nibble is a counter 0..15 */;
}
namespace player_at {
inline constexpr std::uint32_t ability = 0x04, rating_8 = 0x08, rating_a = 0x0a, rating_c = 0x0c, count = 0x34 /* signed byte */;
}
namespace record_at {
inline constexpr std::uint32_t value = 0x24, limit = 0x26, ratio = 0x28, base = 0x2a, share = 0x2c;  // signed halfwords
}
// The contract's flag bits the review tests; 0x1037f7d0(contract, bit) clears one.
namespace flag {
inline constexpr std::uint32_t a = 0x200, b = 0x400, c = 0x80, d = 0x10000, e = 0x800000, f = 0x4000, g = 0x8000, h = 0x20000, i = 0x20;
}

struct Day {
    Daily& d;
    Cpu& c;
    Kept& k;
    Fpu& fp;
    std::uint32_t person, club, contract, player, date;

    explicit Day(Daily& daily)
        : d(daily), c(daily.c), k(daily.k), fp(daily.fp), person(daily.k[reg::person]), club(daily.k[reg::club]), contract(daily.k[reg::contract]),
          player(daily.k[reg::player]), date(daily.k[reg::game_date]) {}

    std::int32_t byte(std::uint32_t at) { return sext8(c.u8(at)); }
    std::int32_t half(std::uint32_t at) { return sext16(c.u16(at)); }
    std::uint32_t cell(std::int32_t slot) { return c.u32(c.toc(slot)); }
    double cn(unsigned offset) { return d.cn(offset / 8); }  // `lfd fX,offset(r19)`
    std::uint32_t nation() { return c.u32(club + club_at::nation); }
    std::uint32_t counter() { return c.u8(contract + contract_at::counter) >> 4 & 0xf; }
    std::int32_t drive_and_ambition() { return byte(person + person_at::drive) + byte(person + person_at::ambition); }
    static std::int32_t halved(std::int32_t value) { return (value + (value < 0 ? 1 : 0)) >> 1; }  // rlwinm/add/srawi: a truncating division by 2
    // r13, r15 and r16 as the original writes them.
    void set13(std::int32_t value) { k[13] = std::uint32_t(value); }
    void set15(std::int32_t value) { k[15] = std::uint32_t(value); }
    void set16(std::int32_t value) { k[16] = std::uint32_t(value); }
    // A callee's byte answer, sign-extended (`extsb.`).
    std::int32_t answer(std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> arguments) { return sext8(d.owner(entry, back, arguments)); }
    std::int32_t sample(std::uint32_t back) { return d.sample(back); }

    // The pooled draw below `limit` (nothing is drawn for 0), as the original inlines it: the small arm, or past +-0xffff the large arm whose second level
    // is 0x10119e90 at `call_back`; `result` is the register that holds the first level's quotient there and the answer afterwards. The large arm leaves r4..r8 as
    // the original does (leave_registers: r7 and r8 reach later callees).
    std::int32_t draw(std::int32_t limit, unsigned result, std::uint32_t refill_back, std::uint32_t call_back) {
        const auto value = limit == 0 ? 0 : draw_word(c, k, d.pool, limit, result, k[reg::constants], refill_back, call_back, true);
        k[result] = std::uint32_t(value);
        return value;
    }
    // The limit is kept in r15 (the original's `lbz/extsb. r15` or `subfic r15`), the answer in r13.
    std::int32_t draw_13(std::int32_t limit, std::uint32_t refill_back, std::uint32_t call_back) {
        set15(limit);
        return draw(limit, 13, refill_back, call_back);
    }
    // The contract's morale byte moved by `change` and held in -100..100.
    void adjust_morale(std::int32_t change) {
        const auto value = byte(contract + contract_at::morale) + change;
        c.put8(contract + contract_at::morale, std::uint32_t(value > 100 ? 100 : value < -100 ? -100 : value));
    }
    void clear_flag(std::uint32_t bit, std::uint32_t back) { d.owner(0x1037f7d0, back, {contract, bit}); }
    // The statistics object's ask after the counter's raise: 0x10309680 at a counter of 1, else 0x10309940 up to 10. r8..r10 are the leftovers they read.
    void raise_counter_and_ask(std::uint32_t back_one, std::uint32_t back_other);
    // The held maximum of the player record's ratings: cn(0x1c8) times the ability against the rating lowered by `delta` (0x1012fd0c..0x1012fe6c).
    std::int32_t held(std::int32_t delta);

    void arrival();
    void flags();
    bool review();
    void contract_age();
    void staff_arm();
    void tail();
    void lower_ratings(std::int32_t days);
    void record_ratings(std::int32_t delta);
    void injury_advice();
    void develop_and_closing();
    void ask_morale(std::uint32_t back) { d.owner(0x10363ca0, back, {c.u32(cell(s7_toc::morale) + 0x988), person, 1}); }
};

void Day::raise_counter_and_ask(std::uint32_t back_one, std::uint32_t back_other) {
    if (counter() < 10) {
        const auto value = c.u8(contract + contract_at::counter);
        c.put8(contract + contract_at::counter, (value & ~0xf0u) | ((counter() + 1) << 4 & 0xf0));
    }
    const auto at = counter();
    const auto statistics = cell(s7_toc::statistics);
    const auto nation_byte = c.u8(nation() + 0x119);
    if (at == 1) d.owner(0x10309680, back_one, {statistics, person, nation_byte, 1, 1});
    else if (at <= 10) d.owner(0x10309940, back_other, {statistics, person, nation_byte, 1, 1});
}

// 0x1012d948..0x1012dfac.
void Day::arrival() {
    if (c.u8(person + person_at::job) != 0xb) return;
    if (sext8(c.u16(person + person_at::age)) <= 0x17) return;
    if (sext8(c.u8(d.local(local::club_moved))) != 0) return;
    if (c.u32(club + club_at::competition) == 0) return;
    if (byte(contract + contract_at::level) <= 2) return;
    // r15 the limit 3250 - 50 temperament + 25 professionalism: bytes keep it within +-0xffff (nothing is drawn for 0).
    const std::int32_t limit = 0xcb2 - byte(person + person_at::temperament) * 0x32 + byte(person + person_at::professionalism) * 0x19;
    const auto drawn = draw_13(limit, 0x1012d9d8, 0x1012dab0);
    if (half(player + player_at::rating_a) <= drawn + 0xfa0) return;
    if (answer(0x10187680, 0x1012db34, {cell(s7_toc::injuries), person}) == 2) return;
    if (answer(0x100e7920, 0x1012db5c, {cell(s7_toc::duty), person, c.u32(club + club_at::competition), 1, 0}) != 0) return;
    if (answer(0x103f43b0, 0x1012db78, {cell(s7_toc::morale), person, 0}) == 0) return;
    // The contract's kind (0x1007c140 asked up to three times): 1, 2 or 3.
    const auto kind = [&](std::uint32_t back) { return answer(0x1007c140, back, {c.u32(k[reg::contract_manager]), person, contract}); };
    if (kind(0x1012db90) != 1 && kind(0x1012dbac) != 2 && kind(0x1012dbc8) != 3) return;
    if (answer(0x100d3150, 0x1012dbe0, {person, club}) != 0) return;
    if (byte(person + person_at::temperament) <= 10) return;
    // The id plus the game day, remainder 14, must be 5.
    const auto sum = std::int32_t(c.u32(person + person_at::id) + std::uint32_t(half(date + date_layout::day)));
    if (sum % 14 != 5) return;
    bool second = true;
    if (answer(0x10658480, 0x1012dc40, {cell(s7_toc::counters), person}) != 0) {
        const auto first = draw_13(byte(person + person_at::ambition), 0x1012dc7c, 0x1012dd54);
        // A draw below the ambition under the sample's remainder of 6 goes straight to the call.
        if (first < sample(0x1012ddd8) % 6) second = false;
    }
    if (second && draw_13(byte(person + person_at::ambition), 0x1012de48, 0x1012df20) != 0) return;
    d.owner(0x10649fb0, 0x1012dfac, {cell(s7_toc::counters), person, club, 3, 0, 0});
}

// 0x1012dfac..0x1012eb48.
void Day::flags() {
    const auto word = [&] { return c.u32(contract + contract_at::flags); };
    struct Plain { std::uint32_t bit, base, refill, call, back; };
    static constexpr Plain plain[] = {{flag::a, 0x32, 0x1012e000, 0x1012e0d8, 0x1012e150}, {flag::b, 0x28, 0x1012e1a4, 0x1012e27c, 0x1012e2f4},
                                      {flag::c, 0x69, 0x1012e348, 0x1012e420, 0x1012e498}};
    for (const auto& step : plain) {
        if ((word() & step.bit) == 0) continue;
        if (draw_13(std::int32_t(step.base) - drive_and_ambition(), step.refill, step.call) == 0) clear_flag(step.bit, step.back);
    }
    if ((word() & flag::d) != 0) {
        adjust_morale(-5);
        if (answer(0x100d3150, 0x1012e4fc, {person, 0}) != 0) clear_flag(flag::d, 0x1012e514);
        // else the original tests (flags & 1) == 0x10000, never true: its draw does not run.
    }
    if ((word() & flag::e) != 0) {
        adjust_morale(-5);
        if (answer(0x103f43b0, 0x1012e720, {cell(s7_toc::morale), person, 0}) != 0) {
            clear_flag(flag::e, 0x1012e738);
        } else {
            bool again = true;
            if (std::int32_t(c.u32(person + person_at::id)) % 14 == 0 && draw_13(byte(person + person_at::professionalism) + 5, 0x1012e7a0, 0x1012e878) == 0) {
                clear_flag(flag::e, 0x1012e8f4);
                again = false;
            }
            if (again && answer(0x103f43b0, 0x1012e90c, {cell(s7_toc::morale), person, 0}) == 0) {
                clear_flag(flag::e, 0x1012e924);
                adjust_morale(15);
            }
        }
    }
    if ((word() & flag::f) != 0 && draw_13(0x64 - drive_and_ambition(), 0x1012e9c4, 0x1012ea9c) == 0) clear_flag(flag::f, 0x1012eb14);
    // 0x103d5e80 reads r8..r10 (the leftovers) besides r3 and r4.
    if ((word() & flag::g) != 0 && answer(0x103d5e80, 0x1012eb30, {cell(s7_toc::scheduler), person}) == 0) clear_flag(flag::g, 0x1012eb48);
}

// 0x1012eb48..0x1012eda4: true when the counter's draw ended the review (the original's `b 0x1012faa4`).
bool Day::review() {
    if (counter() >= 10) return false;
    const auto form = d.from_signed(byte(person + person_at::form));
    const auto limit = d.truncated(fp.multiply_add(0x1012eb88, cn(0x1a8), form, cn(0x40)));
    if (draw_13(limit, 0x1012ebc8, 0x1012eca0) != 0) return false;
    raise_counter_and_ask(0x1012ed68, 0x1012eda0);
    return true;
}

// 0x1012eda4..0x1012f430.
void Day::contract_age() {
    if (nation() == c.u32(person + person_at::nation)) return;
    if (nation() == c.u32(person + person_at::second_nation)) return;
    if (byte(person + person_at::form) >= 10) return;
    if (sample(0x1012edf4) % 30 != 0) return;
    // The days since the contract started: the years' difference by 365 plus the days'.
    std::int32_t days = std::int32_t(c.u16(date + date_layout::year) - c.u16(contract + contract_at::year)) * 0x16d + (half(date + date_layout::day) - half(contract + contract_at::day));
    const auto person_nation = c.u32(person + person_at::nation);
    // Halved when both nations share a league record (for a record over 7000), else when the person's league differs from the cell's id.
    bool done = false;
    if (half(player + player_at::rating_c) > 0x1b58 && c.u32(nation() + 0x74) == c.u32(person_nation + 0x74)) {
        days = halved(days);
        done = true;
    }
    if (!done && c.u32(person_nation + 0x74) != 0 && std::int32_t(c.u32(c.u32(person_nation + 0x74) + 8)) != std::int32_t(cell(s7_toc::league_id))) days = halved(days);
    // 0x100dc4d0's answer (a record of the person's offer) naming the person's nation: the days scaled by cn(0x148).
    if (const auto query = c.u32(d.local(local::person_query)); query != 0 && c.u32(query + 0xc) == person_nation)
        days = d.truncated(fp.fmul(cn(0x148), d.from_signed(days)));
    if (sext8(c.u8(person_nation + 0x117)) != sext8(c.u8(nation() + 0x117))) {
        const auto id = std::int32_t(c.u32(person + person_at::id));
        const auto age = sext8(c.u16(person + person_at::age));
        const auto drive = byte(person + person_at::drive);
        const auto ambition_byte = c.u8(person + person_at::ambition);
        const std::int32_t threshold = id % 200 + byte(person + person_at::form) * 20 + 0x190 - (age - 0x14) * 20 + drive * 0x32 + sext8(ambition_byte) * 0x32;
        // Leftovers: r7 = the drive * 50, r8 = the age - 20, r9 = the ambition byte as loaded.
        c.set(7, std::uint32_t(drive * 0x32));
        c.set(8, std::uint32_t(age - 0x14));
        c.set(9, ambition_byte);
        if (days > threshold) {
            if ((c.u32(contract + contract_at::flags) & (flag::h | flag::i)) != 0) return;
            adjust_morale(-5);
            d.owner(0x1037fa80, 0x1012f020, {contract, flag::h, 0});
            return;
        }
    }
    if (days > 0x32 && days < 0x1f4) {
        const auto nibble = std::int32_t(counter());
        const auto morale = byte(contract + contract_at::morale);
        // Leftovers: r7 = the morale (extended) with its sign bit flipped, r8 = the counter.
        c.set(7, std::uint32_t(morale) ^ 0x80000000u);
        c.set(8, std::uint32_t(nibble));
        const auto morale_double = d.from_signed(morale);
        const auto weight = fp.multiply_add(0x1012f0b4, cn(0x28), morale_double, d.from_signed(nibble * nibble * 0xf));
        const auto difference = fp.fsub(weight, d.from_signed(days));
        fp.fcmp(0, difference, cn(0x1b0));
        if (difference < cn(0x1b0)) {
            if ((c.u32(contract + contract_at::flags) & flag::i) == 0) {
                adjust_morale(-0x32);
                d.owner(0x1037fa80, 0x1012f130, {contract, flag::i, 0});
                return;
            }
            adjust_morale(-10);
            if (answer(0x10003dc0, 0x1012f194, {cell(s7_toc::advisers), person, 0}) != 0) return;
            if (answer(0x103f43b0, 0x1012f1b0, {cell(s7_toc::morale), person, 0}) != 0) return;
            if (byte(person + person_at::drive) >= 5) return;
            if (sample(0x1012f1e8) % 12 != 0) return;
            if (draw_13(byte(person + person_at::bearing), 0x1012f258, 0x1012f330) != 0) return;
            if (c.u32(person + person_at::player) == 0) return;
            if (half(c.u32(person + person_at::player) + player_at::rating_a) <= 0xcb2) return;
            if (byte(contract + contract_at::morale) >= -0x32) return;
            d.owner(0x10006900, 0x1012f3e0, {cell(s7_toc::advisers), person, 0, 0});
            return;
        }
    }
    if (std::int32_t(counter()) < 4) return;
    if ((c.u32(contract + contract_at::flags) & flag::i) == 0) return;
    if (answer(0x10003dc0, 0x1012f418, {cell(s7_toc::advisers), person, 0}) != 0) return;
    clear_flag(flag::i, 0x1012f42c);
}

// 0x1012f430..0x1012faa4: a person without a player record.
void Day::staff_arm() {
    if (c.u32(person + person_at::record) == 0) return;
    if (contract != 0 && counter() < 10) {
        const auto form = d.from_signed(byte(person + person_at::form));
        const auto limit = d.truncated(fp.multiply_add(0x1012f484, cn(0x1a8), form, cn(0x40)));
        if (draw_13(limit, 0x1012f4c4, 0x1012f59c) == 0) raise_counter_and_ask(0x1012f664, 0x1012f69c);
    }
    if (club == 0) return;
    if (c.u8(person + person_at::job) == 5) return;
    // The record's +0x2a: cn(0x1b8) times itself plus cn(0x1c0) times half of (the club's reputation + 50 the record's +0x24).
    auto rec = c.u32(person + person_at::record);
    const auto mixed_reputation = std::int32_t(std::uint32_t(half(club + club_at::reputation)) + std::uint32_t(half(rec + record_at::value)) * 0x32);
    const auto base = d.from_signed(half(rec + record_at::base));
    const auto reputation = d.from_signed(sext16(std::uint32_t(halved(mixed_reputation))));
    const auto scaled = fp.fmul(cn(0x1c0), reputation);
    c.put16(rec + record_at::base, std::uint32_t(d.truncated(fp.multiply_add(0x1012f724, cn(0x1b8), base, scaled))));
    // Two samples (a remainder of 6, then of `modulus`) move the value by their difference; held at the limit; 0x100c3870 follows.
    const auto move = [&](std::uint32_t first_back, std::uint32_t second_back, std::int32_t modulus) {
        set13(sample(first_back) % 6);
        const auto second = sample(second_back) % modulus;
        rec = c.u32(person + person_at::record);
        c.put16(rec + record_at::value, std::uint32_t(half(rec + record_at::value) + sext16(k[13] - std::uint32_t(second))));
    };
    const auto clamp = [&] {
        rec = c.u32(person + person_at::record);
        if (half(rec + record_at::value) > half(rec + record_at::limit)) c.put16(c.u32(person + person_at::record) + record_at::value, c.u16(rec + record_at::limit));
    };
    if (sext8(c.u16(person + person_at::age)) < 0x28) {
        if (sample(0x1012f768) % 4 != 0) move(0x1012f7b8, 0x1012f80c, 3);
        else move(0x1012f87c, 0x1012f8d0, 6);
        clamp();
        d.owner(0x100c3870, 0x1012f950, {person});
    } else {
        if (sample(0x1012f974) % 20 != 0) return;
        move(0x1012f9d0, 0x1012fa24, 6);
        clamp();
        d.owner(0x100c3870, 0x1012faa4, {person});
    }
}

std::int32_t Day::held(std::int32_t delta) {
    const auto ability = d.from_signed(half(player + player_at::ability));
    const auto scaled = fp.fmul(cn(0x1c8), ability);
    const auto lowered = d.from_signed(half(player + player_at::rating_a) - delta);
    fp.fcmp(0, scaled, lowered);
    if (scaled > lowered) return d.truncated(fp.fmul(cn(0x1c8), d.from_signed(half(player + player_at::ability))));
    return d.truncated(d.from_signed(half(player + player_at::rating_a) - delta));
}

// 0x1012fb10..0x1012fea4: the days beyond the bound (r16) lower the ratings of the player record by a draw below them.
void Day::lower_ratings(std::int32_t days) {
    const auto excess = days - std::int32_t(c.u8(person + person_at::years_here)) * 2 - 0x3c;
    set16(excess);
    // The original tests `excess` against 0 first (never 0 here: the days exceed the bound).
    const auto drawn = draw(excess, 15, 0x1012fb30, 0x1012fc08);
    set15(sext16(std::uint32_t(drawn)));
    if (std::int32_t(c.u8(person + person_at::years_here)) > sample(0x1012fc90) % 30) set15(sext16(std::uint32_t(halved(sext16(k[15])))));
    const auto delta = sext16(k[15]);
    if (delta <= 0) return;
    c.put16(player + player_at::rating_a, std::uint32_t(held(delta)));
    c.put16(player + player_at::rating_8, std::uint32_t(held(delta)));
    const auto five = half(player + player_at::ability) * 5, lowered = half(player + player_at::rating_a) - delta;
    c.put16(player + player_at::rating_c, std::uint32_t(five > lowered ? half(player + player_at::ability) * 5 : lowered));
}

// 0x10130294..0x101303d4: the record at +0x1c: three ratings held by the maxima of the value times 35 (5) and the base lowered by half the draw.
void Day::record_ratings(std::int32_t delta) {
    const auto lower = halved(delta);
    const auto rec = [&] { return c.u32(person + person_at::record); };
    const auto hold = [&](std::uint32_t target, std::int32_t factor) {
        const auto lowered = half(rec() + record_at::base) - lower, scaled = half(rec() + record_at::value) * factor;
        c.put16(rec() + target, std::uint32_t(scaled > lowered ? half(rec() + record_at::value) * factor : half(rec() + record_at::base) - lower));
    };
    hold(record_at::base, 0x23);
    hold(record_at::ratio, 0x23);
    hold(record_at::share, 5);
}

// 0x1012faa4: the tail's first part (a person without a club); returns after `b 0x101303d4` at every end.
void Day::tail() {
    if (club != 0) return;
    const auto days = std::int32_t(c.u16(date + date_layout::year) - c.u16(person + person_at::joined_year)) * 0x16d + (half(date + date_layout::day) - half(person + person_at::joined_day));
    set13(days);
    if (days <= std::int32_t(c.u8(person + person_at::years_here)) * 2 + 0x3c) return;
    if (player != 0 && days < 0x20d) lower_ratings(days);
    if (c.u32(person + person_at::record) == 0 || c.u32(person + person_at::second_record) != 0) return;
    if (days <= 0x168 || days >= 0x20d) return;
    // A draw below the days beyond 360 (a byte: the small arm), scaled by cn(0x78); halved or drawn again for a person whose nation's byte +0x120 is 0.
    set15(draw(days - 0x168, 15, 0x1012fefc, 0x1012ffe4));
    set15(d.truncated(fp.fmul(cn(0x78), d.from_signed(std::int32_t(k[15])))));
    if (byte(c.u32(person + person_at::nation) + 0x120) == 0) {
        const auto limit = sext16(k[15]);
        // nothing is drawn for a limit of 0 (r13 = 0)
        set13(draw(limit, 13, 0x101300bc, 0x101301a4));
        set15(sext16(k[13]));
    }
    if (std::int32_t(c.u8(person + person_at::years_here)) > sample(0x10130238) % 30) set15(sext16(std::uint32_t(halved(sext16(k[15])))));
    if (sext16(k[15]) > 0) record_ratings(sext16(k[15]));
}

// 0x101303d4..0x10130aac: the injury and advice draws; the day's test follows either way.
void Day::injury_advice() {
    const auto manager = d.owner(0x103d4390, 0x101303ec, {cell(s7_toc::scheduler), person});
    if (club == 0 || manager == 0 || sext8(c.u8(manager + 0x15)) == 0 || c.u32(person + person_at::record) != 0) return;
    if (answer(0x10187680, 0x10130424, {cell(s7_toc::injuries), person}) == 2) return;
    // 0x10780fc0 (pow) of the ambition by cn(0x80); the answer plus cn(0x1d0) is r13.
    c.set_f(1, d.from_signed(byte(person + person_at::ambition)));
    c.set_f(2, cn(0x80));
    d.owner(0x10780fc0, 0x1013045c);
    d.reload_toc();
    set13(d.truncated(fp.fadd(cn(0x1d0), c.f(1))));
    if (contract != 0) {
        set15(std::int32_t(c.u8(contract + contract_at::morale)));  // the byte as loaded (lbz): the limit is its signed value
        const auto extra = draw(sext8(k[15]), 16, 0x101304b0, 0x10130598);
        set13(std::int32_t(k[13] + std::uint32_t(extra)));
    }
    set15(std::int32_t(k[13]) < 0x14 ? 0x14 : std::int32_t(k[13]));
    // The original tests r15 against 0 here: never 0 (at least 20).
    if (draw(std::int32_t(k[15]), 13, 0x1013064c, 0x10130724) >= 1) return;
    if (club == 0) return;
    if (c.u32(cell(s7_toc::injuries)) == 0) return;
    if (d.owner(0x1018c340, 0x101307b8, {cell(s7_toc::injuries), person}) != 0) return;
    if (answer(0x10003dc0, 0x101307d4, {cell(s7_toc::advisers), person, 0}) != 0) return;
    set15(byte(player + player_at::count));
    const auto count = sext8(std::uint32_t(draw(std::int32_t(k[15]), 13, 0x10130810, 0x101308e8)));
    set13(count >= 1 ? count : 1);
    const auto s = sample(0x10130980);
    c.set(7, std::uint32_t(s));
    set13(sext16(std::uint32_t((s % 40 * 100) / std::int32_t(k[13]))));
    const auto base = std::int32_t(d.owner(0x101877e0, 0x101309d8, {cell(s7_toc::injuries), person, 0}));
    set15(sext16(std::uint32_t(base - std::int32_t(k[13]))));
    d.owner(0x10186a20, 0x101309fc, {cell(s7_toc::injuries), person, k[15], 0});
    if (sext16(k[13]) < sample(0x10130a1c) % 750 + 1000) return;
    if (sext16(k[15]) > 0x1f40) return;
    if (d.owner(0x102b7c70, 0x10130a90, {cell(s7_toc::transfers), person, date, club, 0, 0}) != 0) return;
    d.owner(0x100090a0, 0x10130aac, {cell(s7_toc::advisers), person, c.u32(person + person_at::club)});
}

// 0x10130aac..0x10130f5c: the day's test and develop (typed), the sort flag, then the closing draws.
void Day::develop_and_closing() {
    k.sync();
    const auto day = std::int16_t(c.u16(date + date_layout::day));
    enter(c, 0x10130ab8, {std::uint32_t(std::int32_t(day)), person});
    const bool in_cycle = day_in_three_part_cycle(c, day, person);
    c.set(3, in_cycle);
    if (in_cycle) {
        enter(c, 0x10130ac8, {person});
        const auto result = develop_person(c, person);
        c.set(3, result);
        if (sext8(result) != 0) c.put8(d.local(local::sort_needed), 1);
    }
    bool second = false;
    if (sext16(c.u16(player + player_at::rating_a)) > sample(0x10130af8) % 3000 + 5000) {
        second = true;
    } else {
        const auto value = sample(0x10130b60) % 10;
        if (std::int32_t(c.u8(person + person_at::years_here)) > value && half(player + player_at::rating_c) > 0xbb8) second = true;
    }
    if (second) {
        const auto id = c.u32(person + person_at::id);
        const auto kind = (c.u8(c.u32(k[reg::contracts]) + id * 0x64 + 0xc) >> 4) & 0xf;
        if (kind == 0) {
            bool ask = contract != 0 && std::int32_t(c.u32(contract + contract_at::flags)) != 0;
            if (!ask) ask = answer(0x100d3150, 0x10130bec, {person, 0}) != 0;
            if (ask) {
                if (sample(0x10130c14) % 17 == 0) {
                    ask_morale(0x10130c68);
                    return;
                }
            }
        }
    }
    const auto limit = half(player + player_at::rating_a);
    set15(limit);
    set13(draw(limit, 13, 0x10130ca0, 0x10130d78));
    // A wide draw of its own: the sample's remainder of 0xffff scaled by cn(0x1d8), plus a second level below 305.
    const auto s = sample(0x10130dfc);
    c.set(7, c.u16(c.u32(d.pool.cursor)));
    set15(s % 0xffff);
    set15(d.truncated(fp.fmul(cn(0x1d8), d.from_signed(std::int32_t(k[15])))));
    k.sync();
    enter(c, 0x10130e78, {0x131});
    const auto second_level = pooled_draw(c, 0x131);
    auto wide = std::int32_t(k[15]) + divide(second_level + 5, 10);
    if (wide > 1999999) wide = 1999999;
    set15(wide);
    if (std::int32_t(k[13]) > wide) {
        ask_morale(0x10130ed0);
        return;
    }
    if (club == 0 || c.u32(club + club_at::competition) != 0) return;
    if (sample(0x10130f08) % 20 != 0) return;
    ask_morale(0x10130f5c);
}
}

std::uint32_t run_s7(Daily& d, std::uint32_t entry) {
    Day day(d);
    switch (entry) {
    case 0x1012d948:
        day.arrival();
        day.flags();
        if (day.review()) break;
        day.contract_age();
        break;
    case 0x1012f430:
        day.staff_arm();
        break;
    case 0x1012faa4:
        break;
    default:
        throw std::logic_error("0x1011c330 section s7 has no entry " + hex_address(entry));
    }
    day.tail();
    if (day.player == 0) return next_person;
    day.injury_advice();
    day.develop_and_closing();
    return next_person;
}
}
