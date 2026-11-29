// GAME.CPP block `daily`, section `loop` (0x1011c330..0x1011c598 and 0x10130f5c..0x10131070, 223 instructions): the prologue's loads
// and the scope object, the walk over the people (every record but the last), the filter and the lookups each visited person starts
// with, and the loop's end. game_unit_daily.hpp has the registers and locals the sections share; the frame is the driver's.
#include "game_unit_daily.hpp"
#include "game_unit.hpp"

namespace cm::aot::game_unit::daily {
namespace {
// TOC slots this section reads beyond game_unit_detail.hpp's toc::.
namespace loop_toc {
inline constexpr std::int32_t
    contracts = -0x7b9c,         // cell: the contract index, 100-byte rows by person id (+0xc: the kind in bits 2-3; +0xa: a byte)
    found_contract = -0x7b78,    // cell: where 0x10082f20's answer is kept
    injuries = -0x7ba0,          // cell: the injury manager (0x10187450's first argument)
    progress_values = -0x7458,   // cell: the progress table's halfwords (develop builds it on its first call)
    progress_pointers = -0x7454, // cell: the progress table's row pointers
    progress_count = -0x74d4,    // cell: how many rows
    by_pair = -0x54fc;           // the descriptor of 0x1013ad10 (rows by their halfwords +4, then +6)
}
namespace contract_row {
inline constexpr std::uint32_t size = 0x64, flags = 0x0c /* bits 2-3: the kind; kind 2 is never visited */, level = 0x0a /* unsigned byte */;
}
namespace person_at {
inline constexpr std::uint32_t id = 0x00, active = 0x0c /* word: 0 skips the person */, player = 0x14, club = 0x24,
                               job = 0x62 /* byte: 5 and 12 take their own club when no contract names one */;
}
namespace club_at {
inline constexpr std::uint32_t in_use = 0x2c /* word: 0 makes the row count as no club */, competition = 0x30 /* pointer to the competition id */;
}
namespace player_at {
inline constexpr std::uint32_t reputation = 0x0a;  // signed halfword (inferred): 4750 and over always runs the day
}
constexpr std::uint32_t player_arm = 0x1011c598, settled_arm = 0x10122498, without_record = 0x1012f430;

// The person under r30: filter, lookups and the branch into the body (0x1011c3a8..0x1011c598). Returns the body entry, or
// `next_person` when the person is skipped (the original's `b 0x10130f5c`).
std::uint32_t visit(Daily& d) {
    Cpu& c = d.c;
    auto& k = d.k;
    const auto person = k[reg::person];
    if (c.u32(person + person_at::active) == 0) return next_person;
    k[reg::id] = c.u32(person + person_at::id);
    const auto row = c.u32(k[reg::contracts]) + k[reg::id] * contract_row::size;
    if ((c.u8(row + contract_row::flags) >> 2 & 3) == 2) return next_person;
    k[reg::player] = c.u32(person + person_at::player);
    // The club the person's contract names (0x10082f20 keeps its answer in the cell r18 holds), or for jobs 5 and 12 their own.
    const auto found = d.owner(0x10082f20, 0x1011c3ec, {c.u32(k[reg::contract_manager]), person});
    c.put32(k[reg::found_contract], found);
    k[reg::club] = found == 0 ? 0 : c.u32(k[reg::clubs]) + c.u32(c.u32(k[reg::found_contract]) + 4) * club_row::size;
    if (k[reg::club] == 0 && (c.u8(person + person_at::job) == 5 || c.u8(person + person_at::job) == 0xc))
        k[reg::club] = c.u32(person + person_at::club);
    if (c.u32(person + person_at::club) != 0) d.owner(0x100ce320, 0x1011c454, {c.u32(person + person_at::club), d.local(local::club_byte), 1});
    else c.put8(d.local(local::club_byte), 0);
    if (k[reg::club] != 0 && c.u32(k[reg::club] + club_at::in_use) == 0) k[reg::club] = 0;
    // r3 is 0 without a club (`li r3,0`), and r28 takes it either way.
    k[reg::contract] = k[reg::club] == 0 ? (c.set(3, 0), 0u) : d.owner(0x10082f90, 0x1011c490, {c.u32(k[reg::contract_manager]), person, k[reg::club]});
    if (k[reg::player] == 0) return without_record;

    d.owner(0x10187450, 0x1011c4b8, {c.u32(c.toc(loop_toc::injuries)), k[reg::id]});
    const auto day = std::int16_t(c.u16(k[reg::game_date] + date_layout::day));
    // 0x1013ad50 (this unit's, typed): r3 the day, r4 the person (its source word is the id); it leaves r4-r8 as the original does.
    k.sync();
    enter(c, 0x1011c4c4, {std::uint32_t(std::int32_t(day)), person});
    const bool in_cycle = day_in_three_part_cycle(c, day, person);
    c.set(3, in_cycle);
    if (!in_cycle) {
        // Without the cycle's day the person runs only with a contract at a club in a competition that exists, a record of 4750 and
        // over, or on the day the id's remainder of 7 (truncating, so negative for a negative id) cancels.
        bool runs = false;
        if (k[reg::contract] != 0 && k[reg::club] != 0 && c.u32(k[reg::club] + club_at::competition) != 0) {
            const auto table = c.u32(c.toc(toc::competitions));
            runs = table != 0 && c.u32(table + c.u32(c.u32(k[reg::club] + club_at::competition)) * 4) != 0;
        }
        if (!runs) runs = sext16(c.u16(k[reg::player] + player_at::reputation)) >= 0x128e;
        if (!runs) runs = std::int32_t(day) + std::int32_t(k[reg::id]) % 7 == 0;
        if (!runs) return next_person;
    }
    c.put32(d.local(local::person_query), d.owner(0x100dc4d0, 0x1011c564, {person, k[reg::club]}));
    c.put8(d.local(local::club_moved), k[reg::club] != c.u32(person + person_at::club) ? 1 : 0);
    const auto level = c.u8(c.u32(k[reg::contracts]) + k[reg::id] * contract_row::size + contract_row::level);
    return level < 0x32 ? player_arm : settled_arm;
}
}

std::uint32_t open(Daily& d) {
    Cpu& c = d.c;
    auto& k = d.k;
    // The prologue's loads, in the original's order; r13-r25 hold them for the whole call.
    k[reg::contracts] = c.toc(loop_toc::contracts);
    c.put8(d.local(local::sort_needed), 0);
    k[reg::found_contract] = c.toc(loop_toc::found_contract);
    k[reg::constants] = c.toc(toc::constants);
    k[reg::clubs] = c.toc(toc::clubs);
    k[reg::salt] = c.toc(toc::rng_salt);
    k[reg::pool_start] = c.toc(toc::rng_start);
    k[reg::pool_end] = c.toc(toc::rng_end);
    k[reg::cursor] = c.toc(toc::rng_cursor);
    k[reg::people] = c.toc(toc::people);
    k[reg::contract_manager] = c.toc(toc::contract_manager);
    k[reg::game_date] = c.toc(toc::game_date);
    d.owner(0x10738c00, 0x1011c384, {d.local(local::scope)});
    const auto first = c.u32(k[reg::people]);
    c.put32(d.local(local::last_person), first + (c.u32(c.toc(toc::people_count)) - 1) * person_row::size);
    k[reg::person] = first;
    for (;;) {
        if (k[reg::person] >= c.u32(d.local(local::last_person))) return finished;
        if (const auto at = visit(d); at != next_person) return at;
        k[reg::person] += person_row::size;
    }
}

std::uint32_t next(Daily& d) {
    for (;;) {
        d.k[reg::person] += person_row::size;
        if (d.k[reg::person] >= d.c.u32(d.local(local::last_person))) return finished;
        if (const auto at = visit(d); at != next_person) return at;
    }
}

void close(Daily& d) {
    Cpu& c = d.c;
    auto& k = d.k;
    if (sext8(c.u8(d.local(local::sort_needed))) == 0) {
        d.owner(0x10738c20, 0x10130f88, {d.local(local::scope), 0xffffffffu});
        return;
    }
    // The progress table's row pointers sorted by their two halfwords; then each row's +4 takes the sorted value at its index, held
    // at most the row's +6.
    d.owner(0x10768300, 0x10130fa8, {c.u32(c.toc(loop_toc::progress_pointers)), c.u32(c.toc(loop_toc::progress_count)), 4, c.toc(loop_toc::by_pair)});
    for (k[reg::id] = 0; std::int32_t(k[reg::id]) < c.i32(c.toc(loop_toc::progress_count)); ++k[reg::id]) {
        const auto index = k[reg::id];
        const auto row = c.u32(c.u32(c.toc(loop_toc::progress_pointers)) + index * 4);
        c.put16(row + 4, c.u16(c.u32(c.toc(loop_toc::progress_values)) + index * 2));
        if (sext16(c.u16(row + 4)) > sext16(c.u16(row + 6))) c.put16(row + 4, c.u16(row + 6));
    }
    d.owner(0x10738c20, 0x10131054, {d.local(local::scope), 0xffffffffu});
}
}
