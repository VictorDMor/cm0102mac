// GAME.CPP block `daily`, section `s2` (0x1011c598..0x10121b50, 5,486 instructions) of 0x1011c330: what one person's day does to the
// contract index row (the byte at +10 of the 100-byte row for the person's id) and to the running value r26 the next section reads.
//   A  0x1011c598  one day in 200 (and 1 in 5000 of those, against the injury manager's answer): a draw adds to the row's byte
//   B  0x1011c83c  a contract whose clause word has bit 0x100000 set: a draw below the person's bearing plus 5, and on 0 a draw below 5
//   C  0x1011ca3c  a contract's low nibble 5 or 6 for a person above 23: the club query 0x1014c2e0 turns it into 0 or 4
//   D  0x1011cac0  a row byte below 15: one day in 20, a draw below the person's ambition, and the statistics query
//   E  0x1011cd98  the row byte against the player's current ability scaled: at or above it the person leaves for 0x10122498
//   F  0x1011cde8  r26, the value the rest of the day works with, from the ability gap and the person's character bytes
//   G  0x1011d180  the carry (sp+0x294, a halfword the routine never initialises) and what is added to r26
//   H  0x1011d3e8  a young person with a rating below a threshold: the contract's level against the club's, one draw
//   I  0x1011d714  caps and scales r26; the contract's clause rolls: 26 blocks, one per bit of the clause word (the table below)
// Every block of the table has the same shape: the contract's signed byte +0x4c plus 200 is a draw's limit, the drawn value against
// a second draw below the block's modulus decides, and on success a third draw below 5 is added to the row's byte. The limits are
// bytes or halfwords, so the draws' large arm (the second level 0x10119e90) cannot run at them: only A's first draw has a word limit.
//
// Registers. The non-volatile ones the original changes are mirrored in k where it changes them: r13, r15, r16 (the draws' limits and
// results, as the listing assigns them: the blocks keep the contract's raw byte in r15 and the result in r16, the paired arms the
// other way round), r26 (the running value, a whole word). r7 and r8 are changed only by A's large arm (draw_word leaves them as the
// original does); f1 and f2 are set where the original's last write leaves them. Callees go through the dispatcher at the original's
// return addresses.
#include "game_unit_daily.hpp"
#include "game_unit.hpp"
#include "game_unit_pool.hpp"
#include <cstdint>
#include <stdexcept>

namespace cm::aot::game_unit::daily {

namespace {
constexpr std::uint32_t next_section = 0x10121b50, settled_arm = 0x10122498;

namespace s2_toc {
inline constexpr std::int32_t
    injuries = -0x7ba0,       // cell: the injury manager (0x10187650's first argument)
    statistics = -0x7b3c,     // cell: the statistics object (0x10303090's first argument)
    ban_manager = -0x7b40,    // cell: the object 0x103f43b0 queries (inferred from its use)
    singles = -0x54f8;        // the table of singles (the slot holds its address)
}
// The person record's bytes this section reads (the character bytes are develop's names).
namespace person_at {
inline constexpr std::uint32_t id = 0x00, same_word = 0x0c /* word: compared with the query answer's */, age = 0x5c /* halfword; its low byte, signed, is the age */,
                               form = 0x64, drive = 0x65, bearing = 0x66, ambition = 0x67;
}
namespace player_at {
inline constexpr std::uint32_t current = 0x04 /* signed halfword */, rating_a = 0x0a, rating_c = 0x0c, kind = 0x0f, attribute_11 = 0x11,
                               condition = 0x45 /* signed byte */;
}
namespace club_at { inline constexpr std::uint32_t record = 0x2c /* pointer: its byte +0x11f */, strength = 0x1ec /* signed halfword */; }
namespace contract_at {
inline constexpr std::uint32_t level = 0x46 /* signed byte */, value = 0x4c /* signed byte: the clause blocks' limit is this plus 200 */,
                               clauses = 0x50 /* word: one bit per clause block */, state = 0x60 /* low nibble: 0, 4, 5 or 6 */;
}
constexpr std::uint32_t row_size = 0x64, row_level = 0x0a;  // the contract index's row: the byte it is all about

struct Backs { std::uint32_t first, second, third; };
// One clause block: its bit of the contract's word, the modulus the second draw is taken below, the return addresses of its three
// refills (limit draw, modulus draw, bonus draw). A block with a paired arm (0x20 and 0x20000) takes it when the day's query answer
// names the person's own record: its limit then adds five times the person's drive (the paired arm's result is in r15, its limit in r16).
struct Clause {
    std::uint32_t bit;
    std::int32_t modulus;
    Backs plain;
    std::int32_t paired_modulus;
    Backs paired;
};
constexpr Clause clauses[] = {
    {0x2, 75, {0x1011dc40, 0x1011ddd0, 0x1011de30}, 0, {}},
    {0x8, 300, {0x1011dec8, 0x1011e058, 0x1011e0b8}, 0, {}},
    {0x20, 200, {0x1011e3cc, 0x1011e55c, 0x1011e5bc}, 100, {0x1011e180, 0x1011e2dc, 0x1011e33c}},
    {0x40, 100, {0x1011e654, 0x1011e7e4, 0x1011e844}, 0, {}},
    {0x80, 40, {0x1011e8dc, 0x1011ea6c, 0x1011eacc}, 0, {}},
    {0x100, 50, {0x1011eb64, 0x1011ecf4, 0x1011ed54}, 0, {}},
    {0x200, 100, {0x1011edec, 0x1011ef7c, 0x1011efdc}, 0, {}},
    {0x400, 20, {0x1011f074, 0x1011f204, 0x1011f264}, 0, {}},
    {0x800, 20, {0x1011f2fc, 0x1011f48c, 0x1011f4ec}, 0, {}},
    {0x1000, 20, {0x1011f584, 0x1011f714, 0x1011f774}, 0, {}},
    {0x2000, 400, {0x1011f80c, 0x1011f99c, 0x1011f9fc}, 0, {}},
    {0x4000, 100, {0x1011fa94, 0x1011fc24, 0x1011fc84}, 0, {}},
    {0x8000, 50, {0x1011fd1c, 0x1011feac, 0x1011ff0c}, 0, {}},
    {0x10000, 10, {0x1011ffa4, 0x10120134, 0x10120194}, 0, {}},
    {0x20000, 100, {0x101204a8, 0x10120638, 0x10120698}, 100, {0x1012025c, 0x101203b8, 0x10120418}},
    {0x40000, 75, {0x10120730, 0x101208c0, 0x10120920}, 0, {}},
    {0x80000, 75, {0x101209b8, 0x10120b48, 0x10120ba8}, 0, {}},
    {0x200000, 20, {0x10120c40, 0x10120dd0, 0x10120e30}, 0, {}},
    {0x400000, 20, {0x10120ec8, 0x10121058, 0x101210b8}, 0, {}},
};
// The blocks that follow 0x400000 and test a query's answer instead of the clause word, and the last ones.
constexpr Clause by_query_8 = {0x8, 20, {0x10121154, 0x101212e4, 0x10121344}, 0, {}};
constexpr Clause by_query_20 = {0x20, 10, {0x101213e0, 0x10121570, 0x101215d0}, 0, {}};
constexpr Clause last_but_one = {0x1000000, 20, {0x10121668, 0x101217f8, 0x10121858}, 0, {}};
constexpr Clause last = {0x800000, 100, {0x1012190c, 0x10121a9c, 0x10121afc}, 0, {}};
constexpr Clause first = {0x1, 20, {0x1011d9b8, 0x1011db48, 0x1011dba8}, 0, {}};

struct Day {
    Daily& d;
    Cpu& c;
    Kept& k;
    std::uint32_t person, player, club, contract, id;

    explicit Day(Daily& daily)
        : d(daily), c(daily.c), k(daily.k), person(daily.person()), player(daily.player()), club(daily.club()), contract(daily.contract()), id(daily.k[reg::id]) {}

    std::uint32_t row() { return c.u32(k[reg::contracts]) + k[reg::id] * row_size; }
    void add_to_row(std::uint32_t value) { const auto at = row() + row_level; c.put8(at, c.u8(at) + value); }
    std::int32_t age() { return byte_of(person + person_at::age + 1); }
    std::int32_t row_byte() { return std::int32_t(c.u8(row() + row_level)); }
    std::int32_t byte_of(std::uint32_t at) { return sext8(c.u8(at)); }
    double single(unsigned index) { return double(c.f32(c.toc(s2_toc::singles) + 4 * index)); }
    double from_signed_single(std::int32_t value) { return d.fp.fsubs(Daily::bits(std::uint32_t(value) ^ 0x80000000u), d.cn(1)); }
    // The draw below a limit that is a word (A's first one): both arms; nothing is drawn for 0. r7 and r8 as the large arm leaves them.
    std::int32_t word_draw(std::int32_t limit, unsigned result, std::uint32_t refill_back, std::uint32_t call_back) {
        if (limit == 0) return 0;
        return draw_word(c, k, d.pool, limit, result, k[reg::constants], refill_back, call_back, true);
    }
    // The signed remainders the compiler computes for the person's id.
    std::int32_t id_mod(std::int32_t modulus) { return std::int32_t(k[reg::id]) % modulus; }
    std::int32_t query() { return std::int32_t(c.u32(d.local(local::person_query))); }
    // The day's query answer names a record whose +0xc word is the person's own.
    bool query_is_own() {
        const auto answer = c.u32(d.local(local::person_query));
        return answer != 0 && c.u32(answer + 0xc) == c.u32(person + person_at::same_word);
    }

    void event();
    void clause_bonus();
    void state_rule();
    void low_row();
    bool within_reach();
    void base_value();
    void carry();
    void raised_by_level();
    void caps();
    void rolls();
    void roll(const Clause& clause);
};

// A  0x1011c598..0x1011c83c
void Day::event() {
    if (d.sample(0x1011c5b8) % 200 != 0) return;
    k[13] = std::uint32_t(d.sample(0x1011c614) % 5000);
    const auto cell = c.u32(c.toc(s2_toc::injuries));
    const auto first = sext16(d.owner(0x10187650, 0x1011c65c, {cell, k[reg::id]}));
    if (first >= -1000 - std::int32_t(k[13])) return;
    const auto second = sext16(d.owner(0x10187650, 0x1011c67c, {cell, c.u32(person + person_at::id)}));
    // f0 = cn(10) - cn(11) * second, one rounding; the limit is its truncation
    const auto scaled = d.fp.multiply_add(0x1011c6a4, d.cn(11), d.from_signed(second), d.cn(10));
    k[15] = std::uint32_t(d.truncated(scaled));
    k[13] = std::uint32_t(word_draw(std::int32_t(k[15]), 13, 0x1011c6e4, 0x1011c7bc));
    add_to_row(k[13]);
}

// B  0x1011c83c..0x1011ca3c
void Day::clause_bonus() {
    if (contract == 0 || (c.u32(contract + contract_at::clauses) & 0x100000) == 0) return;
    k[15] = std::uint32_t(byte_of(person + person_at::bearing) + 5);
    k[13] = std::uint32_t(d.below(std::int32_t(k[15]), 0x1011c888));
    if (std::int32_t(k[13]) != 0) return;
    add_to_row(std::uint32_t(d.sample(0x1011c9ec) % 5));
}

// C  0x1011ca3c..0x1011cac0
void Day::state_rule() {
    if (contract == 0 || club == 0 || age() <= 0x17) return;
    const auto state = c.u8(contract + contract_at::state) & 0xf;
    if (state != 6 && state != 5) return;
    const auto answer = d.owner(0x1014c2e0, 0x1011ca94, {club, 0, 1, 0, 0});
    const auto kept = c.u8(contract + contract_at::state) & 0xf0;
    c.put8(contract + contract_at::state, sext8(answer) != 0 ? kept : kept | 4);
}

// D  0x1011cac0..0x1011cd98
void Day::low_row() {
    if (c.u8(row() + row_level) >= 0xf) return;
    if (d.sample(0x1011caf8) % 20 != 0) return;
    k[15] = std::uint32_t(byte_of(person + person_at::ambition));
    k[13] = std::uint32_t(d.below(std::int32_t(k[15]), 0x1011cb68));
    if (std::int32_t(k[13]) != 0) return;
    k[13] = std::uint32_t(d.sample(0x1011cccc) % 20);
    const auto reading = sext8(d.owner(0x10303090, 0x1011cd14, {c.u32(c.toc(s2_toc::statistics)), player}));
    if (reading <= std::int32_t(k[13]) + 0x23) return;
    add_to_row(std::uint32_t(d.sample(0x1011cd44) % 20));
}

// E  0x1011cd98..0x1011cde8: true when the person leaves for 0x10122498
bool Day::within_reach() {
    c.set_f(1, d.cn(1));
    c.set_f(2, d.cn(12));
    const auto limit = d.truncated(d.fp.fmul(d.cn(12), d.from_signed(sext16(c.u16(player + player_at::current)))));
    return row_byte() >= sext8(std::uint32_t(limit));
}

// F  0x1011cde8..0x1011d180
void Day::base_value() {
    const auto scale = [&](std::int32_t total, unsigned factor) {
        const auto converted = from_signed_single(total);
        const auto value = d.fp.fmul(d.cn(factor), converted);
        c.set_f(1, d.cn(1));
        c.set_f(2, d.cn(factor));
        return std::uint32_t(d.truncated(value));
    };
    const auto contract_arm = contract != 0 && sext8(d.owner(0x100d3150, 0x1011cdfc, {person, 0})) == 0 &&
                              (c.u32(contract + contract_at::clauses) & 0x30321) != 0;
    const auto drive = byte_of(person + person_at::drive), bearing = byte_of(person + person_at::bearing), ambition = byte_of(person + person_at::ambition),
               form = byte_of(person + person_at::form);
    const auto gap = sext16(c.u16(player + player_at::current)) - row_byte();
    if (contract_arm) {
        if (gap < ambition + 0x50) {
            k[26] = scale(drive + 2 * ambition + id_mod(20) + 10, 13);
        } else if (gap > ambition + 0x7d) {
            k[26] = std::uint32_t(std::int32_t(std::int16_t(drive + id_mod(15) + 5 + ambition)));
        } else {
            // three singles added in the original's order, then the double factor
            const auto a = from_signed_single(drive), b = from_signed_single(2 * ambition), cc = from_signed_single(id_mod(20));
            const auto first_sum = d.fp.fadds(a, b);
            const auto second_sum = d.fp.fadds(cc, first_sum);
            const auto third_sum = d.fp.fadds(single(0), second_sum);
            const auto value = d.fp.fmul(d.cn(14), third_sum);
            c.set_f(1, cc);
            c.set_f(2, a);
            k[26] = std::uint32_t(d.truncated(value));
        }
        return;
    }
    if (gap < ambition + 0x50) k[26] = scale(bearing + form + ambition + id_mod(20) + 10, 13);
    else if (gap > ambition + 0x8c) k[26] = std::uint32_t(std::int32_t(std::int16_t(bearing + form + ambition + id_mod(15) + 5)));
    else k[26] = scale(bearing + form + ambition + id_mod(20) + 5, 14);
}

// G  0x1011d180..0x1011d3e8
void Day::carry() {
    if (c.u32(d.local(local::person_query)) == 0) return;
    const auto at = d.local(local::carry);
    const auto drive = byte_of(person + person_at::drive);
    if (contract != 0 && (c.u32(contract + contract_at::clauses) & 0x20020) != 0 && query_is_own()) {
        c.put16(at, c.u16(at) + std::uint32_t(drive));
    } else {
        // the carry is read before the conversion (the stack reader at 0x1011d1d4 reads what a callee left there)
        const auto before = sext16(c.u16(at));
        c.set_f(1, d.cn(1));
        c.set_f(2, d.cn(15));
        const auto added = d.truncated(d.fp.fmul(d.cn(15), d.from_signed(drive)));
        c.put16(at, std::uint32_t(before + added));
        if (sext16(c.u16(at)) < 1) c.put16(at, 1);
    }
    if (age() > 0x17 || sext16(c.u16(player + player_at::rating_a)) > 0x109a) {
        const auto limit = sext16(c.u16(at));
        k[13] = limit == 0 ? 0 : std::uint32_t(d.below(limit, 0x1011d27c));
        c.put16(at, k[13]);
    }
    k[26] += std::uint32_t(sext16(c.u16(at)));
}

// H  0x1011d3e8..0x1011d714
void Day::raised_by_level() {
    if (contract == 0 || sext16(c.u16(player + player_at::rating_c)) >= 0xea6 || age() >= 0x13) return;
    const auto years = age();
    const auto converted = d.from_signed(byte_of(person + person_at::bearing));
    c.set_f(1, converted);
    c.set_f(2, d.cn(15));
    auto level = d.truncated(d.fp.multiply_add(0x1011d444, d.cn(15), converted, d.cn(16)));
    if (years < 0x11) level = sext8(std::uint32_t(level - 3));
    else if (years == 0x11) level = sext8(std::uint32_t(level - 1));
    if (club != 0 && c.u32(club + club_at::record) != 0) {
        const auto record = c.u32(club + club_at::record);
        const auto record_byte = sext8(c.u8(record + 0x11f));
        const auto strength = sext16(c.u16(club + club_at::strength));
        auto weight = d.fp.fsub(Daily::bits(std::uint32_t(record_byte) ^ 0x80000000u), d.cn(1));
        weight = d.fp.multiply_add(0x1011d4e0, d.cn(18), weight, d.cn(17));
        const auto share = d.fp.fsubs(Daily::bits(std::uint32_t(strength) ^ 0x80000000u), d.cn(1));
        weight = d.fp.frsp(weight);
        const auto product = d.fp.fmuls(share, weight);
        c.set_f(1, product);
        c.set_f(2, d.cn(1));
        d.fp.fcmp(0, product, single(1));
        if (product > single(1)) {
            level = sext8(std::uint32_t(level - 2));
        } else {
            d.fp.fcmp(0, product, single(2));
            if (product > single(2)) {
                level = sext8(std::uint32_t(level - 1));
            } else {
                d.fp.fcmp(0, product, single(3));
                if (product < single(3)) level = sext8(std::uint32_t(level + 1));
            }
        }
    }
    if (sext8(std::uint32_t(level)) < 0) level = 0;
    if (byte_of(contract + contract_at::level) <= sext8(std::uint32_t(level))) return;
    k[15] = std::uint32_t(sext8(std::uint32_t(7 - level)));
    if (std::int32_t(k[15]) < 2) k[15] = 2;
    k[16] = sext8(k[15]) == 0 ? 0 : std::uint32_t(d.below(sext8(k[15]), 0x1011d5a0));
    add_to_row(k[16]);
}

// I  0x1011d714..0x1011d7d4: the person's and the player's caps on r26
void Day::caps() {
    if (contract != 0 && (c.u32(contract + contract_at::clauses) & 0x40000) != 0) {
        const auto cap = sext16(std::uint32_t(0x19 - byte_of(person + person_at::bearing)));
        if (sext16(k[26]) > cap) {
            k[26] -= std::uint32_t(cap);
            if (sext16(k[26]) < 1) k[26] = 1;
        }
    }
    if (byte_of(player + player_at::kind) > 0xe) {
        k[26] = std::uint32_t(sext16(std::uint32_t(sext16(k[26]) * 2 + 10)));
    } else if (byte_of(player + player_at::attribute_11) > 0xe) {
        const auto converted = d.from_signed(sext16(k[26]));
        c.set_f(1, converted);
        c.set_f(2, d.cn(1));
        k[26] = std::uint32_t(d.truncated(d.fp.multiply_add(0x1011d7c4, d.cn(20), converted, d.cn(19))));
    }
}

// One clause block (the blocks all draw the same way: see the file's header).
void Day::roll(const Clause& clause) {
    std::int32_t result;
    const Backs* backs = &clause.plain;
    std::int32_t modulus = clause.modulus;
    if (clause.paired_modulus != 0 && query_is_own()) {
        // limit = byte + 5 * drive + 200 in r16, the draw's result in r15
        k[16] = std::uint32_t(byte_of(contract + contract_at::value) + 5 * byte_of(person + person_at::drive) + 200);
        k[15] = k[16] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(k[16]), clause.paired.first));
        result = std::int32_t(k[15]);
        backs = &clause.paired;
        modulus = clause.paired_modulus;
    } else {
        k[15] = c.u8(contract + contract_at::value);
        const auto limit = sext8(k[15]) + 200;
        k[16] = limit == 0 ? 0 : std::uint32_t(d.below(limit, clause.plain.first));
        result = std::int32_t(k[16]);
    }
    if (result >= d.sample(backs->second) % modulus) return;
    add_to_row(std::uint32_t(d.sample(backs->third) % 5));
}

// The blocks after the contract-level bonus: each test is a bit of the clause word read afresh.
void Day::rolls() {
    const auto has = [&](std::uint32_t bit) { return (c.u32(contract + contract_at::clauses) & bit) != 0; };
    // the first block is skipped when the person is already in the state 0x100d3150 asks about
    if (sext8(d.owner(0x100d3150, 0x1011d96c, {person, 0})) == 0 && has(first.bit)) roll(first);
    for (const auto& clause : clauses) if (has(clause.bit)) roll(clause);
    if ((d.owner(0x1037fa70, 0x10121114, {contract}) & by_query_8.bit) != 0) roll(by_query_8);
    if ((d.owner(0x1037fa70, 0x101213a0, {contract}) & by_query_20.bit) != 0) roll(by_query_20);
    if (has(last_but_one.bit)) roll(last_but_one);
    if (has(last.bit) && sext8(d.owner(0x103f43b0, 0x101218cc, {c.u32(c.toc(s2_toc::ban_manager)), person, 0})) == 0) roll(last);
}
}

std::uint32_t run_s2(Daily& d, std::uint32_t entry) {
    if (entry != 0x1011c598) throw std::logic_error("0x1011c330 section s2 entered at " + hex_address(entry));
    Day day(d);
    day.event();
    day.clause_bonus();
    day.state_rule();
    day.low_row();
    if (day.within_reach()) return settled_arm;
    day.base_value();
    day.carry();
    day.raised_by_level();
    day.caps();
    if (day.contract == 0 || d.c.u32(day.contract + contract_at::clauses) == 0) return next_section;
    // a person without a condition byte draws nothing; one that draws a value above 0 ends the section
    d.k[15] = std::uint32_t(sext8(d.c.u8(day.player + player_at::condition)));
    d.k[16] = d.k[15] == 0 ? 0 : std::uint32_t(d.below(std::int32_t(d.k[15]), 0x1011d81c));
    if (d.k[16] != 0) return next_section;
    day.rolls();
    return next_section;
}
}
