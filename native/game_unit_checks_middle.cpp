// GAME.CPP block `middle`: cases for the three passes over clubs and people that draw from the pooled generator (0x1011aa60, 0x1011b920, 0x1013cd10) and for the
// game driver (0x10119530). The passes run their callees for real on the career's records (the contract, statistics and date queries, the flag and attitude
// changes: both sides write the same records) except the import glue behind virtual calls, which a case answers (the checker answers pow itself); the driver's
// callees are answered, and a case ends its loop at the nth event pump (Case::exits). A case may carry an independent expectation (Case::verify).
#include "game_unit_checks.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace cm::aot::game_unit_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90;
// Distinct leftovers in r4-r10 so a path that leaves them as the caller had them is compared too.
const std::vector<std::pair<unsigned, std::uint32_t>> leftovers = {{4, 0x44444444}, {5, 0x55555555}, {6, 0x66666666}, {7, 0x77777777},
                                                                    {8, 0x88888888}, {9, 0x99999999}, {10, 0xaaaaaaaa}};
std::vector<std::pair<unsigned, std::uint32_t>> with_leftovers(std::vector<std::pair<unsigned, std::uint32_t>> registers) {
    registers.insert(registers.end(), leftovers.begin(), leftovers.end());
    return registers;
}
// The non-volatile registers a case gives a routine: distinct values, so a routine that saves, holds or restores one wrongly shows.
std::vector<std::pair<unsigned, std::uint32_t>> with_saved(std::vector<std::pair<unsigned, std::uint32_t>> registers) {
    for (unsigned n = 13; n <= 31; ++n) registers.emplace_back(n, 0x0b1c2d00u + n);
    return registers;
}
std::vector<Write> put_date(std::uint32_t at, std::int32_t day, std::uint32_t year, std::uint32_t extra = 0) {
    return {w16(at, std::uint32_t(day)), w16(at + 2, year), w8(at + 4, extra)};
}
}

// 0x1011aa60: the weekly review of the clubs' squads. Only on a day that is a multiple of seven (the signed halfword at the date). Every callee but the glue runs
// for real; the glue's answer (the competition's query at +0xa0) varies. A case limits the club count to go through a few clubs, or none, or all of them, and
// pokes the first clubs' reputations and a few of the people's bytes the pass compares.
GAME_UNIT_CASES("middle_squads") {
    const auto date = scenario.toc(-0x7b80), club_count = scenario.toc(-0x7b50);
    const auto frame = scenario.sp() - 0xa0;
    const auto day = std::int16_t(scenario.u16(date));
    const auto clubs = scenario.global(-0x7be8);
    const auto push = [&](const std::string& label, std::int32_t on_day, std::uint32_t count, std::vector<Write> memory = {}, std::vector<std::uint32_t> glue = {1}) {
        memory.push_back(w16(date, std::uint32_t(on_day)));
        if (count != 0xffffffffu) memory.push_back(w32(club_count, count));
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers;
        for (const auto value : glue) answers.emplace_back(0x10781320, value);
        auto registers = with_saved(with_leftovers({{2, program_toc}}));
        cases.push_back({.entry = 0x1011aa60, .registers = std::move(registers), .memory = std::move(memory), .label = "squads " + label, .answers = std::move(answers),
                         .pokes = {{0x10781320, {w32(frame + 0x14, program_toc)}}}, .clear_fpscr = true});
    };
    const auto reputations = [&](unsigned first, unsigned clubs_changed, std::uint32_t value) {
        std::vector<Write> writes;
        for (unsigned k = first; k < first + clubs_changed; ++k) writes.push_back(w16(clubs + k * 0x248 + 0x1ec, value));
        return writes;
    };
    const std::int32_t sevens = (day / 7) * 7;
    for (const std::uint32_t count : {0u, 1u, 2u, 6u, 25u, 120u, 0xffffffffu}) push("a day in seven, " + std::to_string(count) + " clubs", sevens, count);
    for (const std::int32_t other : {1, 3, 6, sevens + 1, sevens - 1, sevens + 14, 70, -7, 0, 364}) push("day " + std::to_string(other), other, 8);
    for (const std::uint32_t value : {0u, 0x1193u, 0x1194u, 0x2000u, 0x7fffu, 0x8000u, 0xffffu}) {
        push("reputations " + hex(value), sevens, 40, reputations(0, 40, value));
        push("reputations " + hex(value) + ", the glue says no", sevens, 40, reputations(0, 40, value), {0});
    }
    push("the glue answers 1, 0, 1, 0, ...", sevens, 200, {}, {1, 0, 1, 0, 0x100, 0x101});
    push("every club, glue 0", sevens, 0xffffffffu, {}, {0});
    push("every club, glue with a clear low byte", sevens, 0xffffffffu, {}, {0x100});
}

// 0x1011aa60's flag clearing: one club (the clubs' table pointer cell is poked to point at one real club row) with one squad person built in scratch, whose
// contract record the answered lookup returns flagged. The draw below the person's byte (a signed byte) decides: a result above five clears the flag (0x1037f7d0), any
// other leaves it and lowers the club's rating row. The cursor and the salt are set so that the draw's remainder is each of 3..8 (the boundary at 5), for two limits.
GAME_UNIT_CASES("middle_squads_flag") {
    const auto date = scenario.toc(-0x7b80), club_count = scenario.toc(-0x7b50), clubs_cell = scenario.toc(-0x7be8);
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90), start = scenario.toc(-0x7b8c);
    const auto people_count = scenario.toc(-0x7be4);
    const auto frame = scenario.sp() - 0xa0;
    const auto day = std::int16_t(scenario.u16(date));
    const std::int32_t sevens = (day / 7) * 7;
    const auto squad = scratch_base + 0x60000, row = scratch_base + 0x60100, person = scratch_base + 0x60200, details = scratch_base + 0x60300, contract = scratch_base + 0x60400;
    // A club whose competition link and object are real (the pass reads them).
    std::uint32_t club = 0;
    const auto objects = scenario.global(-0x7b5c);
    for (unsigned k = 0; k < scenario.global(-0x7b50) && club == 0; ++k) {
        const auto link = scenario.r32(scenario.club(k) + 0x30);
        if (link == 0) continue;
        const auto object = scenario.r32(objects + 4 * scenario.r32(link));
        if (object != 0 && scenario.r32(object + 8) != 0) club = scenario.club(k);
    }
    if (club == 0) return;
    const auto cursor0 = start + 10;
    const auto sample = scenario.u16(cursor0 + 2);
    const auto push = [&](const std::string& label, std::int32_t limit, std::uint32_t wanted, std::uint32_t first_stat, std::uint32_t second_stat) {
        std::vector<Write> memory{w16(date, std::uint32_t(sevens)), w32(club_count, 1), w32(clubs_cell, club), w32(cursor_cell, cursor0), w32(club + 0x2c, squad),
                                  w32(club + 0x90, 0), w32(squad + 0x74, 1), w8(row + 4, 9), w8(row + 0x75, first_stat), w8(row + 0x76, second_stat), w32(row + 0x30, 0), w32(row + 0x1c, 1),
                                  w32(person, 7), w32(person + 0x14, details), w32(person + 0x24, club), w8(person + 0x65, std::uint32_t(limit)), w8(person + 0x67, 3),
                                  w32(contract + 4, 0), w32(contract + 0x50, 0x10000001), w8(contract + 0x60, 1), w8(contract + 0x44, 0),
                                  w32(salt_cell, (wanted + 8 * limit * 100 - sample % std::uint32_t(limit) + std::uint32_t(limit)) % std::uint32_t(limit) + std::uint32_t(limit) * 100)};
        for (unsigned slot = 0; slot < 0x32; ++slot) memory.push_back(w32(club + 0x98 + 4 * slot, slot == 0 ? person : 0));
        cases.push_back({.entry = 0x1011aa60, .registers = with_saved(with_leftovers({{2, program_toc}})), .memory = std::move(memory), .label = "squads flag, " + label,
                         .answers = {{0x100c7d00, 0}, {0x10459b50, row}, {0x10082f20, contract}, {0x1037fa70, 0}, {0x10718130, 0}, {0x100d9520, 0}, {0x1037fa80, 0}, {0x1037f7d0, 0},
                                     {0x10781320, 0}},
                         .pokes = {{0x10781320, {w32(frame + 0x14, program_toc)}}}, .clear_fpscr = true});
    };
    (void)people_count;
    for (const std::int32_t limit : {8, 20, 100, 7, 6, 1, -8})
        for (const std::uint32_t wanted : {0u, 3u, 4u, 5u, 6u, 7u}) {
            if (limit > 0 && wanted >= std::uint32_t(limit)) continue;
            push("limit " + std::to_string(limit) + ", draw " + std::to_string(wanted), limit, limit < 0 ? 0 : wanted, 5, 5);
        }
    // The marks differ (a stat below zero or above), and a person with limit 0 never draws.
    push("limit 0", 0, 0, 5, 5);
    push("marks 5 and 9", 8, 5, 5, 9);
    push("marks 9 and 5", 8, 5, 9, 5);
    push("marks 5 and 200", 8, 5, 5, 200);
}

// 0x1011b920: the weekly attitude shifts. One club in seven by the pool's draw; the cursor and the salt vary which clubs and which draws. Every callee runs for real.
GAME_UNIT_CASES("middle_attitudes") {
    const auto club_count = scenario.toc(-0x7b50);
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90);
    const auto start = scenario.toc(-0x7b8c), end = scenario.global(-0x7b88);
    const auto here = scenario.r32(cursor_cell);
    const auto push = [&](const std::string& label, std::uint32_t count, std::uint32_t cursor, std::uint32_t salt, std::vector<std::uint32_t> reseeds = {0x1234}) {
        std::vector<Write> memory;
        if (count != 0xffffffffu) memory.push_back(w32(club_count, count));
        memory.push_back(w32(cursor_cell, cursor));
        memory.push_back(w32(salt_cell, salt));
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers;
        for (const auto value : reseeds) answers.emplace_back(0x1077b770, value);
        cases.push_back({.entry = 0x1011b920, .registers = with_saved(with_leftovers({{2, program_toc}})), .memory = std::move(memory), .label = "attitudes " + label,
                         .answers = std::move(answers), .clear_fpscr = true});
    };
    for (const std::uint32_t count : {0u, 1u, 3u, 40u, 0xffffffffu})
        for (const std::uint32_t salt : {0u, 1u, 3u, 6u, 0x7fffu, 0xfffeu})
            push("clubs " + std::to_string(count) + ", salt " + hex(salt), count, here, salt);
    // The cursor at the pool's last sample: the first draw refills (and the answers give the new salts).
    for (const std::uint32_t salt : {0x1234u, 0x0u, 0xffffu, 0x3u})
        push("every club, cursor at the end, reseed " + hex(salt), 0xffffffffu, end - 2, 7, {salt});
    push("every club, cursor at the start", 0xffffffffu, start, 0);
    push("every club, cursor in the middle", 0xffffffffu, start + 2 * ((end - start) / 4), 5);
}

// 0x1013cd10's contract-flag draws: the people table is a scratch array of 300 identical persons (the window is count / 250 = one person, at the draw's start), each of the
// club kind (+0x62 = 11), with the byte +0x67 the limit L of the draws. The answered lookups give the person a club, a record and a contract record whose flags (+0x50) are
// 0x8000, 0x30000 or 0x7800 (the third only below a limit of 5). The cursor is set and the salt searched so that each draw's remainder is zero (the person is passed to
// 0x10007a50, answered) or not, in each order the sites can come in.
GAME_UNIT_CASES("middle_window_flags") {
    const auto people_count = scenario.toc(-0x7be4), people_cell = scenario.toc(-0x7be0), clubs_cell = scenario.toc(-0x7be8);
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90), start = scenario.toc(-0x7b8c);
    (void)clubs_cell;
    const auto table = scratch_base + 0x80000, details = scratch_base + 0x7f000, holder = scratch_base + 0x7f100, contract = scratch_base + 0x7f200, record = scratch_base + 0x7f300;
    const std::uint32_t count = 300;
    const auto cursor0 = start + 10;
    const auto sample = [&](unsigned index) { return scenario.u16(cursor0 + 2 * index); };
    const auto push = [&](std::uint32_t flags, std::uint32_t limit, int zero_at /* the draw (from 0) that comes out 0, or -1 */) {
        std::vector<unsigned> sites;
        if (flags & 0x8000) sites.push_back(1);
        if (flags & 0x30000) sites.push_back(2);
        if (limit < 5 && (flags & 0x7800)) sites.push_back(3);
        if (zero_at >= int(sites.size())) return;
        // The salt's residue modulo the limit: each draw (the person's, after the start draw) is (sample + salt) % limit.
        std::optional<std::uint32_t> residue;
        for (std::uint32_t r = 0; r < limit && !residue; ++r) {
            bool fits = true;
            for (unsigned j = 0; j < sites.size() && fits; ++j) {
                if (int(j) > zero_at && zero_at >= 0) break;  // the person is passed on at the zero draw: later draws do not happen
                const bool zero = (sample(2 + j) + r) % limit == 0;
                fits = (int(j) == zero_at) ? zero : !zero;
            }
            if (fits) residue = r;
        }
        if (!residue) return;
        std::vector<Write> memory{w32(people_count, count), w32(people_cell, table), w32(cursor_cell, cursor0), w32(salt_cell, *residue + limit * 600)};
        for (unsigned k = 0; k < count; ++k) {
            memory.push_back(w32(table + k * 0x70 + 0x14, details));
            memory.push_back(w8(table + k * 0x70 + 0x62, 11));
            memory.push_back(w8(table + k * 0x70 + 0x67, limit));
        }
        append(memory, {w8(details + 0x2f, 20), w8(details + 0x44, 3), w32(holder + 4, 0), w32(contract + 0x50, flags), w8(record + 0x15, 1)});
        cases.push_back({.entry = 0x1013cd10, .registers = with_saved(with_leftovers({{2, program_toc}})), .memory = std::move(memory),
                         .label = "window flags " + hex(flags) + ", limit " + std::to_string(limit) + ", zero at " + std::to_string(zero_at), .answers = {{0x10082f20, holder}, {0x10003dc0, 0}, {0x103d4390, record}, {0x10187680, 0},
                         {0x100d9580, 0}, {0x100d9520, 0}, {0x10082f90, contract}, {0x10007a50, 0}, {0x1077b770, 0x1234}}, .clear_fpscr = true});
    };
    for (const std::uint32_t flags : {0x8000u, 0x30000u, 0x7800u, 0x38000u, 0x7f800u, 0x10000u, 0x20000u, 0x800u, 0x4000u, 0u})
        for (const std::uint32_t limit : {1u, 2u, 3u, 4u, 5u, 9u})
            for (const int zero_at : {-1, 0, 1, 2}) push(flags, limit, zero_at);
}

// 0x1013cd10: the window of people. The window's start is one draw below the people left after the window; the cursor and salt vary it. Every callee runs for real.
GAME_UNIT_CASES("middle_window") {
    const auto people_count = scenario.toc(-0x7be4);
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90);
    const auto start = scenario.toc(-0x7b8c), end = scenario.global(-0x7b88);
    const auto here = scenario.r32(cursor_cell);
    const auto count_now = scenario.r32(people_count);
    const auto push = [&](const std::string& label, std::uint32_t count, std::uint32_t cursor, std::uint32_t salt, std::vector<std::uint32_t> reseeds = {0x1234}) {
        std::vector<Write> memory;
        memory.push_back(w32(people_count, count));
        memory.push_back(w32(cursor_cell, cursor));
        memory.push_back(w32(salt_cell, salt));
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers;
        for (const auto value : reseeds) answers.emplace_back(0x1077b770, value);
        answers.emplace_back(0x10007a50, 0);  // the person's removal reaches the volume queries of the host
        cases.push_back({.entry = 0x1013cd10, .registers = with_saved(with_leftovers({{2, program_toc}})), .memory = std::move(memory), .label = "window " + label,
                         .answers = std::move(answers), .clear_fpscr = true});
    };
    // Counts below the people the table holds (the window and its start stay inside the table); 249, 250 and 251 are the counts around one person per 250.
    for (const std::uint32_t count : {249u, 250u, 251u, 500u, 2000u, 20000u, count_now})
        for (const std::uint32_t salt : {0u, 1u, 77u, 0x7fffu, 0xfffeu, 0x1234u})
            push("people " + std::to_string(count) + ", salt " + hex(salt), count, here, salt);
    for (const std::uint32_t salt : {0x1234u, 0x0u, 0xffffu, 0x3u}) push("cursor at the end, reseed " + hex(salt), count_now, end - 2, 7, {salt});
    push("cursor at the start", count_now, start, 0);
    push("cursor in the middle", count_now, start + 2 * ((end - start) / 4), 5);
    // The window is one person's: the count where count - (count / 250 + 1) is 0 is not reachable for a positive count/250; a count of 0 gives -1 below 0.
    push("no people", 0, here, 3);
    push("one person", 1, here, 3);
}

// 0x10119530: the game driver, a loop the original never leaves: each case ends it at the nth event pump (the exit of the original, Case::exits). Every generated callee
// is answered (the scripts below), the unit's own rewritten routines it calls (the splash, the competitions' notice, the schedule, the ranking history, the news
// review, the club and people passes) run for real on both sides, with their callees answered by the same script; the date routines are poked to write the dates
// their result buffers hold. The registers the driver holds at each call are compared by the call trace (they are what 0x1011c330's, 0x10131070's and the others'
// prologues save, which NATIONAL_TEAMS, HOST_COUNTRY and the import glue read); a case on a pass at phase 2 also checks the three words NATIONAL_TEAMS reads.
GAME_UNIT_CASES("middle_driver") {
    const auto date = scenario.toc(-0x7b80), phase = scenario.toc(-0x79ec), last_date = scenario.toc(-0x7434), last_phase = scenario.toc(-0x7438);
    const auto monthly = scenario.toc(-0x7448), announce = scenario.toc(-0x743c);
    const auto humans = scenario.toc(-0x7a54), people_count = scenario.toc(-0x7be4), club_count = scenario.toc(-0x7b50);
    const auto second_date = scenario.toc(-0x79e8), notice = scenario.toc(-0x7430), raised = scenario.toc(-0x7a68), state = scenario.toc(-0x7990);
    const auto gate = scenario.toc(-0x797c), gate_cell = scenario.toc(-0x7978);
    const auto screens = scenario.toc(-0x7bb0), constants_cell = scenario.toc(-0x7bb8);
    const auto sp = scenario.sp();
    const auto frame = sp - 0xc0;
    const auto year = scenario.u16(date + 2);
    const auto day0 = std::int16_t(scenario.u16(date));
    const auto people = scenario.global(-0x7be0);
    const auto object = scratch_base + 0x20000, human_object = scratch_base + 0x30000, screens_flags = scratch_base + 0x40000;
    (void)constants_cell;
    (void)screens_flags;
    struct Drive {
        std::uint32_t first = 1, alloc = 0xffffffffu /* the scratch object */, phase = 0, last_phase = 0xff, rescale = 0;
        bool same_date = false, announce = false, monthly = false, humans = false, gate = false;
        std::int32_t day = 0 /* relative to the career's */, loops = 2;
        std::uint32_t people = 600, clubs = 4, human_count = 2;
        std::uint32_t notice = 0, raised = 0;
        std::int32_t second = 100;                 // the milestone date, relative to today
        std::uint32_t human_state = 1 /* 103660b0's answer */, state_answer = 0, review_answers = 1;
        bool saved_registers = false;
        std::int32_t later = 1;                    // the date 25 days after the second date, relative to today
        std::int32_t wrap_years = 0;               // the date after the phase wraps, in years from today's
        std::int32_t absolute_day = -100000;       // today's day itself (below -99999: the career's plus `day`)
        std::uint32_t salt = 0xffffffffu;          // the pooled generator's salt (none: the career's)
        std::uint32_t stop = 0;                    // end the run at the first dispatch of this entry instead
    };
    const auto push = [&](const std::string& label, const Drive& d) {
        std::vector<Write> memory;
        const std::int32_t today = d.absolute_day > -99999 ? d.absolute_day : day0 + d.day;
        append(memory, put_date(date, today, year));
        for (unsigned k = 0; k < 3; ++k) {
            memory.push_back(w32(scratch_base + 0x9000 + 0x100 * k, 100 + 60 * k));
            memory.push_back(w32(scratch_base + 0x9000 + 0x100 * k + 4, 50 + 30 * k));
        }
        memory.push_back(w32(scenario.toc(-0x746c), 640));
        memory.push_back(w32(scenario.toc(-0x7470), 480));
        memory.push_back(w8(scenario.toc(-0x7bac), 0));
        memory.push_back(w32(scenario.toc(-0x7468), 0));
        memory.push_back(w8(phase, d.phase));
        memory.push_back(w8(last_phase, d.same_date ? d.phase : d.last_phase));
        append(memory, put_date(last_date, today + (d.same_date ? 0 : 3), year, 1));
        memory.push_back(w8(monthly, d.monthly));
        memory.push_back(w8(announce, d.announce));
        // The announcements pass over every human in a state other than 1 (the helpers' cases run it on real states).
        if (d.announce)
            for (unsigned k = 0; k < 16 && d.people >= 16; ++k) memory.push_back(w8(scenario.person(d.people - 16 + k) + 0x6b, 0));
        memory.push_back(w32(people_count, d.people));
        memory.push_back(w32(club_count, d.clubs));
        memory.push_back(w8(notice, d.notice));
        memory.push_back(w8(raised, d.raised));
        memory.push_back(w8(state, 1));
        memory.push_back(w8(gate, d.gate));
        memory.push_back(w32(gate_cell, d.gate ? scratch_base + 0x50000 : 0));
        append(memory, put_date(second_date, today + d.second, year));
        if (d.salt != 0xffffffffu) memory.push_back(w32(scenario.toc(-0x7b90), d.salt));
        // The human managers' screen requests: an object whose count (+8) is cleared by the screens' poke; the manager's 16 request halfwords (+0x2c38).
        if (d.humans) {
            memory.push_back(w32(humans, human_object));
            memory.push_back(w32(human_object + 8, d.human_count));
            for (unsigned k = 0; k < 16; ++k) memory.push_back(w16(screens + 0x2c38 + 2 * k, k % 3 == 0 ? 1 : 0));
        } else {
            memory.push_back(w32(humans, 0));
        }
        const auto alloc = d.alloc == 0xffffffffu ? object : d.alloc;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{
            {0x103342b0, d.first}, {0x10715880, 0}, {0x10747080, 0}, {0x10488590, 0}, {0x10338a90, 0}, {0x1073c730, 0}, {0x10773520, alloc}, {0x101cb060, 0}, {0x101cb8d0, 0},
            {0x101cb9d0, 0}, {0x103868c0, 0}, {0x101cb780, 0}, {0x100c6a10, 0xfffffffeu}, {0x103ea840, 0}, {0x10079050, 0}, {0x10700400, 0}, {0x10715b20, d.rescale},
            {0x10433080, 0}, {0x10185410, 0}, {0x100df2d0, 0}, {0x104b3b60, 0}, {0x104364e0, 0}, {0x1011c330, 0}, {0x1049d430, 0}, {0x102abbc0, 0}, {0x103568e0, 0},
            {0x10357d30, 0}, {0x100fa6e0, 0}, {0x102d8920, 0}, {0x102dabb0, 0}, {0x103d0950, 0}, {0x102d86c0, 0}, {0x100cae30, 0}, {0x102d15d0, 0}, {0x10370e10, 0},
            {0x10196390, 0}, {0x104af1d0, 0}, {0x10004070, 0}, {0x1070c510, 0}, {0x10109e20, 0}, {0x106fd990, 0}, {0x100edaf0, 0}, {0x10717890, 0},
            {0x10717b20, 0}, {0x10013650, 0}, {0x10311230, 0}, {0x103660b0, d.human_state}, {0x10357cb0, 0}, {0x1036d6e0, 0}, {0x10698f50, 0}, {0x1069e480, 0},
            {0x10716eb0, 0}, {0x10743120, 0}, {0x1034dea0, 0}, {0x1077b770, 0x1234},
            // The splash (three pictures load, no sound player), the competitions' notice, the news review, the schedule, the club and people passes.
            {0x1076fe80, 0}, {0x10746280, scratch_base + 0xb000}, {0x1076b140, 0}, {0x10769460, 0}, {0x1076b7e0, 0}, {0x1076b2f0, scratch_base + 0x9000},
            {0x1076b2f0, scratch_base + 0x9100}, {0x1076b2f0, scratch_base + 0x9200}, {0x10744860, 0x5151}, {0x10744700, 0}, {0x10744c50, 0},
            {0x10746a30, 1000}, {0x10746a30, 3499}, {0x10746a30, 3500}, {0x10746a30, 5000}, {0x10746a30, 7499}, {0x10746a30, 7500},
            {0x10781320, 0}, {0x10489280, 0}, {0x10459b50, 0}, {0x103556e0, d.review_answers}, {0x101c7370, 0}, {0x1073afc0, 0x40}, {0x1073b0b0, 5}, {0x102cd8b0, 0},
            {0x10147e70, 0}, {0x102ce710, 0}, {0x1001dae0, 0}, {0x10715880, 0}, {0x107156f0, 0}, {0x100df260, 0}, {0x10370db0, 0}, {0x1036ff60, 0}, {0x10011bd0, 0},
            {0x10302b20, 0}, {0x100fcfd0, 0}, {0x103861e0, 0}, {0x10727890, 0}, {0x104a0ab0, 0}, {0x104646d0, 0}, {0x10082f20, 0}, {0x10082f90, 0}, {0x1037fa70, 0},
            {0x100d9520, 0}, {0x100d9580, 0}, {0x1037fa80, 0}, {0x1037f7d0, 0}, {0x100d3570, 0}, {0x10003dc0, 0}, {0x103d4390, 0}, {0x10187680, 0},
            {0x10007a50, 0}, {0x100ea600, 0}, {0x100eb5e0, 0}};
        // The date routines write their result buffers: the driver's (frame + 0x50: the date after the phase wraps; frame + 0x58: 25 days after the second date) and the
        // schedule's (its frame is 0x180 below the driver's: + 0x58 and + 0x40).
        std::vector<Write> dates = put_date(frame + 0x50, today + 1, year + d.wrap_years, 2);
        append(dates, put_date(frame + 0x58, today + d.later, year, 4));
        for (const auto at : {frame - 0x180 + 0x58, frame - 0x180 + 0x40}) append(dates, put_date(at, today + 1, year, 1));
        std::vector<Case::Poke> pokes{{0x10717890, dates}, {0x10717b20, dates}, {0x1073c730, {w32(human_object + 8, 0)}},
                                      {0x10781320, {w32(frame - 0x50 + 0x14, program_toc), w32(frame - 0xa0 + 0x14, program_toc), w32(frame - 0x180 + 0x14, program_toc)}}};
        Case item{.entry = 0x10119530, .registers = with_saved(with_leftovers({{2, program_toc}})), .memory = std::move(memory), .label = "driver " + label,
                  .answers = std::move(answers), .pokes = std::move(pokes), .exits = {{0x10716eb0, d.loops}}, .clear_fpscr = true,
                  // The daily pass over the people stays answered (it was before it became a draft): its draft runs develop's C++, whose
                  // callees go through the dispatcher on the rewrite's side only, where this case's answers would reach them alone.
                  .answered_checked = {0x1011c330}};
        if (d.first == 0) item.exits.clear();
        if (d.stop != 0) {
            item.exits = {{d.stop, 1}};
        }
        // NATIONAL_TEAMS reads three stale words beside the dates it makes: the r15 (the end of the people the pass walked), r17 and r19 that the schedule's prologue
        // saved of the driver (the stack contract).
        if (d.saved_registers) {
            // The run ends where NATIONAL_TEAMS is entered: the words are what it reads (later frames of the pass overwrite them).
            item.exits = {{0x102abbc0, 1}};
            item.verify = [=](State& s) {
                return s.memory.read<4>(frame - 0x44) == people + d.people * 0x70 && s.memory.read<4>(frame - 0x3c) == 0x0b1c2d11u && s.memory.read<4>(frame - 0x34) == 0x0b1c2d13u;
            };
        }
        cases.push_back(std::move(item));
    };
    push("the first query fails", {.first = 0});
    push("a pass, phase 0", {.phase = 0});
    push("a pass, phase 1", {.phase = 1});
    push("a pass, phase 2", {.phase = 2, .saved_registers = true});
    push("the same date and phase: the pass is skipped", {.phase = 1, .same_date = true});
    push("the same date, another phase", {.phase = 1, .last_phase = 0});
    push("announcements on", {.phase = 0, .announce = true});
    push("human screens requested", {.phase = 0, .humans = true});
    push("human screens requested, one request", {.phase = 1, .humans = true, .human_count = 1});
    push("the allocation fails", {.phase = 0, .alloc = 0});
    push("phase 2, the rescale asked", {.phase = 2, .rescale = 1});
    push("phase 2, the rescale answer is 0x10001 (a halfword)", {.phase = 2, .rescale = 0x10001});
    push("phase 2 with no people", {.phase = 2, .people = 0});
    push("phase 2 with one person", {.phase = 2, .people = 1});
    for (const std::int32_t day : {0, 80, 173, 250, 1, 79, 81, 249, 30, 60, 90})
        push("phase 2, day " + std::to_string(day), {.phase = 2, .absolute_day = day});
    push("phase 2, day 79 (a month starts: the ranking history sorts)", {.phase = 2, .absolute_day = 79});
    push("phase 2, the gate on", {.phase = 2, .gate = true});
    push("phase 2, the milestone notice on, the second date long past", {.phase = 2, .notice = 1, .second = -40});
    push("phase 2, the notice on, the second date today", {.phase = 2, .notice = 1, .second = 0});
    push("phase 2, the notice on, the second date ahead, 25 days on is today", {.phase = 2, .notice = 1, .second = 10, .later = 0});
    push("phase 2, the notice on, the second date ahead, 25 days on is tomorrow", {.phase = 2, .notice = 1, .second = 10, .later = 1});
    push("phase 2, the notice on, the flag already raised", {.phase = 2, .notice = 1, .raised = 1, .second = -40});
    push("phase 2, the notice off", {.phase = 2, .notice = 0, .second = -40});
    push("phase 2, a year on at the wrap (the third pass sees a new year)", {.phase = 2, .wrap_years = 1, .loops = 3});
    push("phase 2, two passes", {.phase = 2, .loops = 3});
    push("three passes from phase 0", {.phase = 0, .loops = 4});
    push("the monthly pass, no clubs", {.phase = 2, .monthly = true, .clubs = 0});
    for (const std::uint32_t salt : {0u, 1u, 7u, 69u, 100u, 0xffffu})
        for (const std::uint32_t human_state : {0u, 1u, 0x100u})
            push("the monthly pass, salt " + hex(salt) + ", human answer " + hex(human_state), {.phase = 2, .monthly = true, .clubs = 30, .human_state = human_state, .salt = salt});
    push("the monthly byte set, not at the wrap", {.phase = 1, .monthly = true, .clubs = 30});
    push("review answers 0", {.phase = 0, .review_answers = 0});
}

// 0x10131520 as the driver calls it: the sort's comparator is the import glue, answered here (every comparison "equal"), which the helpers' own cases never do.
GAME_UNIT_CASES("middle_ranking_glue") {
    const auto date = scenario.toc(-0x7b80), starts = scenario.toc(-0x7460);
    const auto guard = program_toc - 0x3956, fresh = program_toc - 0x3955;
    for (const unsigned month : {0u, 3u, 11u})
        for (const std::uint32_t answer : {0u, 1u, 0xffffffffu})
            cases.push_back({.entry = 0x10131520, .registers = {{2, program_toc}},
                             .memory = {w8(guard, 1), w8(fresh, 0), w16(date, scenario.u16(starts + 2 * month))},
                             .label = "ranking, glue answers " + hex(answer) + ", month " + std::to_string(month), .answers = {{0x10781320, answer}}, .clear_fpscr = true});
}
}
