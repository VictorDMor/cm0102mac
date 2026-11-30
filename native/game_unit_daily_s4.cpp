// GAME.CPP block `daily`, section `s4` (0x10124eac..0x10127a1c, 2,780 instructions) of 0x1011c330, the daily pass over the people: the review of
// a person's contract with a club. For a person with a club and a contract (and without a long injury), one block per bit of the contract's
// review conditions (+0x50) and per status bit (+0x48) draws against the person's character bytes and clears the condition or the status bit
// (0x1037f7d0, 0x1037fa50) or lets the review counter (+0x4c) drift down by 5; then, for a person without condition 0x40000, the arms that end
// in the statistics queries (0x10305700, 0x10303560 and the report call 0x1067e210).
//
// Entry 0x10124eac; exits 0x1012cb38 (s6: no club, an injured person, no contract), 0x10127a1c and 0x10128fbc (s5; the first when the
// person's last arm finishes without the statistics block, the second after the bits' blocks and the statistics comparisons).
//
// Registers (game_unit_daily.hpp's reg::): r27 the club, r28 the contract, r29 the player record, r30 the person; r25 the game date.
// Beyond them the original keeps in r13 the bounded draw's result (and, at three sites, a byte of the contract it reads before a draw), in r15
// the draw's limit, in r16 the answer of 0x10103510; in f24-f26, f29-f31 the statistics numbers; f1 and f2 are live into section s5.
// Every callee goes through the dispatcher at the original's return address (none of them is this unit's own).
#include "game_unit_daily.hpp"
#include "game_unit.hpp"
#include <stdexcept>

namespace cm::aot::game_unit::daily {

namespace {
constexpr std::uint32_t exit_s6 = 0x1012cb38, exit_s5_a = 0x10127a1c, exit_s5_b = 0x10128fbc;

// TOC slots read by this section (cells holding an object's address unless noted).
namespace s4_toc {
inline constexpr std::int32_t
    injuries = -0x7ba0,        // cell: the injury manager (0x1018c340, 0x10187680)
    squad_screen = -0x7b40,    // cell: an object whose +0x988 is the argument of 0x10363ca0
    assistants = -0x7ab8,      // cell: the manager 0x10103510 answers from
    reports = -0x7b94,         // cell: the object 0x10649fb0 and 0x1067e210 report to
    statistics = -0x7b3c,      // cell: the statistics object (+0x10 and +0x18 two doubles)
    singles = -0x54f8,         // the table of singles (the slot holds its address)
    clubs_by_id = -0x7984,     // cell: eight-byte rows by club id (+4 a signed byte)
    competition_manager = -0x7a64;  // cell: the manager 0x102b7450 and 0x102aed80 answer from
}
// The person (0x70-byte record).
namespace person_at {
inline constexpr std::uint32_t id = 0x00, player = 0x14, owner = 0x20 /* pointer; its +0x2c is what 0x102b7450 looks up */,
                               age = 0x5c /* halfword; the low byte is the signed age */, state = 0x5e /* byte */, job = 0x62,
                               temperament = 0x63, drive = 0x65, bearing = 0x66, ambition = 0x67, loyalty = 0x68, professionalism = 0x69;
}
// The person's contract with the club (r28).
namespace contract_at {
inline constexpr std::uint32_t pay = 0x0c, begins = 0x28, ends = 0x2c, mood_a = 0x44 /* byte */, mood_b = 0x45 /* signed byte */,
                               mood_c = 0x46 /* byte */, counter = 0x4c /* signed byte: the review counter, held to -100..100 */, conditions = 0x50 /* word: the review conditions */,
                               key = 0x5c /* byte, bit 0 */;
}
namespace record_at {  // the player record (r29)
inline constexpr std::uint32_t current = 0x04, rating_b = 0x0a, rating_c = 0x0c, kind_a = 0x14, kind_b = 0x15;
}
namespace club_at { inline constexpr std::uint32_t id = 0x00, link = 0x90, standing = 0x1ec; }
constexpr std::uint32_t contract_row_size = 0x64, contract_row_kind = 0xc;

// The bits of the contract's word the blocks test.
namespace bit {
inline constexpr std::uint32_t
    one = 0x1, key_job = 0x10, restless = 0x40000, rebel = 0x80000, hungry = 0x100000, proud = 0x200000, settled = 0x1000000,
    unrest = 0x2000000, moody = 0x4000000, quiet = 0x8000000;
}

class Section4 {
public:
    explicit Section4(Daily& daily)
        : d(daily), c(daily.c), k(daily.k), fp(daily.fp), person(k[reg::person]), contract(k[reg::contract]), player(k[reg::player]),
          club(k[reg::club]) {}
    std::uint32_t run();

private:
    Daily& d;
    Cpu& c;
    Kept& k;
    Fpu& fp;
    const std::uint32_t person, contract, player, club;

    std::int32_t pbyte(std::uint32_t offset) { return sext8(c.u8(person + offset)); }
    std::int32_t cbyte(std::uint32_t offset) { return sext8(c.u8(contract + offset)); }
    std::int32_t age() { return sext8(c.u16(person + person_at::age)); }
    std::int32_t day() { return sext16(c.u16(k[reg::game_date] + date_layout::day)); }
    std::uint32_t conditions() { return c.u32(contract + contract_at::conditions); }
    bool club_moved() { return sext8(c.u8(d.local(local::club_moved))) != 0; }
    std::uint32_t injuries() { return c.u32(c.toc(s4_toc::injuries)); }
    std::uint32_t statistics() { return c.u32(c.toc(s4_toc::statistics)); }
    // The person's player record as the original re-reads it (person +0x14, the same value as r29).
    std::uint32_t record() { return c.u32(person + person_at::player); }

    // 0x1037f7d0(contract, bit) clears a review condition (+0x50); 0x1037fa50(contract, bit) clears a status bit and 0x1037fa70(contract) reads the
    // status word (+0x48) (staff_contracts_terms.cpp, staff_contracts_review_state.cpp).
    void clear_condition(std::uint32_t mask, std::uint32_t back) { d.owner(0x1037f7d0, back, {contract, mask}); }
    void clear_status(std::uint32_t mask, std::uint32_t back) { d.owner(0x1037fa50, back, {contract, mask}); }
    std::uint32_t status(std::uint32_t back) { return d.owner(0x1037fa70, back, {contract}); }

    // The bounded draw the compiler inlines (a signed byte's limit, so the large arm never runs): the limit in r15, the result in r13;
    // a limit of 0 draws nothing and gives 0.
    std::int32_t bounded(std::int32_t limit, std::uint32_t back) {
        k[15] = std::uint32_t(limit);
        k[13] = std::uint32_t(d.below(limit, back));
        return std::int32_t(k[13]);
    }
    // The next sample plus the salt, modulo a constant (the sum is never negative).
    std::int32_t remainder(std::int32_t modulus, std::uint32_t back) { return d.sample(back) % modulus; }
    // The contract's review counter moves down by 5, held to -100..100.
    void counter_drift() {
        const auto next = cbyte(contract_at::counter) - 5;
        c.put8(contract + contract_at::counter, next > 100 ? 100 : next < -100 ? 0x9c : std::uint32_t(next));
    }
    // The statistics numbers (f24..f31 of the original) share their first step: the ratio of the object's two doubles, in single precision.
    void statistics_ratio();
    // A single-precision conversion of an integer (`xoris`, the 0x43300000 word, `fsubs` of the constant 2^52 bias).
    double from_signed_single(std::int32_t value) { return fp.fsubs(Daily::bits(std::uint32_t(value) ^ 0x80000000u), d.cn(1)); }
    double single_at(std::uint32_t offset) { return double(c.f32(c.toc(s4_toc::singles) + offset)); }

    void opening_draws();       // 0x10124f18..0x10124fd8
    void rebel_block();         // 0x10124fd8..0x101251c4
    void settled_block();       // 0x101251c4..0x101254d8
    void hungry_block();        // 0x101254d8..0x1012592c
    void proud_block();         // 0x1012592c..0x10125b18
    void unrest_block();        // 0x10125b18..0x10126260
    void moody_block();         // 0x10126260..0x10126424
    void key_job_block();       // 0x10126424..0x10126880
    void scouted_block();       // 0x10126880..0x10126a6c
    void quiet_block();         // 0x10126a6c..0x10126ca4
    std::uint32_t restless_block();   // 0x10126ca4..0x10126ef0 (ends in 0x10128fbc) or the arm below
    std::uint32_t young_arm();        // 0x10126ef0..0x1012738c
    std::uint32_t statistics_block(); // 0x10127118..0x1012738c
    std::uint32_t late_arm();         // 0x1012738c..0x10127a1c, then the second statistics block
    bool date_before(std::uint32_t copy, std::uint32_t answer);
    bool date_after(std::uint32_t copy, std::uint32_t answer);
    void competition_date(std::uint32_t at, std::uint32_t answer, std::uint32_t copy, std::uint32_t days, std::uint32_t back_a, std::uint32_t back_b);
};

void Section4::statistics_ratio() {
    const auto stat = statistics();
    double f0 = d.cn(24), f1 = c.f64(stat + 0x18);
    fp.fcmp(0, f1, f0);
    double f30;
    if (f1 == f0) {
        f30 = d.cn(23);
    } else {
        f1 = c.f64(stat + 0x10);
        f0 = c.f64(stat + 0x18);
        f30 = fp.fdiv(f1, f0);
    }
    c.set_f(1, f1);
    c.set_f(30, fp.frsp(f30));
}

void Section4::opening_draws() {
    // A level 0 contract of a good player (or one with the key byte's bit 0) draws one in twenty for a report to the squad screen.
    const auto kind = c.u8(c.u32(k[reg::contracts]) + c.u32(person + person_at::id) * contract_row_size + contract_row_kind) >> 4;
    if (kind != 0) return;
    if (!((c.i16(player + record_at::rating_b) > 0x1676 && conditions() != 0) || (c.u8(contract + contract_at::key) & 1) != 0)) return;
    if (remainder(20, 0x10124f5c) != 0) return;
    const bool key = (c.u8(contract + contract_at::key) & 1) != 0;
    d.owner(0x10363ca0, key ? 0x10124fbc : 0x10124fd8, {c.u32(c.u32(c.toc(s4_toc::squad_screen)) + 0x988), person, key ? 1u : 0u});
}

void Section4::rebel_block() {
    if ((conditions() & bit::rebel) == 0) return;
    bounded(pbyte(person_at::bearing), 0x10125018);
    if (std::int32_t(k[13]) > remainder(100, 0x10125174)) clear_condition(bit::rebel, 0x101251c4);
}

void Section4::settled_block() {
    k[16] = d.owner(0x10103510, 0x101251d4, {c.u32(c.toc(s4_toc::assistants)), club});
    if ((conditions() & bit::settled) != 0) {
        bool lapse = k[16] == 0;
        if (!lapse) {
            const auto days = std::int32_t(d.owner(0x10718130, 0x101251fc, {k[reg::game_date], c.u32(contract + contract_at::begins), c.u32(contract + contract_at::ends)}));
            lapse = days < 0x1e || c.i16(player + record_at::rating_c) < 5000 || c.i16(player + record_at::current) < pbyte(person_at::temperament) + 0x64 ||
                    age() > 0x20;
        }
        if (lapse) clear_condition(bit::settled, 0x10125248);
        return;
    }
    if (!(pbyte(person_at::drive) < 0xf && pbyte(person_at::temperament) > 0xf &&
          (c.u8(player + record_at::kind_b) == 0x14 || c.u8(player + record_at::kind_a) == 0x14) && (conditions() & bit::one) == 0))
        return;
    if (sext8(d.owner(0x100d3150, 0x1012529c, {person, club})) != 0) return;
    if (!(c.i16(player + record_at::current) > pbyte(person_at::temperament) + 0x69 && c.i16(player + record_at::rating_c) > 0x1482)) return;
    if (std::int32_t(c.u32(person + person_at::id)) % 7 + day() != 0) return;
    bounded(pbyte(person_at::drive) + (pbyte(person_at::ambition) + 10), 0x10125340);
    if (k[13] != 0) return;
    // The review value of the club's table entry scaled by a double, against the contract's pay: above it 0x1037fa80 is asked for the condition.
    c.set_f(1, d.cn(1));
    c.set_f(2, d.cn(25));
    const auto limit = d.truncated(fp.fmul(d.cn(25), d.from_signed(c.i32(k[16] + 0x10))));
    if (limit > c.i32(contract + contract_at::pay)) d.owner(0x1037fa80, 0x101254d8, {contract, bit::settled, 0});
}

void Section4::hungry_block() {
    if ((conditions() & bit::hungry) == 0) return;
    if (age() < 0x18) {
        if (!(cbyte(contract_at::mood_b) > 0x15 - pbyte(person_at::bearing))) return;
        bounded(pbyte(person_at::temperament), 0x10125544);
        if (std::int32_t(k[13]) > remainder(20, 0x101256a0)) clear_condition(bit::hungry, 0x101256f0);
    } else {
        if (c.u8(contract + contract_at::mood_c) < remainder(4, 0x10125714)) return;
        bounded(pbyte(person_at::temperament), 0x10125780);
        if (std::int32_t(k[13]) > remainder(100, 0x101258dc)) clear_condition(bit::hungry, 0x1012592c);
    }
}

void Section4::proud_block() {
    if ((conditions() & bit::proud) == 0) return;
    bounded(pbyte(person_at::temperament), 0x1012596c);
    if (std::int32_t(k[13]) > remainder(50, 0x10125ac8)) clear_condition(bit::proud, 0x10125b18);
}

void Section4::unrest_block() {
    if ((conditions() & bit::unrest) != 0) {
        bounded(pbyte(person_at::temperament) + 0xf, 0x10125b5c);
        if (k[13] == 0 || cbyte(contract_at::mood_b) > 1) {
            clear_condition(bit::unrest, 0x10125cc0);
            if ((status(0x10125cc8) & 0x40) != 0) clear_status(0x40, 0x10125cdc);
        } else {
            counter_drift();
        }
    }
    if ((status(0x10125d34) & 0x40) != 0) {
        bounded(pbyte(person_at::temperament) + 5, 0x10125d74);
        if (k[13] == 0 || cbyte(contract_at::mood_b) > 0) clear_status(0x40, 0x10125ed0);
    }
    if ((status(0x10125ed8) & 0x100) != 0) {
        bounded(pbyte(person_at::temperament) + 5, 0x10125f18);
        if (k[13] == 0) clear_status(0x100, 0x10126068);
    }
    if ((status(0x10126070) & 0x80) != 0) {
        bounded(pbyte(person_at::temperament) + 5, 0x101260b0);
        if (k[13] == 0) clear_status(0x80, 0x10126200);
        else if (pbyte(person_at::professionalism) < 6) counter_drift();
    }
}

void Section4::moody_block() {
    if ((conditions() & bit::moody) == 0) return;
    bool lapse = (std::int32_t(c.u32(person + person_at::id)) + day()) % 10 == 0;
    if (!lapse) {
        bounded(pbyte(person_at::temperament), 0x101262d0);
        lapse = k[13] == 0;
    }
    if (lapse) clear_condition(bit::moody, 0x10126424);
}

void Section4::key_job_block() {
    if (c.u8(person + person_at::job) != 0xb || (conditions() & bit::key_job) == 0) return;
    if (sext8(d.owner(0x100d3150, 0x10126448, {person, club})) != 0 || club_moved() || cbyte(contract_at::mood_c) != 0 ||
        cbyte(contract_at::mood_b) <= 1)
        return;
    k[13] = c.u8(contract + contract_at::mood_a);  // read before the first draw's refill
    if (!(sext8(k[13]) < 0x14 - 2 * pbyte(person_at::drive) - remainder(100, 0x1012649c))) return;
    if (!(pbyte(person_at::temperament) > remainder(10, 0x10126514))) return;
    if (!(pbyte(person_at::ambition) < remainder(5, 0x1012657c) + 5)) return;
    if (!(pbyte(person_at::professionalism) < remainder(5, 0x101265e8) + 5)) return;
    if (!(c.i16(record() + record_at::rating_b) > remainder(3000, 0x10126654) + 0x5dc)) return;
    if (!(age() > 0x13)) return;
    if ((std::int32_t(c.u32(person + person_at::id)) + 8 + day()) % 14 != 0) return;
    bounded(pbyte(person_at::ambition), 0x1012671c);
    if (k[13] != 0) return;
    d.owner(0x10649fb0, 0x10126880, {c.u32(c.toc(s4_toc::reports)), person, club, 0x23, 0, 0});
}

void Section4::scouted_block() {
    if ((status(0x10126888) & 0x20) == 0) return;
    bounded(pbyte(person_at::loyalty), 0x101268c4);
    if (std::int32_t(k[13]) >= remainder(50, 0x10126a20)) clear_status(0x20, 0x10126a6c);
}

void Section4::quiet_block() {
    if ((conditions() & bit::quiet) == 0) return;
    counter_drift();
    bounded(pbyte(person_at::drive), 0x10126af8);
    if (std::int32_t(k[13]) >= remainder(75, 0x10126c54)) clear_condition(bit::quiet, 0x10126ca4);
}

std::uint32_t Section4::restless_block() {
    if ((conditions() & bit::restless) == 0) return young_arm();
    if (pbyte(person_at::bearing) < 6) counter_drift();
    bounded(pbyte(person_at::bearing), 0x10126d40);
    if (std::int32_t(k[13]) >= remainder(50, 0x10126e9c)) clear_condition(bit::restless, 0x10126eec);
    return exit_s5_b;
}

std::uint32_t Section4::young_arm() {
    if (c.u32(person + person_at::player) == 0 || club == 0 || c.u32(club + club_at::link) == 0 || club_moved() || c.u8(person + person_at::state) != 0 ||
        age() >= 0x16)
        return late_arm();
    if (sext8(d.owner(0x100d9440, 0x10126f44, {club, k[reg::game_date]})) == 0) return late_arm();
    if (sext8(d.owner(0x10187680, 0x10126f5c, {injuries(), person})) != 0) return late_arm();
    k[13] = c.u8(contract + contract_at::mood_a);  // read before the first draw's refill
    if (!(sext8(k[13]) > remainder(40, 0x10126f88) - 0x14)) return late_arm();
    const auto sum = remainder(2000, 0x10126ff0) + 0x1770;
    bool go = c.i16(club + club_at::standing) > sum;
    if (!go) {
        const auto total = d.sample(0x10127058);
        const auto rating = c.i16(record() + record_at::rating_b);
        // Leftover volatile registers of the original's inlined remainder, which later callees may read (0x10453190 reads r8-r10).
        const auto high = std::int32_t((std::int64_t(0x66666667) * total) >> 32) >> 3;
        const auto sign = high < 0 ? 1 : 0;
        const auto quotient_times = std::uint32_t(high + sign) * 20;
        c.set({{8, std::uint32_t((rating + (rating < 0 ? 1 : 0)) >> 1)}, {9, quotient_times}, {10, std::uint32_t(sign)}});
        k[13] = std::uint32_t(total) - quotient_times;
        const auto strength = sext16(std::uint32_t((rating + (rating < 0 ? 1 : 0)) >> 1) + std::uint32_t(c.i16(record() + 0x6)) * 25);
        const auto answer = d.owner(0x10219e40, 0x101270cc, {c.u32(club + club_at::link), person, club, 1, std::uint32_t(strength)});
        go = sext16(answer) > std::int32_t(k[13]) + 0x82;
    }
    if (go && (std::int32_t(c.u32(person + person_at::id)) + 5 + day()) % 14 == 9) return statistics_block();
    return late_arm();
}

std::uint32_t Section4::statistics_block() {
    statistics_ratio();
    const auto stat = statistics();
    const auto answer = d.owner(0x10305700, 0x1012715c, {stat, person, club});
    const double f24 = from_signed_single(sext16(answer));
    c.set_f(24, f24);
    c.set_f(1, single_at(0x10));
    // r7 holds the singles table (lwz r7,-0x54f8(r2) at 0x10127184) from here on: 0x100d5de0 in section 5 reads it as a leftover.
    c.set(7, c.toc(s4_toc::singles));
    d.owner(0x10303560, 0x1012719c, {statistics(), record(), 6, 1});
    const double f25 = c.f(1);
    c.set_f(25, f25);
    c.set_f(1, single_at(0x10));
    d.owner(0x10303560, 0x101271c4, {statistics(), record(), 6, 0x11});
    const double f31 = c.f(1);
    c.set_f(31, f31);
    const auto standing = sext8(d.owner(0x10303090, 0x101271d8, {statistics(), record()}));
    c.set_f(2, d.cn(1));
    c.set_f(1, fp.fsub(Daily::bits(std::uint32_t(standing) ^ 0x80000000u), d.cn(1)));
    const double f26 = fp.frsp(fp.fdiv(c.f(1), d.cn(19)));
    c.set_f(26, f26);
    d.owner(0x103031f0, 0x10127214, {statistics(), record()});
    const double f1 = c.f(1);
    const double f0 = single_at(0x1c);
    fp.fcmp(0, f24, f0);
    if (!(f24 < f0)) return exit_s5_b;
    fp.fcmp(0, f1, d.cn(26));
    if (!(f1 > d.cn(26) || f1 == d.cn(26))) return exit_s5_b;
    const double f30 = c.f(30);
    {
        const auto rem = remainder(5, 0x10127254) + 3;
        c.set_f(1, d.cn(1));
        const double bound = from_signed_single(rem);
        fp.fcmp(0, f25, bound);
        if (!(f25 > bound)) return exit_s5_b;
    }
    {
        const double bound = fp.fadd(d.cn(27), f30);
        fp.fcmp(0, f26, bound);
        if (!(f26 > bound)) return exit_s5_b;
    }
    {
        const auto rem = remainder(6, 0x101272e4);
        c.set_f(2, d.cn(1));
        const double top = from_signed_single(rem);
        c.set_f(1, top);
        const double bound = fp.fadd(f30, fp.fdiv(top, d.cn(28)));
        fp.fcmp(0, f31, bound);
        if (!(f31 > bound)) return exit_s5_b;
    }
    // A club row (eight bytes by id) whose signed byte +4 is -2 or lower ends the person's day here.
    if (sext8(c.u8(c.u32(c.toc(s4_toc::clubs_by_id)) + c.u32(club + club_at::id) * 8 + 4)) <= -2) return exit_s5_b;
    d.owner(0x1067e210, 0x10127388, {c.u32(c.toc(s4_toc::reports)), person, club, 0x2b, 0});
    return exit_s5_b;
}

// A date the way 0x10717890 leaves it (halfword day, halfword year): the stack copy compared with the answer of 0x10453190, as the compiler
// inlined the date comparison (the day's sign trick is kept as the instructions compute it).
bool Section4::date_before(std::uint32_t copy, std::uint32_t answer) {
    const auto year_copy = c.u16(copy + 2), year_answer = c.u16(answer + 2);
    if (year_copy < year_answer) return true;
    if (year_copy > year_answer) return false;
    const auto left = sext16(c.u16(copy)), right = sext16(c.u16(answer));
    const auto x = left ^ right;
    return ((x >> 1) - (x & right)) < 0;
}
bool Section4::date_after(std::uint32_t copy, std::uint32_t answer) {
    const auto year_copy = c.u16(copy + 2), year_answer = c.u16(answer + 2);
    if (year_copy > year_answer) return true;
    if (year_copy < year_answer) return false;
    const auto left = sext16(c.u16(copy)), right = sext16(c.u16(answer));
    const auto x = left ^ right;
    return ((x >> 1) - (x & left)) < 0;
}
// 0x10717890(sp + at, game date, days) and then 0x10453190(sp + answer, the competition of r13, the date by value, which the original also
// copies to the stack at sp + copy).
void Section4::competition_date(std::uint32_t at, std::uint32_t answer, std::uint32_t copy, std::uint32_t days, std::uint32_t back_a, std::uint32_t back_b) {
    const auto sp = c.sp();
    d.owner(0x10717890, back_a, {sp + at, k[reg::game_date], days});
    const auto array = c.u32(c.toc(toc::competitions));
    const auto competition = c.u32(array + c.u32(k[13]) * 4);
    const auto first = c.u32(sp + at), second = c.u32(sp + at + 4);
    c.put32(sp + copy, first);
    c.put32(sp + copy + 4, second);
    d.owner(0x10453190, back_b, {sp + answer, competition, second, first});
}

std::uint32_t Section4::late_arm() {
    if (c.u32(person + person_at::player) == 0 || club_moved()) return exit_s5_a;
    if ((std::int32_t(c.u32(person + person_at::id)) + 5 + day()) % 30 != 0xd) return exit_s5_a;
    k[13] = c.u8(contract + contract_at::mood_a);  // read before the first draw's refill
    if (!(sext8(k[13]) > remainder(40, 0x10127404))) return exit_s5_a;
    if (c.u32(person + person_at::owner) == 0) return exit_s5_a;
    if (sext8(d.owner(0x10187680, 0x10127464, {injuries(), person})) == 2) return exit_s5_a;
    const bool skip_second = std::int32_t(c.u8(person + person_at::state)) < remainder(10, 0x10127490) + 10;
    if (!skip_second && !(c.i16(record() + record_at::rating_c) < remainder(2000, 0x101274f8) + 0x1388)) return exit_s5_a;
    const auto manager = c.u32(c.toc(s4_toc::competition_manager));
    k[13] = d.owner(0x102b7450, 0x10127558, {manager, c.u32(c.u32(person + person_at::owner) + 0x2c)});
    if (sext8(d.owner(0x102aed80, 0x10127570, {c.u32(c.toc(s4_toc::competition_manager)), k[13]})) == 0) return exit_s5_a;
    if (!(c.i16(record() + record_at::rating_b) > sext16(std::uint32_t(remainder(3500, 0x10127598) + 0x1388)))) return exit_s5_a;
    // The competition's date window: its date against the game date 10 days ahead, and again 100 days ahead.
    const auto sp = c.sp();
    competition_date(0x8c, 0x94, 0x5c, 10, 0x101275fc, 0x10127628);
    if (!date_before(sp + 0x5c, sp + 0x94)) return exit_s5_a;
    competition_date(0x7c, 0x84, 0x54, 100, 0x10127698, 0x101276c4);
    if (!date_after(sp + 0x54, sp + 0x84)) return exit_s5_a;
    // The statistics numbers again: four queries (two kinds, for two sets), then draws against them.
    statistics_ratio();
    const double f30 = c.f(30);
    const std::uint32_t asks[4][3] = {{6, 1, 0x10127774}, {5, 1, 0x1012779c}, {6, 0x11, 0x101277c4}, {5, 0x11, 0x101277ec}};
    double result[4];
    for (unsigned n = 0; n < 4; ++n) {
        c.set_f(1, single_at(0x10));
        d.owner(0x10303560, asks[n][2], {statistics(), record(), asks[n][0], asks[n][1]});
        result[n] = c.f(1);
        if (n == 0) c.set_f(24, result[0]);
        if (n == 1) c.set_f(25, result[1]);
        if (n == 2) c.set_f(31, result[2]);
    }
    c.set_f(29, result[3]);  // before the next sample's refill
    {
        const auto rem = remainder(4, 0x10127810) + 2;
        c.set_f(1, d.cn(1));
        const double bound = from_signed_single(rem);
        fp.fcmp(0, result[1], bound);
        if (!(result[1] > bound)) return exit_s5_b;
    }
    {
        const auto rem = remainder(10, 0x10127884) + 5;
        c.set_f(1, d.cn(1));
        const double bound = from_signed_single(rem);
        fp.fcmp(0, result[0], bound);
        if (!(result[0] > bound)) return exit_s5_b;
    }
    for (unsigned n = 0; n < 2; ++n) {
        const auto rem = remainder(6, n == 0 ? 0x10127904 : 0x10127990);
        const double lead = fp.fadd(d.cn(29), f30);
        c.set_f(2, d.cn(1));
        const double top = from_signed_single(rem);
        c.set_f(1, top);
        const double bound = fp.fadd(lead, fp.fdiv(top, d.cn(28)));
        const double mine = n == 0 ? result[2] : result[3];
        fp.fcmp(0, mine, bound);
        if (!(mine > bound)) return exit_s5_b;
    }
    d.owner(0x1067e210, 0x10127a18, {c.u32(c.toc(s4_toc::reports)), person, c.u32(person + person_at::owner), 0x33, 0});
    return exit_s5_b;
}

std::uint32_t Section4::run() {
    if (club == 0) return exit_s6;
    auto injury = d.owner(0x1018c340, 0x10124ec8, {injuries(), person});
    if (injury != 0) {
        injury = d.owner(0x1018c340, 0x10124ee0, {injuries(), person});
        if (sext16(c.u16(injury + 0x34)) > 0x1e) return exit_s6;
    }
    if (contract == 0) return exit_s6;
    opening_draws();
    rebel_block();
    settled_block();
    hungry_block();
    proud_block();
    unrest_block();
    moody_block();
    key_job_block();
    scouted_block();
    quiet_block();
    return restless_block();
}
}

std::uint32_t run_s4(Daily& d, std::uint32_t entry) {
    if (entry != 0x10124eac) throw std::logic_error("0x1011c330 section s4 has one entry (0x10124eac), reached at " + hex_address(entry));
    return Section4(d).run();
}
}
