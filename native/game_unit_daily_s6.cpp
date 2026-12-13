// GAME.CPP block `daily`, section `s6` (0x1012a3a0..0x1012d948, 3,434 instructions): the day of a person's contract mood. A person with a
// contract at a club has a mood (contract +0x4c, a signed byte held to -100..100) and a set of demands (the word at +0x50, one bit each);
// the section reads the day's circumstances and moves the mood, raises demands and drops them.
//   0x1012a3a0..0x1012cb38 one decision tree: the contract's date tests, then the answer of 0x1037e3e0 (the standing) picks one of three
//                          checks (renewal, dismissal and the like), or the grievance (0x1012b1b8) and the rest of the unhappy people (0x1012baa0,
//                          0x1012bc..); every leaf ends at 0x1012cb38. The section's second entry 0x1012cb38 comes from s4 and s5.
//   0x1012cb38..0x1012d948 the demands: bits 0x10 and 4 dropped, the club's and the nation's, the favourites, the two lists of people the
//                          person knows (bits 1 and 0x800). It ends at 0x1012d948 (s7), or at 0x1012faa4 (s7) for a person without a contract or a club.
// game_unit_daily.hpp has the registers and locals the sections share; .local/rewrites/game_unit/c330_notes.md the contracts.
//
// Registers (the call trace compares r13-r31 and f14-f31 at every call, so each is written where the original writes it): r13 the record
// 0x1036d240 answers (then a day count, a flag or a draw's result), r15 and r16 limits, results and counts, r18 the cell 0x10082f20's answer is
// kept in, r24 the contract manager's cell, r25 the game date, r26 and r31 the lists' index and counters, r27 the club, r28 the contract, r29 the
// player record, r30 the person; f24 the first power's result. Every call goes through the dispatcher at the original's return address (the
// other units' routines run as generated code on both sides of a check). Every draw limit here is a byte times a small constant, so the large arm
// of the original's draw (the second level 0x10119e90, ten sites) is unreachable: no limit leaves +-0xffff (bytes are -128..127; the largest is
// 25 * 128, and a squared byte, 16384).
// Stack: the dates 0x10717890 writes (sp+0x6c, sp+0x64) are read by it before it writes them (its stale-byte readers, kept by calling it with
// the routine's own stack pointer and in the original's order: DATE.CPP's stale reads at 0x1012a3bc and 0x1012a444), the two lists
// 0x100db060 fills (sp+0x17c and sp+0xb4, their counts at sp+0x39 and sp+0x38), and the club byte sp+0x3a / club-moved byte sp+0x29c the loop
// wrote. The archive later reads the padding of the date copy at sp+0x48.
#include "game_unit_daily.hpp"
#include "game_unit.hpp"

namespace cm::aot::game_unit::daily {

namespace {
// The contract (r28).
namespace contract_at {
inline constexpr std::uint32_t club_index = 0x04 /* word: the club's row */, joined = 0x28 /* date: day halfword +0, year halfword +2, word +4 */,
                               joined_year = 0x2a, expires = 0x30 /* date: day halfword +0, year halfword +2 */, expires_year = 0x32,
                               kind = 0x38 /* signed byte: >> 2 is the kind */, rating = 0x44 /* signed byte */, byte_46 = 0x46,
                               mood = 0x4c /* signed byte, held to -100..100 */, demands = 0x50 /* word: one bit per demand */, flags = 0x60 /* low nibble */;
}
// The record 0x1036d240 answers (r13).
namespace offer_at { inline constexpr std::uint32_t bytes = 0x28 /* bits 3-6: a count */, id = 0x10 /* word */; }
// The person (r30), with the character bytes' names develop uses.
namespace person_at {
inline constexpr std::uint32_t id = 0x00, nation = 0x0c, player = 0x14, others = 0x18 /* pointer: words +0x28, +0x2c, +0x30 are ids */,
                               day = 0x4c /* date: day halfword +0, year halfword +2 (+0x4e) */, age = 0x5c /* halfword, its low byte is the age */,
                               job = 0x62, temperament = 0x63, drive = 0x65, bearing = 0x66, ambition = 0x67, loyalty = 0x68, professionalism = 0x69;
}
namespace player_at { inline constexpr std::uint32_t reputation = 0x0a, current = 0x0c, kind = 0x0f; }
namespace club_at { inline constexpr std::uint32_t id = 0, banner = 0x14, nation = 0x2c, group = 0x90, strength = 0x1ec /* halfword */; }
namespace s6_toc {
inline constexpr std::int32_t
    date_now = -0x7a9c,      // the date 0x10717890 adds days to
    injuries = -0x7ba0,      // cell: the injury manager
    world = -0x7b40,         // cell: the object 0x103f43b0 and its neighbours query (+0x988 the pool 0x1036d240 reads)
    day_offset = -0x7450,    // cell: a word added to the id before the power's remainder
    club_marks = -0x7984,    // cell: the table of 8-byte entries by club id (+0 a word, +4 a signed byte)
    relations = -0x7b94;     // cell: the object 0x106a40a0, 0x10658480 and 0x10649fb0 work on
}
namespace demand {
inline constexpr std::uint32_t knows = 1, rejected = 2, quiet = 4, slow = 8, sulking = 0x10, newcomer = 0x40, rival = 0x100, loan = 0x200, nation_row = 0x800, home = 0x20000;
}

// The signed byte `>> 2` the kinds (+0x38) are read as.
std::int32_t kind_of(std::uint32_t byte) { return sext8(byte) >> 2; }

class Body {
public:
    explicit Body(Daily& day) : d(day), c(day.c), k(day.k), fp(day.fp), person(k[reg::person]), club(k[reg::club]), contract(k[reg::contract]),
                                player(k[reg::player]), date(k[reg::game_date]), manager(k[reg::contract_manager]) {}
    void head();
    // The demands (0x1012cb38..0x1012d948). Returns the exit.
    std::uint32_t tail();

private:
    Daily& d;
    Cpu& c;
    Kept& k;
    Fpu& fp;
    const std::uint32_t person, club, contract, player, date, manager;

    std::int32_t s8(std::uint32_t at) const { return sext8(c.u8(at)); }
    std::int32_t s16(std::uint32_t at) const { return sext16(c.u16(at)); }
    std::int32_t mood() const { return s8(contract + contract_at::mood); }
    std::uint32_t demands() const { return c.u32(contract + contract_at::demands); }
    std::int32_t id() const { return c.i32(person + person_at::id); }
    std::int32_t trait(std::uint32_t at) const { return s8(person + at); }
    std::int32_t age() const { return sext8(c.u16(person + person_at::age)); }
    std::uint32_t world() const { return c.u32(c.toc(s6_toc::world)); }
    std::uint32_t clubs() const { return c.u32(k[reg::clubs]); }
    std::uint32_t club_of_contract() const { return clubs() + c.u32(contract + contract_at::club_index) * club_row::size; }

    std::uint32_t call(std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> arguments) { return d.owner(entry, back, arguments); }
    // A callee whose byte answer the original tests with `extsb.`.
    bool says(std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> arguments) { return sext8(call(entry, back, arguments)) != 0; }
    // The contract's mood moved by a signed byte and held to -100..100.
    void bump(std::int32_t change) {
        const auto value = mood() + change;
        if (value > 100) c.put8(contract + contract_at::mood, 100);
        else if (value < -100) c.put8(contract + contract_at::mood, 0x9c);
        else c.put8(contract + contract_at::mood, c.u8(contract + contract_at::mood) + std::uint32_t(change));
    }
    void raise(std::uint32_t bit, std::uint32_t back) { call(0x1037fa80, back, {contract, bit, 0}); }
    void drop(std::uint32_t bit, std::uint32_t back) { call(0x1037f7d0, back, {contract, bit}); }
    // Without a demand yet the contract raises the rejection; with demands the mood falls by 5.
    void sulk(std::uint32_t back) { if (demands() == 0) raise(demand::rejected, back); else bump(-5); }
    std::int32_t days_between(std::uint32_t first, std::uint32_t first_word, std::uint32_t second_word, std::uint32_t back) {
        return std::int32_t(call(0x10718130, back, {first, first_word, second_word}));
    }
    // The days from the contract's joined date to the game date, and from the game date to the contract's expiry.
    std::int32_t since_joined(std::uint32_t back) { return days_between(date, c.u32(contract + contract_at::joined), c.u32(contract + contract_at::joined + 4), back); }
    std::int32_t until_expiry(std::uint32_t back) { return days_between(contract + contract_at::expires, c.u32(date), c.u32(date + 4), back); }
    // 0x10080d30(manager, person, cn(3), 0, 0, -1) with r10 the flag; its f1 is the double the original loads.
    bool checks_offer(bool matches_id, std::uint32_t back) {
        c.set_f(1, d.cn(3));
        c.set(10, matches_id);
        return says(0x10080d30, back, {c.u32(manager), person, 0, 0, 0xffffffffu});
    }
    // r13 is the record 0x1036d240 answered: whether its id is the person's.
    bool offer_is_mine() { return id() == c.i32(k[13] + offer_at::id); }
    std::int32_t offer_count() { return std::int32_t(c.u8(k[13] + offer_at::bytes) >> 3 & 0xf); }

    // The two draws below 2000 and 1000 of 0x1012b3b8 and 0x1012b480 leave r7 the high word of the compiler's reciprocal product and r8 the sum.
    void leave_draw_registers(std::int32_t sum) {
        c.set({{7, std::uint32_t((std::int64_t(0x10624dd3) * sum) >> 32)}, {8, std::uint32_t(sum)}});
    }
    std::int32_t pick(std::uint32_t refill_back, std::int32_t modulus) { return d.sample(refill_back) % modulus; }
    double single_from(std::int32_t value) { return fp.fsubs(Daily::bits(std::uint32_t(value) ^ 0x80000000u), d.cn(1)); }
    // `if (r15 == 0) r13 = 0 else r13 = a draw below r15`, as the original keeps them (a draw only for a limit that is not 0).
    std::uint32_t club_of(std::uint32_t who, std::uint32_t back, unsigned flag);
    void draw_into_13(std::int32_t limit, std::uint32_t back) { k[13] = std::uint32_t(d.below(limit, back)); }

    double power(double base, double exponent, std::uint32_t back) {
        c.set_f(1, base);
        c.set_f(2, exponent);
        d.owner(0x10780fc0, back);
        d.reload_toc();
        return c.f(1);
    }
    void verdict_1();
    void verdict_1_other();
    void verdict_3();
    void grievance();
    void unhappy();
    void tantrum();
    void relatives();
};

void Body::head() {
    const auto drive = trait(person_at::drive);
    // The dates the contract rules compare with today: one the drive moves on from the shared date, one from the joined date.
    d.owner(0x10717890, 0x1012a3c0, {d.local(0x6c), c.toc(s6_toc::date_now), std::uint32_t(std::int32_t(std::int16_t(drive * 2 + 5)))});
    // Keep the second word of the date copy, including the padding that
    // CLUB_RECORDS (0x10011bd0) later writes to the archive on ref-week.
    c.put32(d.local(0x48), c.u32(d.local(0x70)));
    if (!date_before(c, d.local(0x6c), date)) return grievance();
    d.owner(0x10717890, 0x1012a448, {d.local(0x64), contract + contract_at::joined, std::uint32_t(std::int32_t(std::int16_t(drive * 0x14 + 0xfa)))});
    if (!date_before(c, d.local(0x64), date)) return grievance();
    if (demands() & demand::knows) return grievance();
    if (says(0x100d3150, 0x1012a4c8, {person, 0})) return grievance();
    if ((c.u8(contract + contract_at::flags) & 0xf) == 7) return grievance();
    if (pick(0x1012a500, 50) != 0) return grievance();
    const auto injuries = c.toc(s6_toc::injuries);
    if (c.u32(injuries) != 0) {
        if (call(0x1018c340, 0x1012a55c, {c.u32(injuries), person}) != 0) {
            const auto record = call(0x1018c340, 0x1012a574, {c.u32(injuries), person});
            if (s16(record + 0x34) > 0x3c) return grievance();
        }
    }
    if (says(0x103f43b0, 0x1012a594, {world(), person, 0})) return grievance();
    if (says(0x103e6470, 0x1012a5ac, {world(), person})) return grievance();
    k[13] = call(0x1036d240, 0x1012a5d4, {c.u32(world() + 0x988), club, person, 0, 0});
    switch (sext8(call(0x1037e3e0, 0x1012a5e8, {contract, person}))) {
    case 1: return verdict_1();
    case 2:
        if (demands() & demand::rejected) { bump(10); drop(demand::rejected, 0x1012b1b4); }
        return;
    case 3: return verdict_3();
    default: return;
    }
}

// The standing is 1 (0x1012a610): with an offer and no rejection yet the contract may sour; otherwise it may rebuild.
void Body::verdict_1() {
    if (k[13] == 0 || (demands() & demand::rejected)) return verdict_1_other();
    if (since_joined(0x1012a634) < trait(person_at::drive) * 10 + 0xfa) return;
    if (until_expiry(0x1012a65c) > 0xb4 && sext8(call(0x1007c140, 0x1012a674, {c.u32(manager), person, contract})) == 7) return bump(-5);
    const auto kind = c.u8(player + player_at::kind);
    if (kind == 0x14 ? age() > 0x22 : age() > 0x1f) {
        if (mood() > sext8(0u - std::uint32_t(trait(person_at::drive) + trait(person_at::ambition))) && until_expiry(0x1012a744) > trait(person_at::drive) * 5 + 0x96) return;
    }
    if (age() < 0x15 && s8(contract + contract_at::rating) < sext8(std::uint32_t(trait(person_at::drive) * 2 + 0xf)) &&
        until_expiry(0x1012a7a0) > 0xfa - trait(person_at::drive) * 10) return;
    if (says(0x1014c2e0, 0x1012a7dc, {club_of_contract(), 0, 1, 0, 0})) return sulk(0x1012a964);
    const auto count = offer_count();
    if (count == 1) {
        if (checks_offer(offer_is_mine(), 0x1012a838)) return;
    } else if (count < 1 || count >= 7) {
        return;
    } else if (checks_offer(false, 0x1012a8d0)) {
        return;
    }
    sulk(count == 1 ? 0x1012a85c : 0x1012a8f4);
}

// The standing is 1 with no offer, or a rejection already: the contract may be renewed on a good day.
void Body::verdict_1_other() {
    if (k[13] == 0) return;
    if (!says(0x1014c2e0, 0x1012a9e4, {club_of_contract(), 0, 1, 0, 0}) && (id() + s16(date)) % 45 == 0) {
        const auto count = offer_count();
        if (count >= 4 ? count < 7 && checks_offer(false, 0x1012aaf4) : count >= 1 && checks_offer(offer_is_mine(), 0x1012aa7c)) bump(15);
    }
    if ((id() & 7) == 0 && demands() == 2 && call(0x1007f720, 0x1012ab70, {c.u32(manager), std::uint32_t(id()), c.u32(contract + contract_at::club_index)}) == 0) {
        call(0x10090310, 0x1012ab84, {c.u32(manager), contract});
        if (s16(player + player_at::reputation) > 0x1482 && trait(person_at::temperament) > 5 && trait(person_at::professionalism) < 0xf &&
            trait(person_at::loyalty) < 0xf && trait(person_at::ambition) < 0xa && pick(0x1012abf0, 14) == 0) {
            if (pick(0x1012ac50, 10) == 0) call(0x100da320, 0x1012acb0, {person, club, 1});
            else call(0x100d9b80, 0x1012ac9c, {person, c.u32(club + club_at::group), 1});
        }
    }
    bump(-10);
}

// The standing is 3 (0x1012ad00).
void Body::verdict_3() {
    if (k[13] == 0 || (demands() & demand::rejected)) {
        if (k[13] == 0) return;
        if (((id() + s16(date)) & 7) != 0 || demands() != 2) return;
        if (call(0x1007f720, 0x1012b00c, {c.u32(manager), std::uint32_t(id()), c.u32(contract + contract_at::club_index)}) != 0) return;
        call(0x10090310, 0x1012b020, {c.u32(manager), contract});
        if (!(s16(player + player_at::reputation) > 0x1482 && trait(person_at::temperament) > 5 && trait(person_at::professionalism) < 0xa &&
              trait(person_at::loyalty) < 0xf && trait(person_at::ambition) < 0xa && pick(0x1012b08c, 14) == 0)) return;
        if (pick(0x1012b0ec, 10) == 0) call(0x100da320, 0x1012b14c, {person, club, 1});
        else call(0x100d9b80, 0x1012b138, {person, c.u32(club + club_at::group), 1});
        return;
    }
    if (since_joined(0x1012ad24) < trait(person_at::drive) * 10 + 0xfa) return;
    if (mood() >= -0x19) return;
    if (until_expiry(0x1012ad5c) >= 0x235) return;
    if (trait(person_at::temperament) <= 0xa || trait(person_at::drive) >= 0xa || s8(contract + contract_at::rating) <= 0x4b) return;
    const auto score = std::int16_t(std::uint32_t(s16(player + player_at::current) + trait(person_at::temperament) * 0x19 + trait(person_at::bearing) * 10 -
                                                  trait(person_at::drive) * 0x32));
    if (score <= 0x1964) return;
    if (says(0x1014c2e0, 0x1012adf8, {club_of_contract(), 0, 1, 0, 0})) return sulk(0x1012af80);
    const auto count = offer_count();
    if (count == 1) {
        if (checks_offer(offer_is_mine(), 0x1012ae54)) return;
    } else if (count < 1 || count >= 4) {
        return;
    } else if (checks_offer(false, 0x1012aeec)) {
        return;
    }
    sulk(count == 1 ? 0x1012ae78 : 0x1012af10);
}

// The grievance (0x1012b1b8): a contract of kind 1 with no offer elsewhere and a long wait lowers the mood by the days waited when a draw
// below 100 stays under them; otherwise the unhappy checks (0x1012b344).
void Body::grievance() {
    if (kind_of(c.u8(contract + contract_at::kind)) == 1 && call(0x10083110, 0x1012b1dc, {c.u32(manager), person}) == 0 &&
        call(0x103eaea0, 0x1012b1fc, {world(), person, 0, 0}) == 0 && call(0x103eb020, 0x1012b218, {world(), person, 0}) == 0 &&
        !says(0x103e6470, 0x1012b230, {world(), person})) {
        k[13] = (std::uint32_t(c.u16(date + 2)) - c.u16(contract + contract_at::expires_year)) * 0x16d + std::uint32_t(s16(date) - s16(contract + contract_at::expires));
        if (std::int32_t(k[13]) <= pick(0x1012b280, 100)) return;
        if (!(demands() & demand::rejected)) raise(demand::rejected, 0x1012b2dc);
        bump(sext8(0u - k[13]));
        return;
    }
    unhappy();
}

// 0x1012b344: a young unhappy person with a rival may leave; the days since the person's and the contract's dates, the two powers and
// the club's marks make the score the days must beat.
void Body::unhappy() {
    if ((demands() & demand::rival) || trait(person_at::drive) >= 0x11 || age() <= 0x19 ||
        (age() >= 0x20 && c.u32(club + club_at::nation) == c.u32(person + person_at::nation)) || says(0x103e6470, 0x1012b3a0, {world(), person}) ||
        s16(player + player_at::current) <= 0x109a)
        return tantrum();
    {
        const auto sum = d.sample(0x1012b3d8);
        leave_draw_registers(sum);
        const auto rest = sum % 2000;
        const auto strength = d.from_signed(s16(club + club_at::strength));
        const auto bound = fp.multiply_add(0x1012b474, d.cn(0x1d), strength, d.from_signed(rest));
        const auto rating = d.from_signed(s16(player + player_at::reputation));
        fp.fcmp(0, rating, bound);
        if (!(rating > bound)) return tantrum();
    }
    {
        const auto sum = d.sample(0x1012b4a0);
        leave_draw_registers(sum);
        const auto rest = sum % 1000;
        const auto strength = d.from_signed(s16(club + club_at::strength));
        const auto bound = fp.multiply_add(0x1012b53c, d.cn(0xf), strength, d.from_signed(rest));
        const auto current = d.from_signed(s16(player + player_at::current));
        fp.fcmp(0, current, bound);
        if (!(current > bound)) return tantrum();
    }
    if (pick(0x1012b568, 50) != 0) return tantrum();
    const auto year = std::uint32_t(c.u16(date + 2));
    k[13] = (year - c.u16(person + person_at::day + 2)) * 0x16d + std::uint32_t(s16(date) - s16(person + person_at::day));
    k[15] = (year - c.u16(contract + contract_at::joined_year)) * 0x16d + std::uint32_t(s16(date) - s16(contract + contract_at::joined));
    if (std::int32_t(k[15]) < pick(0x1012b618, 150) + 0xfa) k[13] = k[15];
    k[15] = (std::uint32_t(c.u16(contract + contract_at::expires_year)) - year) * 0x16d + std::uint32_t(s16(contract + contract_at::expires) - s16(date));
    // The day arithmetic leaves its operands in r6-r9 (r9 the expiry day, r8 today's day, r7 the year difference), which 0x100cab10 does not touch and the
    // later callees leave alone until the exit: s7's calls read r7-r10 as leftovers.
    c.set({{6, std::uint32_t(s16(date))}, {7, std::uint32_t(c.u16(contract + contract_at::expires_year)) - year}, {8, std::uint32_t(s16(date))},
           {9, std::uint32_t(s16(contract + contract_at::expires))}});
    if (says(0x100cab10, 0x1012b69c, {person, c.u32(club + club_at::nation), 1}) && std::int32_t(k[15]) < 300) k[13] = k[15] + k[13] + 0x190;
    else if (std::int32_t(k[15]) > 600) k[13] -= (k[15] - 600) * 10;
    // Two powers of the day (the id and a game counter modulo 26 and 31), the player's rating and the drive give the score r16.
    const auto seed = std::int32_t(std::uint32_t(id()) + c.u32(c.toc(s6_toc::day_offset)));
    const auto first = power(d.from_signed(seed % 26), d.cn(0xe), 0x1012b720);
    c.set_f(24, first);
    const auto second = power(d.from_signed(seed % 31), d.cn(0xe), 0x1012b780);
    const auto rating = d.from_signed(s16(player + player_at::reputation));
    auto score = fp.fsub(d.from_signed(trait(person_at::drive) * 0x96 + 0x898), fp.fdiv(rating, d.cn(0x32)));
    score = fp.fsub(fp.fadd(score, second), first);
    k[16] = std::uint32_t(d.truncated(score));
    if (says(0x100da0b0, 0x1012b7fc, {person, club})) {
        k[16] = std::uint32_t(d.truncated(fp.fmul(d.from_signed(std::int32_t(k[16])), fp.fadd(d.cn(0x14), fp.fdiv(single_from(id() % 6), d.cn(0x33))))));
        if (std::int32_t(k[15]) > 300)
            k[16] = std::uint32_t(d.truncated(fp.fmul(d.from_signed(std::int32_t(k[16])), fp.fadd(d.cn(0x14), fp.fdiv(single_from(id() % 7), d.cn(0x33))))));
    }
    const auto marks = c.u32(c.toc(s6_toc::club_marks)) + c.u32(club + club_at::id) * 8;
    if (sext8(c.u8(marks + 4)) >= 0) k[16] += std::uint32_t((trait(person_at::drive) + 0x1e) * (sext8(c.u8(marks + 4)) + 1));
    if (c.u32(marks) != 0xffffffffu || c.u32(club + club_at::banner) != 0xffffffffu) k[16] += std::uint32_t((trait(person_at::drive) + 10) * 0x32);
    if (says(0x100cab10, 0x1012b9a4, {person, c.u32(club + club_at::nation), 1}))
        k[16] = std::uint32_t(d.truncated(fp.fmul(d.from_signed(std::int32_t(k[16])), fp.fsub(d.cn(0x34), fp.fdiv(single_from((id() + c.i32(club + club_at::id)) % 11), d.cn(10))))));
    if (std::int32_t(k[13]) <= 0x2bc || std::int32_t(k[13]) < std::int32_t(k[16])) return;
    bump(-0x14);
    raise(demand::rival, 0x1012ba9c);
}

// 0x1012baa0: the club's people. One day in fifty a person whose ambition draw comes out 0 gains or loses mood with the club's friends and
// the club's group, and the person's other ids (+0x18) at the club.
void Body::tantrum() {
    if (club == 0) return;
    if (pick(0x1012bac8, 50) != 0) return;
    k[15] = std::uint32_t(trait(person_at::ambition) * trait(person_at::ambition));
    draw_into_13(std::int32_t(k[15]), 0x1012bb44);
    if (k[13] != 0) return;
    k[13] = 0;
    if (says(0x100da0b0, 0x1012bc98, {person, club})) {
        bump(sext8(std::uint32_t(pick(0x1012bcc0, 100))));
    } else if (says(0x100da050, 0x1012bd5c, {person, club})) {
        bump(sext8(0u - std::uint32_t(pick(0x1012bd84, 100))));
        if (mood() < -0x32) raise(demand::newcomer, 0x1012be34);
        k[13] = 1;
    }
    if (says(0x100d9520, 0x1012be44, {c.u32(club + club_at::group), person})) {
        bump(sext8(std::uint32_t(pick(0x1012be6c, 75))));
    } else if (says(0x100d9580, 0x1012bf08, {c.u32(club + club_at::group), person})) {
        bump(sext8(0u - std::uint32_t(pick(0x1012bf30, 75))));
        if (mood() < -0x32) raise(demand::slow, 0x1012bfe0);
        k[13] = 1;
    }
    k[15] = call(0x100d9f10, 0x1012bff0, {person, club});
    if (sext8(k[15]) != 0) {
        draw_into_13(sext8(k[15]) * -0x19, 0x1012c034);
        bump(sext8(k[13]));
        k[13] = 1;
        relatives();
    }
    k[16] = call(0x100d9fb0, 0x1012c908, {person, club});
    if (sext8(k[16]) != 0) {
        k[15] = std::uint32_t(d.below(sext8(k[16]) * 0x19, 0x1012c94c));
        bump(sext8(k[15]));
    }
    if (sext8(k[13]) == 0) {
        drop(demand::newcomer, 0x1012cb2c);
        drop(demand::slow, 0x1012cb38);
    }
}

// The three ids the person has at +0x18 (+0x28, +0x2c, +0x30): each whose contract is at this club and who is a friend lifts the mood by a draw
// below the drive plus ten (0x1012c200..0x1012c8fc); a mood above 50 stops the pass counting as unsettled.
void Body::relatives() {
    for (unsigned n = 0; n < 3; ++n) {
        const auto field = 0x28 + 4 * n, shift = 0x244 * n;
        if (c.u32(person + person_at::others) == 0) break;
        const auto other = c.u32(c.u32(person + person_at::others) + field);
        if (other == 0) continue;
        const auto found = call(0x10082f20, 0x1012c230 + shift, {c.u32(manager), other});
        c.put32(k[18], found);
        const auto row = found == 0 ? 0 : clubs() + c.u32(c.u32(k[18]) + 4) * club_row::size;
        if (row != club || !says(0x100d3150, 0x1012c270 + shift, {other, club})) continue;
        k[16] = std::uint32_t(trait(person_at::drive) + 10);
        k[15] = std::uint32_t(d.below(std::int32_t(k[16]), 0x1012c2b0 + shift));
        bump(sext8(k[15]));
        if (mood() > 0x32) k[13] = 0;
    }
    if (mood() < -0x32) raise(demand::newcomer, 0x1012c8fc);
}

// The club row of the person `who` has a contract at (0 for none, and for a contract of kind 5): 0x10082f20's answer is kept in the cell r18
// holds; `flag` is the register the original keeps the test in (0 or 1 at the end).
std::uint32_t Body::club_of(std::uint32_t who, std::uint32_t back, unsigned flag) {
    k[flag] = 0;
    const auto found = call(0x10082f20, back, {c.u32(manager), who});
    c.put32(k[18], found);
    if (found != 0 && kind_of(c.u8(found + contract_at::kind)) != 5) k[flag] = 1;
    return k[flag] != 0 ? clubs() + c.u32(found + contract_at::club_index) * club_row::size : 0;
}

std::uint32_t Body::tail() {
    if (contract == 0 || club == 0) return 0x1012faa4;
    // The sulking and quiet demands end for a person who has settled: a steady character, a long contract.
    const auto steady = [&](std::uint32_t bit, std::uint32_t first, std::uint32_t second, std::uint32_t third) {
        if (!(demands() & bit) || sext8(c.u8(d.local(local::club_byte))) != 0) return;
        if (trait(person_at::temperament) > 0xf && trait(person_at::professionalism) < 6 && s8(contract + contract_at::byte_46) > 3) drop(bit, first);
        else if (trait(person_at::temperament) > 10 && trait(person_at::professionalism) < 10 && s8(contract + contract_at::byte_46) > 2) drop(bit, second);
        else if (s8(contract + contract_at::byte_46) > 1) drop(bit, third);
    };
    steady(demand::sulking, 0x1012cb9c, 0x1012cbdc, 0x1012cbfc);
    steady(demand::quiet, 0x1012cc50, 0x1012cc90, 0x1012ccb0);
    if (contract != 0 && (demands() & demand::sulking) && !says(0x100d3150, 0x1012ccd0, {person, 0}) && !says(0x103f43b0, 0x1012ccec, {world(), person, 0}) &&
        mood() < -0x19 && s8(contract + contract_at::byte_46) < 2 && trait(person_at::bearing) < 6) {
        k[15] = std::uint32_t(trait(person_at::ambition) + 5);
        draw_into_13(std::int32_t(k[15]), 0x1012cd5c);
        if (k[13] == 0 && c.u32(person + person_at::player) != 0 && s16(c.u32(person + person_at::player) + player_at::reputation) > 0x109a &&
            id() + s16(date) % 7 == 0) {
            call(0x106a40a0, 0x1012cf04, {c.u32(c.toc(s6_toc::relations)), person, 0});
            call(0x1037f8a0, 0x1012cf10, {contract, demand::loan});
        }
    }
    if (demands() & demand::home) {
        if (sext8(c.u8(c.u32(person + person_at::nation) + 0x117)) == sext8(c.u8(c.u32(club + club_at::nation) + 0x117))) {
            drop(demand::home, 0x1012cf4c);
        } else if (c.u8(person + person_at::job) == 0xb && !says(0x103f43b0, 0x1012cf70, {world(), person, 0}) && sext8(c.u8(d.local(local::club_moved))) == 0 &&
                   s16(player + player_at::reputation) > 0x109a && (id() + s16(date)) % 12 == 4 && trait(person_at::ambition) < pick(0x1012cfe8, 5) + 5 &&
                   trait(person_at::drive) < pick(0x1012d054, 5) + 5) {
            const auto relations = [&] { return c.u32(c.toc(s6_toc::relations)); };
            bool arrange = false;
            if (says(0x10658480, 0x1012d0b0, {relations(), person})) {
                k[15] = std::uint32_t(trait(person_at::ambition));
                draw_into_13(std::int32_t(k[15]), 0x1012d0ec);
                arrange = std::int32_t(k[13]) < pick(0x1012d248, 6);
            }
            if (!arrange) {
                k[15] = std::uint32_t(trait(person_at::ambition) + 5);
                draw_into_13(std::int32_t(k[15]), 0x1012d2bc);
                arrange = k[13] == 0;
            }
            if (arrange) call(0x10649fb0, 0x1012d420, {relations(), person, club, 1, 0, 0});
        }
    }
    if (call(0x1037fa70, 0x1012d428, {contract}) & 1) {
        k[13] = 0;
        call(0x100db060, 0x1012d444, {person, d.local(0x17c), d.local(0x39)});
        if (sext8(c.u8(d.local(0x39))) == 0) {
            call(0x1037fa50, 0x1012d790, {contract, 1});
        } else {
            k[16] = 0;
            k[31] = std::uint32_t(sext8(0x19u - c.u8(person + person_at::ambition) + c.u8(person + person_at::professionalism)));
            for (; sext8(k[16]) < sext8(c.u8(d.local(0x39))); ++k[16]) {
                const auto other = c.u32(d.local(0x17c) + std::uint32_t(sext8(k[16])) * 4);
                if (other == 0) continue;
                k[15] = club_of(person, 0x1012d494, 15);
                const auto theirs = club_of(other, 0x1012d500, 26);
                if (theirs == k[15]) { k[13] = 1; break; }
            }
            if (sext8(k[13]) == 0) {
                call(0x1037fa50, 0x1012d590, {contract, 1});
            } else {
                if (sext8(k[31]) == 0) k[13] = 0;
                else k[13] = std::uint32_t(d.below(sext8(k[31]), 0x1012d5c4));
                if (k[13] != 0) bump(-5);
                else call(0x1037fa50, 0x1012d730, {contract, 1});
            }
        }
    }
    if (!(demands() & demand::nation_row)) return 0x1012d948;
    k[31] = 0;
    call(0x100db060, 0x1012d7b0, {person, d.local(0xb4), d.local(0x38)});
    if (sext8(c.u8(d.local(0x38))) == 0) {
        drop(demand::nation_row, 0x1012d948);
        return 0x1012d948;
    }
    for (k[26] = 0; sext8(k[26]) < sext8(c.u8(d.local(0x38))); ++k[26]) {
        const auto other = c.u32(d.local(0xb4) + std::uint32_t(sext8(k[26])) * 4);
        if (other == 0) continue;
        k[16] = club_of(person, 0x1012d7ec, 13);
        const auto theirs = club_of(other, 0x1012d858, 15);
        if (theirs == k[16]) { k[31] = 1; break; }
    }
    if (sext8(k[31]) == 0) drop(demand::nation_row, 0x1012d8e8);
    else bump(-5);
    return 0x1012d948;
}
}

std::uint32_t run_s6(Daily& d, std::uint32_t entry) {
    Body body(d);
    if (entry == 0x1012a3a0) body.head();
    return body.tail();
}
}
