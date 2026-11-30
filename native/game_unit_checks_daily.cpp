// Cases of 0x1011c330 (game_unit_daily*.cpp): the helpers of game_unit_checks_daily.hpp and the loop section's own cases.
#include "game_unit_checks_daily.hpp"
#include <random>

namespace cm::aot::game_unit_checks::daily_cases {
std::vector<unsigned> visited(const Scenario& scenario) {
    std::vector<unsigned> found;
    const auto contracts = scenario.global(-0x7b9c);
    for (unsigned index = 0; index + 1 < scenario.people(); ++index) {
        const auto person = scenario.person(index);
        if (scenario.r32(person + person_at::active) == 0) continue;
        if ((scenario.u8(contracts + scenario.r32(person + person_at::id) * 0x64 + 0xc) >> 2 & 3) == 2) continue;
        found.push_back(index);
    }
    return found;
}

Pool pool(const Scenario& scenario) {
    return {scenario.toc(-0x7b84), scenario.toc(-0x7b90), scenario.toc(-0x7b8c), scenario.global(-0x7b88)};
}

std::vector<Write> cursor_back(const Scenario& scenario, std::uint32_t back) {
    const auto cells = pool(scenario);
    return {w32(cells.cursor_cell, cells.end - 2 * back)};
}

std::vector<Write> samples(const Scenario& scenario, std::uint32_t seed, std::uint32_t salt) {
    const auto cells = pool(scenario);
    std::mt19937 random(seed);
    std::vector<Write> writes{w32(cells.salt_cell, salt)};
    for (auto at = cells.start; at <= cells.end; at += 2) writes.push_back(w16(at, random()));
    return writes;
}

std::vector<Write> constant_samples(const Scenario& scenario, std::uint32_t value, std::uint32_t salt) {
    const auto cells = pool(scenario);
    std::vector<Write> writes{w32(cells.salt_cell, salt)};
    for (auto at = cells.start; at <= cells.end; at += 2) writes.push_back(w16(at, value));
    return writes;
}

std::vector<Write> through(const Scenario& scenario, unsigned last) {
    return {w32(scenario.toc(-0x7be4), last + 2)};
}

std::vector<Write> skipping(const Scenario& scenario, unsigned from, unsigned to) {
    std::vector<Write> writes;
    for (auto index = from; index < to; ++index)
        if (scenario.r32(scenario.person(index) + person_at::active) != 0) writes.push_back(w32(scenario.person(index) + person_at::active, 0));
    return writes;
}

Case walk(std::string label, std::vector<Write> memory) {
    return Case{.entry = entry, .registers = {{2, toc_base}}, .memory = std::move(memory), .label = std::move(label), .answers = {file_answer, archive_answer}};
}

Case window(const Scenario& scenario, unsigned last, std::string label, std::vector<Write> memory,
            std::vector<std::pair<std::uint32_t, std::uint32_t>> answers) {
    Case item{.entry = entry, .registers = {{2, toc_base}}, .memory = through(scenario, last), .label = std::move(label), .answers = std::move(answers)};
    append(item.memory, memory);
    return item;
}
}

using namespace cm::aot::game_unit_checks;
using namespace cm::aot::game_unit_checks::daily_cases;

// The loop section (game_unit_daily_loop.cpp): the walk's ends, the filter, the contract and club lookups, the day's test and the
// branch into the body; and, for every section, whole walks with the pool's cursor and samples moved.
GAME_UNIT_CASES("daily loop") {
    const auto seen = visited(scenario);
    if (seen.size() < 700) return;
    const auto contracts = scenario.global(-0x7b9c);
    const auto row = [&](unsigned index) { return contracts + scenario.r32(scenario.person(index) + person_at::id) * 0x64; };
    const auto date = scenario.toc(-0x7b80);
    // People before index 652 (ref-week's first one whose club appearances read the archive file): players with a club, and staff.
    std::vector<unsigned> players, staff;
    for (const auto index : seen) {
        if (index >= 652) break;
        const auto person = scenario.person(index);
        if (scenario.r32(person + person_at::player) != 0 && scenario.r32(person + person_at::club) != 0) players.push_back(index);
        else if (scenario.r32(person + person_at::player) == 0) staff.push_back(index);
    }
    if (players.size() < 8 || staff.empty()) return;
    // The walk's ends: no person visited (count 1, count 0), the first person only, and the whole table (the loop's end sorts the
    // progress table: s7 asks for it in a whole walk).
    cases.push_back(window(scenario, unsigned(-1), "daily count 1"));
    cases.push_back(Case{.entry = entry, .registers = {{2, toc_base}}, .memory = {w32(scenario.toc(-0x7be4), 0)}, .label = "daily count 0",
                         .answers = {file_answer}});
    cases.push_back(window(scenario, 0, "daily first person"));
    cases.push_back(walk("daily whole table"));
    for (unsigned n = 0; n < 4; ++n) {
        const auto index = players[n * players.size() / 4];
        const auto person = scenario.person(index);
        const auto id = scenario.r32(person + person_at::id);
        const auto tag = " #" + std::to_string(index);
        // The filter: +0xc cleared, the contract row's kind 0..3 (2 is skipped).
        cases.push_back(window(scenario, index, "daily inactive" + tag, {w32(person + person_at::active, 0)}));
        for (const std::uint32_t kind : {0u, 1u, 2u, 3u})
            cases.push_back(window(scenario, index, "daily kind " + std::to_string(kind) + tag, {w8(row(index) + 0xc, (scenario.u8(row(index) + 0xc) & ~0xcu) | kind << 2)}));
        // The lookups: no player record (the arm at 0x1012f430), no club word, the club row not in use; no contract (0x10082f20
        // answered 0 for the one person visited) with jobs 5, 12 and another.
        cases.push_back(window(scenario, index, "daily no record" + tag, {w32(person + person_at::player, 0)}));
        cases.push_back(window(scenario, index, "daily no club word" + tag, {w32(person + person_at::club, 0)}));
        cases.push_back(window(scenario, index, "daily club not in use" + tag, {w32(scenario.r32(person + person_at::club) + 0x2c, 0)}));
        for (const std::uint32_t job : {5u, 12u, 7u}) {
            auto item = window(scenario, index, "daily no contract job " + std::to_string(job) + tag, {w8(person + person_at::job, job)}, {file_answer, {0x10082f20, 0}});
            append(item.memory, skipping(scenario, 0, index));
            cases.push_back(item);
        }
        // The day's test: the cycle's three days (the id modulo 365, plus 120, plus 240), day 0 (with the id's remainder of 7), the
        // record's halfword +0xa at the 4750 edge, the club's competition pointer cleared and its table slot cleared.
        // A moved date changes what every callee computes from it, so these visit the one person (the people before are skipped).
        const auto alone = [&](std::string label, std::vector<Write> memory) {
            append(memory, skipping(scenario, 0, index));
            return window(scenario, index, std::move(label), std::move(memory));
        };
        const auto cycle = std::int32_t(id) % 365;
        for (const std::int32_t plus : {0, 120, 240, 1})
            cases.push_back(alone("daily cycle day +" + std::to_string(plus) + tag, {w16(date, std::uint32_t((cycle + plus) % 365))}));
        cases.push_back(alone("daily day 0" + tag, {w16(date, 0)}));
        for (const std::uint32_t value : {0x128du, 0x128eu})
            cases.push_back(window(scenario, index, "daily reputation " + hex(value) + tag, {w16(scenario.r32(person + person_at::player) + 0xa, value)}));
        const auto club = scenario.r32(person + person_at::club);
        cases.push_back(window(scenario, index, "daily no competition" + tag, {w32(club + 0x30, 0)}));
        if (const auto competition = scenario.r32(club + 0x30); competition != 0)
            cases.push_back(window(scenario, index, "daily competition slot cleared" + tag,
                                   {w32(scenario.global(-0x7b5c) + scenario.r32(competition) * 4, 0)}));
        // A competition without its statistics object (+8): the reference skips 0x10459b50 at 0x10122b68 (found in a career, 2026-11-30).
        if (const auto competition = scenario.r32(club + 0x30); competition != 0)
            if (const auto object = scenario.r32(scenario.global(-0x7b5c) + scenario.r32(competition) * 4); object != 0)
                cases.push_back(window(scenario, index, "daily competition stats null" + tag, {w32(object + 8, 0)}));
        // The branch on the contract row's level byte.
        for (const std::uint32_t level : {0u, 0x31u, 0x32u, 0xffu})
            cases.push_back(window(scenario, index, "daily level " + hex(level) + tag, {w8(row(index) + 0xa, level)}));
    }
    // Day 0 for people whose id is and is not a multiple of 7, staff people (the arm without a record).
    for (unsigned n = 0, found = 0; n < players.size() && found < 4; ++n)
        if (const auto id = scenario.r32(scenario.person(players[n]) + person_at::id); (id % 7 == 0) == (found % 2 == 0)) {
            auto memory = skipping(scenario, 0, players[n]);
            memory.push_back(w16(date, 0));
            cases.push_back(window(scenario, players[n], "daily day 0 id " + std::to_string(id), memory));
            ++found;
        }
    for (unsigned n = 0; n < staff.size() && n < 4; ++n) cases.push_back(window(scenario, staff[n], "daily staff #" + std::to_string(staff[n])));
    // The progress table's sort at the loop's end (develop builds the table on its first call, so the rows are poked, not the table): rows
    // whose limit (+6) lies below the sorted value they receive are held to it; a negative limit tells signed from unsigned.
    const auto rows = scenario.global(-0x7b38), count = scenario.global(-0x74d4);
    if (rows != 0 && count != 0) {
        std::vector<Write> low, mixed;
        for (std::uint32_t n = 0; n < count && n < 64; ++n) {
            low.push_back(w16(rows + 0x48 * n + 6, 0x8000));
            mixed.push_back(w16(rows + 0x48 * n + 6, n % 2 ? 1 : 0xfff0));
        }
        cases.push_back(walk("daily sort limits lowest", low));
        cases.push_back(walk("daily sort limits mixed", mixed));
    }
    // For every section: whole walks with the cursor moved (each refill falls at another draw site) and with the pool's samples set.
    const auto cells = pool(scenario);
    const auto size = (cells.end - cells.start) / 2 + 1;
    for (std::uint32_t n = 0; n < 24; ++n) cases.push_back(walk("daily cursor " + std::to_string(n), cursor_back(scenario, n * (size / 24) + n % 7)));
    for (const std::uint32_t value : {0u, 1u, 0xffffu, 0x7fffu}) cases.push_back(walk("daily samples all " + hex(value), constant_samples(scenario, value, 0)));
    for (std::uint32_t seed = 1; seed <= 4; ++seed) cases.push_back(walk("daily samples seed " + std::to_string(seed), samples(scenario, seed, seed * 0x1111)));
}
