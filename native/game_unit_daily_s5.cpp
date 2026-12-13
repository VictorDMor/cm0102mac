// GAME.CPP block `daily`, section `s5` (0x10127a1c..0x1012a3a0, 2,657 instructions) of 0x1011c330, the daily pass over the people: the
// middle of one person's day. Entries 0x10127a1c and 0x10128fbc; exits 0x1012a3a0 (s6) and 0x1012cb38 (s6).
//
//   0x10127a1c  a person with a player record and a club who has not moved, whose contract is for a good enough player and whose id and
//               the date fall on the same day of five, may be moved by one of the club events (0x10649fb0 and 0x1067e210: codes 0, 2,
//               0xc, 0xd, 0x2b): the contract's ratings are read from the statistics object (0x10303560 and friends) and compared by the
//               pooled draws; every path ends at 0x10128fbc
//   0x10128fbc  the contract's flags: when the contract is unsettled (0x1037f110, a morale below -25, or the flag 8) the person's value
//               is priced (0x10084be0), scaled by the club's reputation and the person's character, and flags 8 and 0x400000 follow
//   0x1012990c  the contract's reviews: a flag is set at once for some jobs (0x10 and 2), or a morale drop and a review of the date a
//               job may end (the pow of the club's reputation against the player's), a retirement-age review (0x100da320 and 0x100d9b80),
//               the long-service review (flag 1) and the wish to leave (flag 2)
//
// Registers. r13, r15 and r16 are this section's variables (the draw's limit and result, the character score, the price); the call trace
// compares them at every call, so each write of the original is mirrored in `k`. f24-f31 hold the person's ratings read from the
// statistics object (f29 the club's rate, f30 and f31 two ratings, f28 the fitness, f27 a ratio, f26/f25/f24 three more); they are written
// with c.set_f where the original writes them. The volatile registers the later sections read as leftovers are r7 and r8 (the exits to
// 0x1012cb38 and the calls to 0x100d5de0): they change only through the callees (as in the original) and the arguments set for a call;
// the one other write is r7 = the table of singles before the third call of 0x10303560 (0x10127d24), and, in the large arm of the draw
// at 0x10128cf0, the first level's remainders (draw_word's leave_registers). The other draws' limits are bytes and halfwords
// (+-0x10000 never reached), so their large arms cannot run.
//
// Callees run through the dispatcher at the original's return address (`d.owner`), with the routine's own stack pointer: DATE.CPP
// 0x10717890 at 0x10129b90 reads stale bytes of the stack there, so the order of the callees before it must stay.
#include "game_unit_daily.hpp"
#include "game_unit.hpp"
#include "game_unit_pool.hpp"

namespace cm::aot::game_unit::daily {

namespace {
// TOC cells (`lwz r3,slot(r2); lwz r3,0(r3)`) and tables this section reads beyond game_unit_detail.hpp's toc::.
namespace s5_toc {
inline constexpr std::int32_t
    injuries = -0x7ba0,      // cell: the injury manager (0x10187680 and 0x1018c340's first argument)
    events = -0x7b94,        // cell: the object 0x10649fb0, 0x1067e210 and 0x10658480 take (the club events: inferred)
    statistics = -0x7b3c,    // cell: the statistics object (0x10303560 and 0x10303090's first argument; +0x10 and +0x18 two doubles)
    singles = -0x54f8,       // the table of singles (the slot holds its address)
    club_levels = -0x7984,   // cell: 8-byte rows by club id (+4: a signed byte)
    squads = -0x7b40,        // cell: the object 0x103f43b0 and 0x103e6470 take (inferred)
    history = -0x7ab8,       // cell: the object 0x10103510 takes (inferred)
    assignments = -0x7b28;   // cell: the object 0x102de3c0 takes (inferred)
}
// The person's fields this section reads (the game database's record; the names follow develop).
namespace person_at {
inline constexpr std::uint32_t id = 0x00, value = 0x08 /* word */, player = 0x14, link = 0x20, started = 0x4c, ended = 0x50 /* words */,
                               age = 0x5c /* halfword, low byte signed */, service = 0x5e, kind = 0x60, job = 0x62, temperament = 0x63, drive = 0x65,
                               bearing = 0x66, ambition = 0x67, loyalty = 0x68, professionalism = 0x69;
}
// The person's contract row (r28).
namespace contract_at {
inline constexpr std::uint32_t since_day = 0x28 /* signed halfword */, since_year = 0x2a /* unsigned halfword */, until = 0x2c /* word */,
                               level = 0x44 /* signed byte */, level_b = 0x46 /* signed byte */, morale = 0x4c /* signed byte, held in -100..100 */,
                               flags = 0x50 /* word */, watch = 0x54 /* byte */, kind = 0x60 /* low nibble */;
}
namespace flag {
inline constexpr std::uint32_t one = 1, two = 2, four = 4, eight = 8, sixteen = 0x10, wish = 0x400000, either = 0x101;
}
namespace player_at {
inline constexpr std::uint32_t rating = 0x0a /* signed halfword */, kind = 0x0f, mark = 0x45 /* signed byte */;
}
constexpr std::uint32_t to_s6 = 0x1012a3a0, review_done = 0x1012cb38;

struct Day {
    Daily& d;
    Cpu& c;
    Kept& k;
    Fpu& fp;
    const std::uint32_t p, club, ctr, rec;  // r30, r27, r28, r29 (none changes in this section)
    double fr[32]{};                        // f24-f31, as the original holds them
    double bonus = 0;                       // f2 after the club's bonus (0x10127e34), read once more at 0x1012851c

    explicit Day(Daily& daily)
        : d(daily), c(daily.c), k(daily.k), fp(daily.fp), p(daily.k[reg::person]), club(daily.k[reg::club]), ctr(daily.k[reg::contract]),
          rec(daily.k[reg::player]) {}

    // The unit's doubles (the table r19 holds) and singles, and the int-to-double conversions the compiler writes.
    double cn(std::uint32_t offset) { return c.f64(k[19] + offset); }
    double single(std::uint32_t offset) { return double(c.f32(c.toc(s5_toc::singles) + offset)); }
    double int_double(std::int32_t value) { return fp.fsub(Daily::bits(std::uint32_t(value) ^ 0x80000000u), cn(8)); }
    double int_single(std::int32_t value) { return fp.fsubs(Daily::bits(std::uint32_t(value) ^ 0x80000000u), cn(8)); }
    std::int32_t truncated(double value) { return std::int32_t(std::uint32_t(fp.fctiwz(0, value))); }
    void cmp(double a, double b) { fp.fcmp(0, a, b); }
    void put(unsigned n, double value) { fr[n] = value; c.set_f(n, value); }
    std::uint32_t cell(std::int32_t slot) { return c.u32(c.toc(slot)); }
    std::int32_t byte(std::uint32_t at) { return sext8(c.u8(at)); }
    std::int32_t half(std::uint32_t at) { return sext16(c.u16(at)); }
    // The person's age byte: the halfword's low byte, signed.
    std::int32_t age() { return sext8(c.u16(p + person_at::age)); }
    std::uint32_t call(std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> arguments) { return d.owner(entry, back, arguments); }
    std::int32_t flag_byte(std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> arguments) { return sext8(call(entry, back, arguments)); }

    // 0x10649fb0(events, person, club, code, 0, 0): a club event for the person.
    void event(std::uint32_t code, std::uint32_t back) { call(0x10649fb0, back, {cell(s5_toc::events), p, club, code, 0, 0}); }
    // The contract's morale, a signed byte, moved by `delta` and held in -100..100.
    void morale(std::int32_t delta) {
        const auto value = byte(ctr + contract_at::morale) + delta;
        c.put8(ctr + contract_at::morale, value > 100 ? 100u : value < -100 ? 0x9cu : std::uint32_t(value));
    }
    // The draw below `limit` (a byte or halfword: the large arm cannot run) into r13, the limit held in `limit_register`.
    std::int32_t draw(std::int32_t limit, unsigned limit_register, std::uint32_t back) {
        k[limit_register] = std::uint32_t(limit);
        const auto value = d.below(limit, back);
        k[13] = std::uint32_t(value);
        return value;
    }
    std::uint32_t contract_row() { return c.u32(k[reg::contracts]) + c.u32(p + person_at::id) * 0x64; }

    bool opening();
    void ratings();
    void events();
    std::uint32_t tail();
    void price();
    std::uint32_t reviews();
    std::uint32_t long_service();
    std::int32_t days_since_signing();
    std::int32_t offer_after(std::int32_t days);
};

// 0x10127a1c..0x10127c68: whether the person is one the club events consider (any failed test goes to 0x10128fbc), and the draw on
// the person's ambition that may stop them.
bool Day::opening() {
    if (c.u32(p + person_at::player) == 0) return false;
    if (byte(d.local(local::club_moved)) != 0) return false;
    if (club == 0) return false;
    if (c.u32(club + club_row::captain) == 0) return false;
    if (byte(ctr + contract_at::level) <= 0x2d) return false;
    if (flag_byte(0x10187680, 0x10127a68, {cell(s5_toc::injuries), p}) == 2) return false;
    if (byte(ctr + contract_at::level_b) <= 1) return false;
    if ((half(k[reg::game_date]) + std::int32_t(c.u32(p + person_at::id))) % 5 != 3) return false;
    if (flag_byte(0x100d9440, 0x10127ac4, {club, k[reg::game_date]}) == 0) return false;
    // The ambition, halved toward zero, is the limit of a draw; a person it does not stop (a draw of 0 or a limit of 0) is checked
    // by 0x10658480.
    const auto half_ambition = byte(p + person_at::ambition) / 2;
    k[15] = std::uint32_t(half_ambition);
    k[13] = std::uint32_t(d.below(half_ambition, 0x10127b0c));
    if (k[13] != 0 && flag_byte(0x10658480, 0x10127c60, {cell(s5_toc::events), p}) == 0) return false;
    return true;
}

// 0x10127c68..0x10127e38: the person's ratings from the statistics object (f24-f31) and the club's bonus.
void Day::ratings() {
    const auto stats = cell(s5_toc::statistics);
    const auto reference = c.f64(stats + 0x18);
    cmp(reference, cn(0xc0));
    put(29, reference == cn(0xc0) ? cn(0xb8) : fp.fdiv(c.f64(stats + 0x10), c.f64(stats + 0x18)));
    put(29, fp.frsp(fr[29]));
    const auto rating = [&](std::uint32_t kind, std::uint32_t back) {
        c.set_f(1, single(0x10));
        call(0x10303560, back, {cell(s5_toc::statistics), c.u32(p + person_at::player), 6, kind});
        return c.f(1);
    };
    put(30, rating(1, 0x10127cb8));
    put(31, rating(0x11, 0x10127ce0));
    const auto fitness = flag_byte(0x10303090, 0x10127cf4, {cell(s5_toc::statistics), c.u32(p + person_at::player)});
    const auto scaled_fitness = fp.fdiv(int_double(fitness), cn(0x98));
    put(28, fp.frsp(scaled_fitness));
    c.set(7, c.toc(s5_toc::singles));  // `lwz r7,-0x54f8(r2)` at 0x10127d24: the singles' address stays in r7 past the call
    const auto numerator = rating(2, 0x10127d40);
    cmp(fr[30], cn(0x18));
    const auto denominator = fp.frsp(fr[30] > cn(0x18) ? fr[30] : cn(0x18));
    put(27, fp.fdivs(numerator, denominator));
    put(26, rating(2, 0x10127d84));
    put(25, rating(5, 0x10127dac));
    call(0x103031f0, 0x10127dc0, {cell(s5_toc::statistics), c.u32(p + person_at::player)});
    put(24, c.f(1));
    // The club's bonus: its level (a signed byte of the club-level row) times a constant, held to two singles.
    const auto level = byte(cell(s5_toc::club_levels) + c.u32(club) * 8 + 4);
    const auto scale = fp.fmul(cn(0xf0), int_double(level));
    bonus = fp.frsp(scale);
    cmp(bonus, cn(0x90));
    if (bonus > cn(0x90)) bonus = single(0x20);
    else {
        cmp(bonus, cn(0xf8));
        if (bonus < cn(0xf8)) bonus = single(0x24);
    }
    put(31, fp.fadds(fr[31], bonus));
}

// The event choice (0x10127e38..0x10128fbc): a long tree of draws against the ratings. Every path ends at 0x10128fbc (`return`).
// The labels keep the original's addresses: the tree's joins are many, and each is reached from several tests.
void Day::events() {
    double t, u, f3, f4;
    std::int32_t n;
    if (c.u8(p + person_at::job) != 0xb) goto at_851c;
    cmp(fr[30], single(0x18));
    if (!(fr[30] > single(0x18))) goto at_851c;
    t = fp.fadds(fr[28], bonus);
    u = fp.fsub(fr[29], cn(0x100));
    cmp(t, u);
    if (!(t < u)) goto at_851c;
    cmp(fr[26], single(0x28));
    if (!(fr[26] < single(0x28))) goto at_851c;
    cmp(fr[25], single(0x28));
    if (!(fr[25] < single(0x28))) goto at_851c;
    t = fp.fadds(fr[26], fr[25]);
    cmp(t, single(0x2c));
    if (!(t < single(0x2c))) goto at_851c;
    if (byte(cell(s5_toc::club_levels) + c.u32(club) * 8 + 4) >= 0) goto at_851c;
    n = d.sample(0x10127edc) % 5;
    f3 = fp.fsub(fr[29], cn(0x108));
    u = fp.fdiv(int_single(n), cn(0xe0));
    u = fp.fadd(f3, u);
    cmp(fr[31], u);
    if (!(fr[31] < u)) goto at_7fcc;
    n = d.sample(0x10127f6c) % 10 + 5;
    u = int_single(n);
    cmp(fr[30], u);
    if (fr[30] > u) goto at_8168;
at_7fcc:
    t = fp.fadd(cn(0x110), fr[29]);
    cmp(fr[31], t);
    if (!(fr[31] < t)) goto at_806c;
    t = fp.fsub(fr[29], cn(0xd8));
    cmp(fr[28], t);
    if (!(fr[28] < t)) goto at_806c;
    n = d.sample(0x1012800c) % 10 + 5;
    u = int_single(n);
    cmp(fr[30], u);
    if (fr[30] > u) goto at_8168;
at_806c:
    cmp(fr[28], fr[31]);
    f4 = fr[28] < fr[31] ? fr[28] : fr[31];
    n = half(rec + player_at::rating) - half(club + club_row::reputation);
    f3 = fp.fadd(cn(0x110), fr[29]);
    t = fp.fdiv(int_double(n), cn(0x118));
    t = fp.fadd(f3, t);
    cmp(f4, t);
    if (!(f4 < t)) return;
    t = fp.fadd(cn(0x100), fr[29]);
    cmp(fr[31], t);
    if (!(fr[31] < t)) return;
    n = d.sample(0x101280f4) % 15 + 5;
    u = int_single(n);
    cmp(fr[30], u);
    if (!(fr[30] > u)) return;
    cmp(fr[24], cn(0x120));
    if (!(fr[24] <= cn(0x120))) return;
at_8168:
    if (flag_byte(0x103f43b0, 0x1012817c, {cell(s5_toc::squads), p, 0}) != 0) {
        n = d.sample(0x101281a4) % 5;
        t = fp.fdiv(int_single(n), cn(0xe0));
        t = fp.fsub(fr[29], t);
        cmp(fr[28], t);
        if (fr[28] < t) {
            event(0xc, 0x1012822c);
            return;
        }
    }
    // The person's two dates against the game date (0x10718130): fewer than 180 minus the bearing days and a draw that is not a
    // multiple of ten, and the person is moved (code 2).
    n = std::int32_t(call(0x10718130, 0x10128240, {k[reg::game_date], c.u32(p + person_at::started), c.u32(p + person_at::ended)}));
    if (n < 0xb4 - byte(p + person_at::bearing) && d.sample(0x10128274) % 10 != 0) {
        event(2, 0x101282d0);
        return;
    }
    t = fp.fadd(cn(0x108), fr[29]);
    cmp(fr[28], t);
    if (!(fr[28] < t)) goto at_84f8;
    t = fp.fadd(cn(0x108), fr[28]);
    cmp(t, fr[31]);
    if (!(t < fr[31])) goto at_84f8;
    draw(std::int32_t(c.u8(contract_row() + 0xa)) + 0x14, 15, 0x10128338);
    if (std::int32_t(k[13]) > d.sample(0x10128494) % 50) {
        event(0xd, 0x101284f4);
        return;
    }
at_84f8:
    event(0, 0x10128518);
    return;
at_851c:
    t = fp.fadd(cn(0x100), fr[29]);
    t = fp.fsub(t, bonus);
    cmp(fr[28], t);
    if (!(fr[28] > t)) return;
    cmp(fr[24], cn(0xd0));
    if (!(fr[24] >= cn(0xd0))) return;
    cmp(fr[30], single(0x28));
    if (!(fr[30] > single(0x28))) goto at_877c;
    if (d.sample(0x10128570) % 10 != 0) goto at_877c;
    t = fp.fadd(cn(0x128), fr[29]);
    cmp(fr[31], t);
    if (!(fr[31] > t)) {
        t = fp.fadd(cn(0x130), fr[29]);
        cmp(fr[28], t);
        if (!(fr[28] > t)) goto at_877c;
    }
    // A person the club may be rid of: a trusting club's second chance (0x100d9520), else a draw on the person's drive.
    if (club == 0) return;
    if (flag_byte(0x100d9520, 0x101285e0, {c.u32(club + club_row::captain), p}) == 0) return;
    draw(100 - 4 * byte(p + person_at::drive), 15, 0x10128628);
    if (k[13] != 0) return;
    call(0x100ec300, 0x10128778, {p, club});
    return;
at_877c:
    n = d.sample(0x1012879c) % 5 + 3;
    u = int_single(n);
    cmp(fr[30], u);
    if (fr[30] > u) {
        t = fp.fadd(cn(0x138), fr[29]);
        cmp(fr[31], t);
        if (fr[31] > t) goto at_8fa0;
    }
    n = d.sample(0x1012882c) % 4;
    f3 = cn(0x140);
    t = fp.fdiv(int_single(n), cn(0xe0));
    t = fp.fadd(f3, t);
    cmp(fr[27], t);
    if (fr[27] > t) {
        t = fp.fadd(cn(0x110), fr[29]);
        cmp(fr[28], t);
        if (fr[28] > t) {
            n = d.sample(0x101288bc) % 20 + 4;
            u = int_single(n);
            cmp(fr[30], u);
            if (fr[30] > u) goto at_8fa0;
        }
    }
    n = d.sample(0x1012893c) % 20 + 10;
    u = int_single(n);
    cmp(fr[30], u);
    if (fr[30] > u) {
        n = d.sample(0x101289bc) % 10;
        f3 = fp.fadd(cn(0x148), fr[29]);
        t = fp.fdiv(int_single(n), cn(0xe0));
        t = fp.fadd(f3, t);
        cmp(fr[31], t);
        if (fr[31] > t) goto at_8fa0;
    }
    n = d.sample(0x10128a4c) % 20 + 10;
    u = int_single(n);
    cmp(fr[30], u);
    if (fr[30] > u) {
        n = d.sample(0x10128acc) % 10;
        f3 = fp.fadd(cn(0x148), fr[29]);
        f4 = fp.fadds(fr[28], fr[31]);
        f4 = fp.fmul(f4, cn(0xe8));
        t = fp.fdiv(int_single(n), cn(0xe0));
        t = fp.fadd(f3, t);
        cmp(f4, t);
        if (f4 > t) {
            // Two draws, below the player's rating and below twice the club's reputation: the first above the second moves the person.
            draw(half(c.u32(p + person_at::player) + player_at::rating), 15, 0x10128b80);
            const auto twice = std::int32_t(std::uint32_t(half(club + club_row::reputation)) << 1);
            k[16] = std::uint32_t(twice);
            if (twice == 0) k[15] = 0;
            else k[15] = std::uint32_t(draw_word(c, k, d.pool, twice, 15, k[19], 0x10128cf0, 0x10128dc8, true));
            if (std::int32_t(k[13]) > std::int32_t(k[15])) goto at_8fa0;
        }
    }
    n = d.sample(0x10128e54) % 20 + 10;
    u = int_single(n);
    cmp(fr[30], u);
    if (!(fr[30] > u)) return;
    n = d.sample(0x10128ed4) % 16;
    f3 = fp.fadd(cn(0x108), fr[29]);
    t = fp.fdiv(int_single(n), cn(0xe0));
    t = fp.fadd(f3, t);
    cmp(fr[31], t);
    if (!(fr[31] > t)) return;
    n = d.sample(0x10128f58) % 2;
    if (!(std::int32_t(c.u8(contract_row() + 0xc) >> 4) > n)) return;
at_8fa0:
    call(0x1067e210, 0x10128fbc, {cell(s5_toc::events), p, club, 0x2b, 0});
}

// The days from the contract's start to the game date, held to 0..0x28a (0x10129fc0..0x10129ff8 and 0x1012a1b4..0x1012a1fc).
std::int32_t Day::days_since_signing() {
    const auto date = k[reg::game_date];
    const auto days = std::int32_t(c.u16(date + date_layout::year) - c.u16(ctr + contract_at::since_year)) * 0x16d +
                      (half(date + date_layout::day) - half(ctr + contract_at::since_day));
    return days < 0 ? 0 : days > 0x28a ? 0x28a : days;
}

// What the player's rating, the days and the person's drive and mark make the review's offer: 0x10129a... `rating + 2 days - 0x640 -
// 100 drive - (50 mark - 500)`.
std::int32_t Day::offer_after(std::int32_t days) {
    return half(rec + player_at::rating) + (2 * days - 0x640) - byte(p + person_at::drive) * 100 - (byte(rec + player_at::mark) * 0x32 - 500);
}

// 0x10128fbc: the contract's flags. An unsettled contract (0x1037f110, a morale under -25 or the flag 8) is priced; then the flag
// 0x400000, the reviews and the long-service and leave wishes follow. Returns the exit.
std::uint32_t Day::tail() {
    if (flag_byte(0x1037f110, 0x10128fc4, {ctr}) != 0 || byte(ctr + contract_at::morale) < -0x19 ||
        (call(0x1037fa70, 0x10128fe4, {ctr}) & flag::eight) != 0)
        price();
    // 0x1012990c: the wish to leave the club (0x400000) is dropped for a person without a club, or a club the object finds no ground for.
    if ((c.u32(ctr + contract_at::flags) & flag::wish) != 0) {
        if (club == 0) call(0x1037f7d0, 0x10129930, {ctr, flag::wish});
        else {
            const auto ground = call(0x10103510, 0x10129944, {cell(s5_toc::history), club});
            if (ground != 0 && flag_byte(0x100f55b0, 0x10129950, {ground}) >= 0) call(0x1037f7d0, 0x10129968, {ctr, flag::wish});
        }
    }
    return reviews();
}

// 0x10128fec..0x1012990c: the person's price (0x10084be0), the club's character score and the flag 8 that follows.
void Day::price() {
    const bool club_review = club != 0 && flag_byte(0x1014c2e0, 0x1012900c, {club, 0, 1, 0, 0}) != 0;
    k[13] = call(0x10084be0, club_review ? 0x10129030 : 0x10129054, {c.u32(k[reg::contract_manager]), p, club, 0, 0xffffffffu, club_review ? 1u : 0u});
    // The score r15: points for the contract's flags, the person's temperament and drive, the club's callbacks and the person's age.
    k[15] = 0;
    if (c.u32(ctr + contract_at::flags) != 0) k[15] = std::uint32_t(sext8(k[15] + 5));
    if ((c.u32(ctr + contract_at::flags) & flag::either) != 0) k[15] = std::uint32_t(sext8(k[15] + 5));
    if (c.u8(p + person_at::temperament) == 0x14) k[15] += 2;
    else if (byte(p + person_at::temperament) > 0xf) k[15] += 1;
    if (c.u8(p + person_at::drive) == 1) k[15] += 3;
    else if (byte(p + person_at::drive) < 5) k[15] += 1;
    else if (c.u8(p + person_at::drive) == 0x14) k[15] -= 3;
    else if (byte(p + person_at::drive) > 0xf) k[15] -= 1;
    if (flag_byte(0x100da0b0, 0x1012910c, {p, club}) != 0) k[15] -= 2;
    else if (flag_byte(0x100da050, 0x10129128, {p, club}) != 0) k[15] += 2;
    if (age() < 0x14) k[15] -= 4;
    else if (age() < 0x17) k[15] -= 2;
    // The score picks the single the price is scaled by.
    const auto score = sext8(k[15]);
    const std::uint32_t offset = score > 10 ? 0x30 : score > 8 ? 0x34 : score > 5 ? 0x18 : score > 3 ? 0x38 : score > 1 ? 0x3c : score == 0 ? 0x40
                                 : score < -2 ? 0x44 : score < 0 ? 0x48 : 0x4c;
    const double factor = single(offset);
    // The price (r13), scaled in three bands, then by the factor.
    const auto first = std::int32_t(k[13]);
    if (first < 500000) k[13] = std::uint32_t(truncated(fp.fmul(cn(0x150), int_single(first))));
    else if (first < 2500000) {
        const auto base = fp.fsubs(Daily::bits(k[13] ^ 0x80000000u), cn(8));
        const auto offset_value = fp.fsubs(base, single(0x50));
        k[13] = std::uint32_t(truncated(fp.multiply_add(0x101292a4, cn(0x70), offset_value, cn(0x158))));
    } else {
        const auto base = fp.fsubs(Daily::bits(k[13] ^ 0x80000000u), cn(8));
        const auto offset_value = fp.fsubs(base, single(0x54));
        k[13] = std::uint32_t(truncated(fp.multiply_add(0x101292e8, cn(0xa0), offset_value, cn(0x160))));
    }
    const auto scaled = fp.fsub(Daily::bits(k[13] ^ 0x80000000u), cn(8));
    k[13] = std::uint32_t(truncated(fp.fmul(scaled, factor)));
    // A club above 5750 reputation with a contract of level above 0 changes the price by the contract's kind and the club's review.
    if (club != 0 && half(club + club_row::reputation) > 0x1676 && byte(ctr + contract_at::level) > 0) {
        const auto kind = c.u8(ctr + contract_at::kind) & 0xf;
        std::uint32_t with_review, without_review, back;
        if (kind == 2) { with_review = 0x170; without_review = 0x168; back = 0x10129420; }
        else if (kind == 1) { with_review = 0x168; without_review = 0x168; back = 0x10129390; }
        else if (kind == 3) { with_review = 0x130; without_review = 0x170; back = 0x101294b0; }
        else { with_review = 0x178; without_review = 0x130; back = 0x10129540; }
        const bool review = club != 0 && flag_byte(0x1014c2e0, back, {club, 0, 1, 0, 0}) != 0;
        const auto before = fp.fsub(Daily::bits(k[13] ^ 0x80000000u), cn(8));
        k[13] = std::uint32_t(truncated(fp.fmul(cn(review ? with_review : without_review), before)));
    }
    // Flag 8 (a contract the club may release): set on a draw below the person's professionalism when the person is worth little to the
    // club, cleared on a draw below the person's ambition when worth more; both only on a value above 250000.
    const auto value = std::int32_t(c.u32(p + person_at::value));
    if ((call(0x1037fa70, 0x101295b4, {ctr}) & flag::eight) == 0) {
        if (value > 250000 && value > std::int32_t(k[13])) {
            k[15] = std::uint32_t(byte(p + person_at::professionalism) + 5);
            draw(std::int32_t(k[15]), 15, 0x101297bc);
            if (k[13] == 0) call(0x1037f8a0, 0x1012990c, {ctr, flag::eight});
        }
    } else if (value < 250000 || value < std::int32_t(k[13])) {
        k[15] = std::uint32_t(byte(p + person_at::ambition));
        draw(std::int32_t(k[15]), 15, 0x10129610);
        if (k[13] != 0) call(0x1037fa50, 0x10129760, {ctr, flag::eight});
    }
}

// 0x10129968..: the contract's reviews. Returns the exit: 0x1012cb38, or 0x1012a3a0 (the leave wish's end).
std::uint32_t Day::reviews() {
    const auto job = c.u8(p + person_at::job);
    // A watched contract, a person the object 0x102de3c0 names or a job that never reviews: flags 0x10 and 2 set.
    if (byte(ctr + contract_at::watch) != 0 || flag_byte(0x102de3c0, 0x10129984, {cell(s5_toc::assignments), p}) != 0 || job == 0xc || job == 8 ||
        job == 6 || job == 9) {
        call(0x1037f7d0, 0x101299c8, {ctr, flag::sixteen});
        call(0x1037f7d0, 0x101299d4, {ctr, flag::two});
        return review_done;
    }
    // A person the injury manager lists as out (state 2) for more than 14 days: flag 0x10 only.
    if (const auto injuries = cell(s5_toc::injuries); injuries != 0) {
        if (flag_byte(0x10187680, 0x101299f8, {injuries, p}) == 2 && call(0x1018c340, 0x10129a14, {injuries, p}) != 0) {
            const auto record = call(0x1018c340, 0x10129a2c, {injuries, p});
            if (half(record + 0x34) > 0xe) {
                call(0x1037f7d0, 0x10129a44, {ctr, flag::sixteen});
                return review_done;
            }
        }
    }
    if ((c.u8(ctr + contract_at::kind) & 0xf) == 0 && c.u32(club + club_row::captain) != 0 && flag_byte(0x103e6470, 0x10129a70, {cell(s5_toc::squads), p}) == 0 &&
        flag_byte(0x100d3150, 0x10129a84, {p, club}) == 0) {
        // A club where the person is a captain's pick: a date (0x10717890) that follows from the club's reputation against the player's
        // rating (a pow); a date still ahead takes the contract's morale down by 20 and the club's review (0x1008fa40).
        const auto reputation = fp.fsub(Daily::bits(std::uint32_t(half(club + club_row::reputation)) ^ 0x80000000u), cn(8));
        const auto rating = half(rec + player_at::rating) < 1 ? 1 : half(rec + player_at::rating);
        const auto ratio = fp.fdiv(reputation, int_double(rating));
        c.set_f(1, ratio);
        c.set_f(2, cn(0x120));
        k.sync();
        invoke(c, 0x10780fc0, 0x10129aec);
        d.reload_toc();
        auto power = c.f(1);
        cmp(power, cn(0x120));
        if (!(power < cn(0x120))) power = cn(0x120);
        const auto id = std::int32_t(c.u32(p + person_at::id));
        const auto fma = fp.multiply_add(0x10129b40, cn(0x180), power, cn(0xe0));
        cmp(fma, cn(0x188));
        const auto remainder = fp.fsub(Daily::bits(std::uint32_t(id % 33) ^ 0x80000000u), cn(8));
        const auto limit = fma < cn(0x188) ? fp.multiply_add(0x10129b70, cn(0x180), power, cn(0xe0)) : cn(0x188);
        const auto span = std::int16_t(truncated(fp.fadd(remainder, limit)));
        const auto result = c.sp() + 0x74;
        call(0x10717890, 0x10129b94, {result, c.u32(club + club_row::captain) + 0x4c, std::uint32_t(std::int32_t(span))});
        // The original copies five date bytes to a temporary, then copies it by words.
        // CLUB_RECORDS (0x10011bd0) later archives the three trailing bytes from sp+0x50.
        c.put8(d.local(0xa0), c.u8(result + 4));
        c.put32(d.local(0x50), c.u32(d.local(0xa0)));
        // The date the callee wrote (day, year, byte), against the game date: later than it stops the review.
        const auto day = half(result);
        const auto year = c.u16(result + 2);
        const auto date = k[reg::game_date];
        bool later;
        if (year > c.u16(date + date_layout::year)) later = true;
        else if (year < c.u16(date + date_layout::year)) later = false;
        else {
            const auto x = day ^ half(date + date_layout::day);
            later = (std::uint32_t((x >> 1) - (x & day)) >> 31) != 0;
        }
        if (later) return review_done;
        morale(-0x14);
        if (flag_byte(0x1014c2e0, 0x10129c78, {club, 0, 1, 0, 0}) != 0) call(0x1008fa40, 0x10129c8c, {c.u32(k[reg::contract_manager]), ctr});
        return review_done;
    }
    // A job-11 person on a kind-7 contract with neither of flags 0x10 and 4: once in twenty days, an old enough player whose record
    // allows it loses 50 morale and flag 0x10, and may take a further step.
    if (flag_byte(0x100d3150, 0x10129c9c, {p, 0}) == 0 && job == 0xb && (c.u8(ctr + contract_at::kind) & 0xf) == 7 &&
        (c.u32(ctr + contract_at::flags) & flag::sixteen) == 0 && (c.u32(ctr + contract_at::flags) & flag::four) == 0 &&
        d.sample(0x10129cf8) % 20 == 0 && c.u32(p + person_at::player) != 0 && age() > 0x15) {
        const auto record = c.u32(p + person_at::player);
        if (c.u8(record + player_at::kind) != 0x14 || age() > sext8(std::uint32_t(std::int32_t(c.u32(p + person_at::id)) % 4 + 0x18))) {
            morale(-0x32);
            call(0x1037fa80, 0x10129dec, {ctr, flag::sixteen, 0});
            if (c.u32(p + person_at::player) != 0 && half(c.u32(p + person_at::player) + player_at::rating) > 0x1482 && byte(p + person_at::temperament) > 5 &&
                byte(p + person_at::professionalism) < 0xf && byte(p + person_at::loyalty) < 0xf && byte(p + person_at::ambition) < 10 &&
                d.sample(0x10129e68) % 4 != 0) {
                if (d.sample(0x10129eb8) % 10 != 0) call(0x100d9b80, 0x10129f04, {p, c.u32(club + club_row::captain), 1});
                else call(0x100da320, 0x10129f18, {p, club, 1});
            }
            return review_done;
        }
    }
    return long_service();
}

// 0x10129f1c..0x1012a3a0: the long-service review (flag 1 not yet set, then set) and the wish to leave (flag 2).
std::uint32_t Day::long_service() {
    const auto sign_on = [&](std::int32_t& days) {
        if (c.u32(p + person_at::link) != 0 && c.u8(p + person_at::service) != 0 && c.u8(p + person_at::kind) == 0xb && half(club + club_row::reputation) < 0x157c)
            days += c.u8(p + person_at::service) * 10 + 0xc8;
    };
    if ((c.u32(ctr + contract_at::flags) & flag::one) == 0) {
        const auto n = byte(rec + player_at::mark) * 10 + (byte(ctr + contract_at::morale) - 100);
        if ((n < 0x19 || (c.u32(p + person_at::link) != 0 && c.u8(p + person_at::kind) == 0xb)) && d.sample(0x10129f84) % 50 == 0) {
            auto days = days_since_signing();
            if (days >= 0x78) sign_on(days);
            if (days < 0xfa) return review_done;
            k[13] = std::uint32_t(offer_after(days));
            if (std::int32_t(k[13]) > 0x2328) k[13] = 0x2328;
            if (std::int32_t(k[13]) <= half(club + club_row::reputation)) return review_done;
            if (std::int32_t(k[13]) <= sext16(call(0x100d5de0, 0x1012a0b4, {club, p}))) return review_done;
            if (age() >= 0x1f) return review_done;
            morale(-0x32);
            call(0x1037fa80, 0x1012a12c, {ctr, flag::one, 0});
            call(0x1037f7d0, 0x1012a138, {ctr, flag::two});
            return review_done;
        }
    }
    if ((c.u32(ctr + contract_at::flags) & flag::one) != 0 && (d.sample(0x1012a168) % 50 == 0 || age() > 0x1f)) {
        auto days = days_since_signing();
        sign_on(days);
        k[13] = std::uint32_t(offer_after(days));
        if (age() > 0x1f) k[13] -= std::uint32_t((age() - 0x1f) * 0x96);
        k[15] = std::uint32_t(d.sample(0x1012a2b8) % 400);
        const auto asking = sext16(call(0x100d5de0, 0x1012a2fc, {club, p}));
        if (std::int32_t(k[13] + k[15]) + 0xc8 >= asking) return review_done;
        morale(0x32);
        call(0x1037f7d0, 0x1012a368, {ctr, flag::one});
        return review_done;
    }
    if ((c.u32(ctr + contract_at::flags) & flag::two) == 0) return to_s6;
    if (std::int32_t(call(0x10718130, 0x1012a388, {k[reg::game_date], c.u32(ctr + contract_at::since_day), c.u32(ctr + contract_at::until)})) >= 0x3c)
        return to_s6;
    call(0x1037f7d0, 0x1012a39c, {ctr, flag::two});
    return review_done;
}
}

std::uint32_t run_s5(Daily& d, std::uint32_t entry) {
    Day day(d);
    if (entry == 0x10127a1c && day.opening()) {
        day.ratings();
        day.events();
    }
    return day.tail();
}
}
