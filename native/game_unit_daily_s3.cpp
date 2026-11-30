// GAME.CPP block `daily`, section `s3` (0x10121b50..0x10124eac, 3,287 instructions) of 0x1011c330, the daily pass over the people: what
// one person's day does to the contract and the club's standing, from the second half of the level branch (entries 0x10121b50 for a
// person whose contract level is below 0x32, 0x10122498 for the rest) to the section's exit 0x10124eac.
//   0x10121b50  a job-11 person (staff): on a draw that comes out zero, the contract row's byte +0xa grows by a draw's low three bits,
//               two statistics of the person's record are fetched (f31, f30), and a club whose object at +0x80 has a record may lose
//               a person (0x100d9b80); then, for a club with a contract in range, a scouting-like chain ending in 0x100eba60
//   0x10122498  the watched list's moves (0x1070c3f0 ... 0x1070d650), the contract row's byte +0xa lowered by a draw, the contract's
//               flag byte +0x5c cleared, one draw in ten for the club's statistics row, the person's mood moved halfway (0x100d3570)
//   0x10122d7c  (a contract is needed) the contract's flags: +0x48 is queried by 0x1037fa70 (a leaf returning it) and its bits 0x10, 0x1000, 0x200 and
//               0x4 cleared by 0x1037fa50 (or acted on by 0x1037f8a0); the bits 0x40000000, 0x20000000, 0x80000000 and 0x400000 of +0x50 are cleared by
//               0x1037f7d0; each by draws below the person's character bytes (+0x63 .. +0x67) and the club's ratings (the 8-byte rows of TOC -0x7984)
// A contract (r28) is only found for a club (r27): the loop sets r28 = 0 when r27 = 0 and section 2 writes neither, so every branch here that needs a
// contract and no club (the `club == 0` arms below a contract test) is unreachable; they are kept as the original has them.
// Every draw is the pooled generator's inlined step (game_unit_pool.hpp). The byte and halfword limits cannot take the draw's large arm
// (limits beyond +-0xffff), so the sites with those limits are `below`: the original's large arms and their calls of 0x10119e90 (22 of the
// 23 in the section) are unreachable. The one real large arm is the draw below the first statistic truncated (0x10121ddc), written as
// the original: its first level, then the typed second level pooled_draw.
#include "game_unit_daily.hpp"
#include "game_unit.hpp"
#include <algorithm>

namespace cm::aot::game_unit::daily {

namespace {
namespace s3_toc {
inline constexpr std::int32_t
    singles = -0x54f8,       // the table of singles (the slot holds the table's address)
    statistics = -0x7b3c,    // cell: the statistics object (0x10303560's first argument)
    injuries = -0x7ba0,      // cell: the injury manager (0x10187680's first argument)
    watched = -0x7484,       // cell: the watched list object (0x1070c3f0 and its siblings)
    club_ratings = -0x7984,  // cell: 8-byte rows by club id (+4 and +5: signed bytes the contract flags are weighed against)
    checks = -0x7b24,        // cell: the first argument of 0x10003dc0
    lookups = -0x7a7c;       // cell: the first argument of 0x103d4390
}
namespace person_at {
inline constexpr std::uint32_t id = 0x00, player = 0x14, club = 0x24, date_a = 0x4c, date_b = 0x50, job = 0x62, steadiness = 0x63, drive = 0x65,
                               bearing = 0x66, ambition = 0x67;
}
namespace club_at {
inline constexpr std::uint32_t id = 0x00, competition = 0x30, board = 0x80 /* object whose +0x1c holds a record */, scouts = 0x94 /* the same */;
}
namespace contract_at {
inline constexpr std::uint32_t morale = 0x44, wish = 0x46, trend = 0x4c, flags = 0x50, state = 0x5c /* bit 3: a review pending */, kind = 0x60 /* low nibble */;
}
namespace contract_flag {
inline constexpr std::uint32_t renew = 0x10, unhappy = 0x1000, transfer = 0x200, bonus = 0x4;  // queried with 0x1037fa70
inline constexpr std::uint32_t first = 0x40000000, second = 0x20000000, third = 0x80000000, last = 0x400000;  // +0x50's bits 0x1037f7d0 clears
}
namespace player_at { inline constexpr std::uint32_t mood = 0x45 /* signed byte */, reputation = 0x0a /* signed halfword */; }
namespace row_at { inline constexpr std::uint32_t stamina = 0x0a /* byte of the contract index's 100-byte row */; }

constexpr std::uint32_t exit_to_s4 = 0x10124eac;

// The addresses after the original's `bl` of each bit-setting call of one chain (Day::bump).
struct BumpBacks { std::uint32_t alone, one_draw, one_call, two_first, two_second, two_call, three_first, three_second, three_call; };

// The state of one person's day: the registers the original keeps (k) and the helpers every block uses.
struct Day {
    Daily& d;
    Cpu& c;
    Kept& k;
    Fpu& fp;
    std::uint32_t person, club, contract, player;

    explicit Day(Daily& daily)
        : d(daily), c(daily.c), k(daily.k), fp(daily.fp), person(daily.k[reg::person]), club(daily.k[reg::club]),
          contract(daily.k[reg::contract]), player(daily.k[reg::player]) {}

    std::int32_t byte_at(std::uint32_t address) const { return sext8(c.u8(address)); }
    std::uint32_t row() const { return c.u32(k[reg::contracts]) + k[reg::id] * 0x64; }
    double single(std::uint32_t offset) const { return double(c.f32(c.toc(s3_toc::singles) + offset)); }
    std::uint32_t objects(std::uint32_t at) const { return c.u32(at); }
    // The club's ratings row (the 8-byte rows of TOC -0x7984 by the club's id).
    std::int32_t rating(std::uint32_t offset) const { return byte_at(c.u32(c.toc(s3_toc::club_ratings)) + c.u32(club + club_at::id) * 8 + offset); }
    std::int32_t day() const { return sext16(c.u16(k[reg::game_date] + date_layout::day)); }
    std::uint32_t flags() const { return c.u32(contract + contract_at::flags); }
    // `bl` to another unit's routine or a generated one: the dispatcher at the original's return address.
    std::uint32_t call(std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> arguments) { return d.owner(entry, back, arguments); }

    void job_eleven();
    void staff_statistics();
    void watched_list();
    void level_fatigue();
    void review_flag();
    void club_row_draw();
    void contract_flags();
    void flag_renew();
    void flag_unhappy_and_transfer();
    void bump(std::uint32_t bit, std::int32_t extra, const BumpBacks& backs);
    void trend_and_bonus();
    void third_and_last();
    std::int32_t wide_draw(std::int32_t limit);
};

// The draw below a statistic truncated (0x10121ddc): a word limit, so both arms. The first level is the inlined one (r13 holds its quotient at
// the second level's call; r7 holds the magic number of the division by 0xffff and r8 the sample, as this site's registers are), the second
// the typed 0x10119e90. The original's fctiwz of f31 repeats around it (the limit tests, the clamp), so its status bits are rewritten
// before and after.
std::int32_t Day::wide_draw(std::int32_t limit) {
    const auto first = d.sample(0x10121dfc);
    if (limit >= -0xffff && limit <= 0xffff) {
        // The divisor 0 reaches the small arm's divw (a quotient-free division at 0x10121f74): the remainder is the sum, negated for a limit that is not above 0.
        return limit == 0 ? std::int32_t(0u - std::uint32_t(first)) : oriented_remainder(first, limit);
    }
    const auto taken = std::int32_t(std::uint32_t(first) - std::uint32_t(divide(first, 0xffff)) * 0xffffu);
    const auto scale = fp.fdiv(d.from_signed(limit), d.cn(0));
    const auto scaled = std::uint32_t(fp.fctiwz(0, fp.fmul(scale, d.from_signed(taken))));
    const auto second_limit = divide(std::int32_t(std::uint32_t(limit) * 10), 0xffff);
    k[13] = scaled;
    k.sync();
    c.set({{7, 0x80008001u}, {8, c.u16(c.u32(d.pool.cursor))}});
    enter(c, 0x10121f04, {std::uint32_t(second_limit)});
    const auto second = pooled_draw(c, second_limit);
    auto value = std::int32_t(scaled + std::uint32_t(divide(second + 5, 10)));
    d.truncated(c.f(31));
    if (value > std::int32_t(std::uint32_t(limit) - 1)) {
        d.truncated(c.f(31));
        value = std::int32_t(std::uint32_t(limit) - 1);
    }
    return value;
}

// 0x10121b50: the job-11 person.
void Day::job_eleven() {
    if (c.u8(person + person_at::job) != 0xb) return;
    // One draw below r26 (a halfword: its large arm is the unreachable one at 0x10121c70); a zero limit draws nothing.
    const auto limit = sext16(k[26]);
    k[13] = limit == 0 ? 0 : std::uint32_t(d.below(limit, 0x10121b8c));
    if (k[13] != 0) return;
    // The contract row's byte +0xa grows by the sum's remainder of 8 (the original's sign-corrected idiom of a sum that is not negative).
    const auto sum = d.sample(0x10121d0c);
    c.set({{7, sum < 0 ? 1u : 0u}, {8, c.u16(c.u32(d.pool.cursor))}});
    c.put8(row() + row_at::stamina, c.u8(row() + row_at::stamina) + std::uint32_t(sum % 8));
    staff_statistics();
}

// 0x10121d60: the two statistics (0x10303560(stats, record, 6, 1 and 0x11)) kept in f31 and f30, and what the club's object at +0x80 does with them.
void Day::staff_statistics() {
    const auto stats = c.u32(c.toc(s3_toc::statistics));
    c.set_f(1, single(0x10));
    call(0x10303560, 0x10121d74, {stats, c.u32(person + person_at::player), 6, 1});
    c.set_f(0, c.f(1));
    c.set_f(31, c.f(1));
    c.set_f(1, single(0x10));
    call(0x10303560, 0x10121d9c, {c.u32(c.toc(s3_toc::statistics)), c.u32(person + person_at::player), 6, 0x11});
    c.set_f(30, c.f(1));
    if (club != 0 && c.u32(club + club_at::board) != 0 && c.u32(c.u32(club + club_at::board) + 0x1c) != 0) {
        // r13 = 0 when f31 equals the table's single at +0x14; else the draw below f31 truncated.
        const auto equal = single(0x14);
        c.set_f(0, equal);
        fp.fcmp(0, c.f(31), equal);
        if (c.f(31) == equal) {
            k[13] = 0;
        } else {
            const auto limit = d.truncated(c.f(31));
            k[13] = std::uint32_t(wide_draw(limit));
        }
        const auto record = c.u32(c.u32(club + club_at::board) + 0x1c);
        if (std::int32_t(k[13]) > sext16(std::uint32_t(byte_at(record + 0x3d) + 10))) {
            c.set_f(0, d.cn(21));
            fp.fcmp(0, c.f(30), d.cn(21));
            if (c.f(30) < d.cn(21)) {
                const auto at = c.u32(c.u32(club + club_at::board) + 0x1c);
                k[15] = std::uint32_t(sext16(std::uint32_t(byte_at(at + 0x3d) + 45 - 2 * byte_at(at + 0x36))));
                k[13] = k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[15]), 0x10122020));
                if (k[13] == 0) call(0x100d9b80, 0x10122190, {c.u32(club + club_at::board), person, 1});
            }
        }
    }
    // 0x10122190: the club's person count in range, then 0x10187680's answer, and the club the person belongs to.
    if (club == 0) return;
    if ((call(0x1014c2e0, 0x101221b0, {club, 0, 1, 0, 0}) & 0xff) == 0) return;
    if ((call(0x10187680, 0x101221c8, {c.u32(c.toc(s3_toc::injuries)), person}) & 0xff) == 2) return;
    if (club != c.u32(person + person_at::club)) return;
    if (std::int32_t(c.u32(person + person_at::id)) + day() % 14 != 0) return;
    if ((call(0x10003dc0, 0x10122228, {c.u32(c.toc(s3_toc::checks)), person, 0}) & 0xff) != 0) return;
    if ((call(0x100d3150, 0x1012223c, {person, 0}) & 0xff) != 0) return;
    // The first of three conditions in a chain: one draw below 11 against the contract row's byte, the first statistic above the single at +0x18,
    // and the second below a value scaled from the same byte and the statistics object's two doubles.
    const auto sum = d.sample(0x10122264);
    if (std::int32_t(c.u8(row() + row_at::stamina)) <= sum % 11) return;
    const auto above = single(0x18);
    c.set_f(0, above);
    fp.fcmp(0, c.f(31), above);
    if (!(c.f(31) > above)) return;
    {
        const auto stats_object = c.u32(c.toc(s3_toc::statistics));
        const auto byte = c.u8(row() + row_at::stamina);
        c.set_f(3, d.cn(9));
        c.set_f(2, d.cn(22));
        c.set_f(0, Daily::bits(byte));
        c.set_f(1, c.f64(stats_object + 0x18));
        c.set_f(3, fp.fsub(c.f(0), c.f(3)));
        c.set_f(0, d.cn(24));
        fp.fcmp(0, c.f(1), c.f(0));
        c.set_f(2, fp.fdiv(c.f(3), c.f(2)));
        if (c.f64(stats_object + 0x18) == d.cn(24)) {
            c.set_f(0, d.cn(23));
        } else {
            c.set_f(1, c.f64(stats_object + 0x10));
            c.set_f(0, c.f64(stats_object + 0x18));
            c.set_f(0, fp.fdiv(c.f(1), c.f(0)));
        }
        c.set_f(0, fp.fadd(c.f(2), c.f(0)));
        fp.fcmp(0, c.f(30), c.f(0));
        if (!(c.f(30) < c.f(0))) return;
    }
    if (contract == 0 || byte_at(contract + contract_at::morale) <= 0) return;
    if (c.u32(person + person_at::player) == 0 || sext16(c.u16(c.u32(person + person_at::player) + player_at::reputation)) <= 0xabe) return;
    if (c.u32(club + club_at::scouts) == 0 || c.u32(c.u32(club + club_at::scouts) + 0x1c) == 0) return;
    // Two more draws: below 25 against 0x100d2f50's byte, and below 400 against the record's halfword +0x24 (the first's remainder stays in r13).
    const auto first = d.sample(0x10122398);
    c.set(7, std::uint32_t(first));
    k[13] = std::uint32_t(first % 25);
    const auto object = c.u32(c.u32(club + club_at::scouts) + 0x1c);
    const auto answer = call(0x100d2f50, 0x101223e8, {object, c.u8(object + 0x37)});
    if (sext8(answer) <= std::int32_t(k[13])) return;
    const auto second = d.sample(0x10122414);
    if (sext16(c.u16(c.u32(c.u32(club + club_at::scouts) + 0x1c) + 0x24)) <= second % 400) return;
    const auto entry = call(0x103d4390, 0x10122470, {c.u32(c.toc(s3_toc::lookups)), person});
    if (entry == 0 || byte_at(entry + 0x15) == 0) return;
    call(0x100eba60, 0x10122498, {person, c.u32(club + club_at::scouts), club, 0});
}

// 0x10122498: the watched list's moves.
void Day::watched_list() {
    const auto object = [&] { return c.u32(c.toc(s3_toc::watched)); };
    if (object() == 0) return;
    if ((call(0x1070c3f0, 0x101224bc, {object(), person, 0}) & 0xff) == 0) return;
    if (club == 0) {
        call(0x1070c7f0, 0x101224dc, {object(), person});
        return;
    }
    const auto found = call(0x1070c710, 0x101224f0, {object(), person});
    if (c.u32(club) != found) {
        call(0x1070c7f0, 0x1012250c, {object(), person});
        return;
    }
    if (contract == 0) return;
    if (call(0x1037fa70, 0x10122520, {contract}) != 0) return;
    if (c.u32(contract + contract_at::flags) != 0 || byte_at(contract + contract_at::trend) <= 0) return;
    call(0x1070c7f0, 0x10122550, {object(), person});
    call(0x1070d650, 0x10122570, {object(), person, club, 3, 0, 0});
}

// 0x10122570: the contract row's byte +0xa lowered by a draw (while it is not 0 and the injury manager does not say 2).
void Day::level_fatigue() {
    if (c.u8(row() + row_at::stamina) == 0) return;
    if ((call(0x10187680, 0x10122598, {c.u32(c.toc(s3_toc::injuries)), person}) & 0xff) == 2) return;
    // r15 = the record's mood + 5 and one draw below it (a zero limit draws nothing).
    k[15] = std::uint32_t(byte_at(player + player_at::mood) + 5);
    k[13] = k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[15]), 0x101225dc));
    // r15 takes the draw as a signed byte before the next sample; one draw below 40 must be under it.
    k[15] = std::uint32_t(sext8(k[13]));
    const auto sum = d.sample(0x1012273c);
    if (std::int32_t(k[15]) <= sum % 40) return;
    // Then a draw below the byte's fifth plus 2 (r13), the row's byte lowered by it (held at the byte).
    const auto limit = std::int32_t(k[15]) / 5 + 2;
    k[13] = limit == 0 ? 0 : std::uint32_t(d.below(limit, 0x101227cc));
    const auto lowered = std::min<std::uint32_t>(k[13] & 0xff, c.u8(row() + row_at::stamina));
    c.put8(row() + row_at::stamina, c.u8(row() + row_at::stamina) - lowered);
}

// 0x10122a40: a contract's pending review is cleared when nothing keeps it.
void Day::review_flag() {
    if (contract == 0 || club == 0) return;
    if ((c.u8(contract + contract_at::state) & 8) == 0) return;
    if (c.u32(contract + contract_at::flags) != 0) return;
    if ((call(0x1037f110, 0x10122a70, {contract}) & 0xff) != 0) return;
    if ((call(0x1014c2e0, 0x10122a90, {club, 0, 1, 0, 0}) & 0xff) != 0) return;
    if ((c.u8(contract + contract_at::kind) & 0xf) == 7) return;
    c.put8(contract + contract_at::state, c.u8(contract + contract_at::state) & 0xf7);
}

// 0x10122ab4: one draw in ten: the person's mood (player +0x45) moved halfway toward a target built from the club's statistics row and the person's ties.
void Day::club_row_draw() {
    const auto sum = d.sample(0x10122ad4);
    if (sum % 10 != 0) return;
    k[13] = 10;
    if (club != 0 && c.u32(club + club_at::competition) != 0) {
        const auto competition = c.u32(c.u32(c.toc(toc::competitions)) + 4 * c.u32(c.u32(club + club_at::competition)));
        if (competition != 0) {
            // A competition whose statistics object (+8) is null: the generated reference skips the call and takes it as no row
            // (tools/compile_recomp.py at 0x10122b68; the original read page zero there). r3 = 0 and r4 = the club as the bl leaves
            // them, r5 and r0 as the loads before it leave them.
            const auto stats = c.u32(competition + 8);
            std::uint32_t stats_row = 0;
            if (stats != 0) stats_row = call(0x10459b50, 0x10122b6c, {stats, club});
            else c.set({{3, 0}, {4, club}, {5, c.u32(club + club_at::competition)}, {0, c.u32(c.u32(club + club_at::competition)) * 4}});
            if (stats_row != 0 && c.u8(stats_row + 4) < 10) {
                k[15] = 10 - c.u8(stats_row + 4);
                k[13] = k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[15]), 0x10122bb8));
                k[13] = std::uint32_t(sext8(k[13] + 10));
            }
        }
    }
    if ((call(0x100d9480, 0x10122d08, {person, club}) & 0xff) != 0) k[13] += 3;
    else if ((call(0x100d94d0, 0x10122d24, {person, club}) & 0xff) != 0) k[13] -= 3;
    if (byte_at(player + player_at::mood) == sext8(k[13])) return;
    // The change: the mean of the mood and the target (toward zero), less the mood, as a byte.
    const auto total = byte_at(player + player_at::mood) + sext8(k[13]);
    const auto half = sext8(std::uint32_t(total / 2));
    call(0x100d3570, 0x10122d7c, {person, std::uint32_t(sext8(std::uint32_t(half) - c.u8(player + player_at::mood))), 1});
}

// 0x10122d7c: the contract's flags, by draws below the person's character bytes and the club's ratings.
void Day::contract_flags() {
    // r13: a score from the steadiness and ambition bytes.
    const auto steadiness = c.u8(person + person_at::steadiness);
    std::int32_t score;
    if (steadiness == 0x14) score = -2;
    else if (sext8(steadiness) > 0xf) score = -3;
    else if (steadiness == 1) score = -8;
    else if (sext8(steadiness) < 6) score = -5;
    else score = -4;
    k[13] = std::uint32_t(score);
    const auto ambition = c.u8(person + person_at::ambition);
    if (ambition == 0x14) k[13] = std::uint32_t(sext8(k[13] - 3));
    else if (sext8(ambition) > 0xf) k[13] = std::uint32_t(sext8(k[13] - 2));
    else if (sext8(ambition) > 0xa) k[13] = std::uint32_t(sext8(k[13] - 1));
    flag_renew();
    flag_unhappy_and_transfer();
}

// 0x10122e2c: the renew flag (0x10): cleared when the club's rating is above the score, or set again against a draw when the person is not bound.
void Day::flag_renew() {
    const auto queried = call(0x1037fa70, 0x10122e34, {contract});
    if ((queried & contract_flag::renew) != 0) {
        if (club == 0) call(0x1037fa50, 0x10122e88, {contract, contract_flag::renew});
        else if (rating(4) > sext8(k[13])) call(0x1037fa50, 0x10122e78, {contract, contract_flag::renew});
    } else if (club != 0) {
        const auto age = std::int32_t(call(0x10718130, 0x10122ea4, {k[reg::game_date], c.u32(person + person_at::date_a), c.u32(person + person_at::date_b)}));
        if (age <= byte_at(person + person_at::drive) + 0x5a) return;
        if (rating(4) >= sext8(k[13])) return;
        const auto kind = c.u8(contract + contract_at::kind) & 0xf;
        if (kind != 1 && kind != 2 && kind != 3) return;
        if (byte_at(person + person_at::ambition) + byte_at(person + person_at::drive) >= 0x14) return;
        k[15] = std::uint32_t(byte_at(person + person_at::ambition) + 5);
        k[13] = k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[15]), 0x10122f64));
        if (k[13] == 0) call(0x1037f8a0, 0x101230b4, {contract, contract_flag::renew});
    }
}

// 0x101230b4: the unhappy flag (0x1000) cleared on one draw in ten, and the transfer flag (0x200) cleared when a draw below a byte of the
// bearing is under the contract's wish; then the two flag blocks of +0x50.
void Day::flag_unhappy_and_transfer() {
    if ((call(0x1037fa70, 0x101230bc, {contract}) & contract_flag::unhappy) != 0) {
        const auto sum = d.sample(0x101230e4);
        if (sum % 10 == 0) call(0x1037fa50, 0x1012312c, {contract, contract_flag::unhappy});
    }
    // r16: how many draws the bearing allows (0, 1, 2, 3 or 5).
    const auto bearing = byte_at(person + person_at::bearing);
    k[16] = bearing > 0xf ? 0 : bearing > 0xa ? 1 : bearing > 5 ? 2 : bearing > 1 ? 3 : 5;
    if ((call(0x1037fa70, 0x10123198, {contract}) & contract_flag::transfer) != 0) {
        k[13] = std::uint32_t(byte_at(contract + contract_at::wish));
        k[15] = sext8(k[16]) == 0 ? 0 : std::uint32_t(d.below(sext8(k[16]), 0x101231d8));
        if (sext8(k[13]) > sext16(k[15] + 1)) call(0x1037fa50, 0x10123350, {contract, contract_flag::transfer});
    }
    // The three bits set on the contract: 0x40000000 and 0x20000000 (the same chain, one draw's offset apart), then the rest.
    bump(contract_flag::first, 4, {0x10123374, 0x10123414, 0x10123568, 0x101235c4, 0x1012373c, 0x10123890, 0x101238cc, 0x10123a44, 0x10123b98});
    bump(contract_flag::second, 0, {0x10123bbc, 0x10123c58, 0x10123dac, 0x10123e04, 0x10123f7c, 0x101240d0, 0x10124108, 0x10124280, 0x101243d4});
    third_and_last();
}

// The bit-setting chain of 0x10123350 (bit 0x40000000, the draws' limits the bearing byte + 4) and 0x10123b98 (bit 0x20000000, the bearing byte): with no
// club the bit is set at once (0x1037f7d0); with a club, on a day where the id and the day sum to a multiple of 7, by the club's rating (+4: above 2,
// above 0, or not): one draw alone, or two compared (the steadiness byte + 5 or + 0x19 bounds the second).
void Day::bump(std::uint32_t bit, std::int32_t extra, const BumpBacks& backs) {
    const auto draw_bearing = [&](std::uint32_t back) {
        k[15] = std::uint32_t(byte_at(person + person_at::bearing) + extra);
        k[13] = k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[15]), back));
    };
    if (club == 0 && (flags() & bit) != 0) {
        call(0x1037f7d0, backs.alone, {contract, bit});
        return;
    }
    if ((flags() & bit) == 0) return;
    if (std::int32_t(c.u32(person + person_at::id) + std::uint32_t(day())) % 7 != 0) return;
    const auto standing = rating(4);
    if (standing > 2) {
        draw_bearing(backs.one_draw);
        if (k[13] != 0) call(0x1037f7d0, backs.one_call, {contract, bit});
        return;
    }
    const bool middle = standing > 0;
    draw_bearing(middle ? backs.two_first : backs.three_first);
    k[16] = std::uint32_t(sext16(std::uint32_t(byte_at(person + person_at::steadiness) + (middle ? 5 : 0x19))));
    k[15] = k[16] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[16]), middle ? backs.two_second : backs.three_second));
    if (std::int32_t(k[13]) > std::int32_t(k[15])) call(0x1037f7d0, middle ? backs.two_call : backs.three_call, {contract, bit});
}

// 0x101243d4: the bit 0x80000000 (a draw below the bearing byte, then one in 15; or the wish above 2 on a day the id and the day's remainder of 10
// cancel), then the trend byte, the bonus flag and the last bit.
void Day::third_and_last() {
    if ((flags() & contract_flag::third) != 0) {
        k[15] = std::uint32_t(byte_at(person + person_at::bearing));
        k[13] = k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[15]), 0x10124414));
        bool set = false;
        if (k[13] != 0 && d.sample(0x10124578) % 15 == 0) {
            call(0x1037f7d0, 0x101245c8, {contract, contract_flag::third});
            set = true;
        }
        if (!set && byte_at(contract + contract_at::wish) > 2 && std::int32_t(c.u32(person + person_at::id)) + day() % 10 == 0 &&
            byte_at(contract + contract_at::morale) > 0) {
            k[15] = std::uint32_t(byte_at(person + person_at::bearing));
            k[13] = k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[15]), 0x1012464c));
            if (k[13] != 0) call(0x1037f7d0, 0x101247a0, {contract, contract_flag::third});
        }
    }
    trend_and_bonus();
}

// 0x101247a0: the contract's trend byte rises by 5 (held within +-100) for an ambitious or driven person, then the bonus flag (0x4) and the last bit.
void Day::trend_and_bonus() {
    const auto raise = [&] {
        const auto next = byte_at(contract + contract_at::trend) + 5;
        c.put8(contract + contract_at::trend, std::uint32_t(next > 0x64 ? 0x64 : next < -0x64 ? -0x64 : next));
    };
    if (club != 0 && c.u32(contract + contract_at::flags) == 0 && (call(0x100d3150, 0x101247c0, {person, 0}) & 0xff) == 0 && rating(5) == 0 &&
        byte_at(person + person_at::ambition) > 0xe)
        raise();
    if (c.u32(contract + contract_at::flags) == 0 && club != 0 && rating(4) > 2 && byte_at(person + person_at::drive) > 0xa) raise();

    if ((call(0x1037fa70, 0x101248e0, {contract}) & contract_flag::bonus) != 0) {
        if (club == 0) {
            call(0x1037fa50, 0x101248fc, {contract, contract_flag::bonus});
        } else if (rating(5) < 3) {
            call(0x1037fa50, 0x10124930, {contract, contract_flag::bonus});
        } else {
            k[15] = std::uint32_t(byte_at(person + person_at::bearing));
            k[13] = k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[15]), 0x10124968));
            k[16] = std::uint32_t(rating(5) + 1);
            k[15] = k[16] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[16]), 0x10124af0));
            if (std::int32_t(k[13]) > std::int32_t(k[15])) call(0x1037fa50, 0x10124c40, {contract, contract_flag::bonus});
        }
    } else if (club != 0) {
        // t: the bearing byte's band (5 for 0x14, then 3, 2, 1, 0 above 0xf, 0xa, 5).
        const auto raw = c.u8(person + person_at::bearing);
        const auto band = raw == 0x14 ? 5 : sext8(raw) > 0xf ? 3 : sext8(raw) > 0xa ? 2 : sext8(raw) > 5 ? 1 : 0;
        if (byte_at(person + person_at::steadiness) > 0xa && byte_at(person + person_at::ambition) > 0xa && rating(5) > band + 7) {
            k[15] = std::uint32_t(byte_at(person + person_at::bearing) + band + 1);
            k[13] = k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[15]), 0x10124d38));
            if (k[13] == 0) call(0x1037f8a0, 0x10124e88, {contract, contract_flag::bonus});
        }
    }
    if ((flags() & contract_flag::last) != 0 && club == 0) call(0x1037f7d0, 0x10124eac, {contract, contract_flag::last});
}
}

std::uint32_t run_s3(Daily& d, std::uint32_t entry) {
    Day day(d);
    if (entry == 0x10121b50) day.job_eleven();
    day.watched_list();
    day.level_fatigue();
    day.review_flag();
    day.club_row_draw();
    if (day.contract != 0) day.contract_flags();
    return exit_to_s4;
}
}
