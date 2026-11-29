// GAME.CPP block `develop`: cases for 0x10131e10, the daily development of one person (game_unit_develop.cpp). The records are the career's own: real people with a
// player record and a club, and their clubs, competitions, staff, the statistics object and the injury manager; the callees (DATABASE, INJURY, PLAYER_STATS, MATCH_MAN,
// HUMAN_MANAGER, NEWS, AWOL, the contract manager, the generated 0x102fd640 and 0x100eba60) run on both sides as generated bodies (the checks leave the other units'
// hooks off) and the contract manager's 0x10082f90 may be answered with a scratch contract. A case changes bytes of the person (age, character bytes), its record (the
// attribute bytes the peak age reads, years, level, ability, limit, ratings), its club (reputation, flag byte, links) and the injury manager's condition of the person, and
// sets the pooled generator's cursor, salt and samples (`Setup::samples` are what the draws read in order; `cursor_back` samples before the pool's end the refill falls at
// that draw), so that each draw site, its refill and the tests that depend on the draws and the data are reached; the refill 0x1077b770 is answered with a list. Some cases
// force the first-call table build (the unit's guard bytes) and the missing record's assertion. The routine runs to its end on both sides (pass A and B were written
// while the part not yet written ran as the generated body, so each pass was compared by what that tail did with the state it received; pass C is the last part).
//
// Environment, for searches and coverage (never needed by the tests): CM_GAME_UNIT_TRACE_ALL=1 traces every case (the checker traces a sample), then `--show-sites` and
// .local/rewrites/game_unit/big/sites.py count the call sites reached; CM_GAME_UNIT_DEVELOP_ALL=1 makes one case of every developable person.
//
// Part B's cases (the branch on the rate of progress f30): the table of steps (the halfwords the rate and the step limit index) is poked to constants or to random values
// so that the step limit r20 and the rate r14 at B's entry are known (r20 = max(step, -8); a value above 21845 makes the draws below three times it take their large arm,
// whose second level 0x10119e90 the call trace pairs), the ages and the peak-age bytes of the record put f30 in each of its three ranges, and the record's bytes B reads
// and writes (the ratings, the level and the years), the person's ambition, the club's flag byte and the row of the record in the table the cell -0x7a7c leads to are set
// to their edges.
//
// Part C's cases (the ageing by age band, from age 30): the person's age over 29 in each of its four bands (30-32, 33-34, 35-37, 38 and over), the record's attribute bytes
// +0x0f..+0x15 at 20, the ability (+4) around 50 and 100, the ambition and the bytes +0x44, the ratings at +0x1b +0x1d +0x1e +0x2e +0x34 +0x36 +0x39 +0x3c +0x3d and the level
// at the edges of the thresholds C tests (the passes before C move them too, so the setups are many), samples that are all one value (every draw modulo m and every test of a
// draw comes out the same way in turn), and sweeps of the cursor from 0 to 130 so that the refill falls at each of C's 58 draws in turn (the draws before C take about 70).
#include "game_unit_checks.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <random>

namespace cm::aot::game_unit_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90;
std::vector<std::pair<unsigned, std::uint32_t>> registers_for_develop(std::uint32_t person) {
    std::vector<std::pair<unsigned, std::uint32_t>> registers{{2, program_toc}, {3, person}, {4, 0x44444444}, {5, 0x55555555}, {6, 0x66666666}, {7, 0x77777777},
                                                              {8, 0x88888888}, {9, 0x99999999}, {10, 0xaaaaaaaa}};
    for (unsigned n = 13; n <= 31; ++n) registers.emplace_back(n, 0x0b1c2d00u + n);
    return registers;
}
// People who are injured in the ref-week snapshot (found with CM_GAME_UNIT_DEVELOP_ALL=1: the rewrite's injured-section trace over every developable person; 222 of 4,921): the
// injury branches of the routine need them. Other snapshots just have none of them in their candidates.
constexpr std::uint32_t injured_in_ref_week[] = {0x21ffab30, 0x21ffee90, 0x22005100, 0x22007780, 0x2200d0c0, 0x22010c40, 0x22013800, 0x22017000, 0x2201b600, 0x2201d5f0, 0x2201f500, 0x22021560, 0x22025cb0, 0x22029d70, 0x2202c5b0, 0x2202d880, 0x22031010, 0x22033070, 0x22037130, 0x22039430, 0x2203d330, 0x22042570, 0x220472e0, 0x220485b0, 0x2204eeb0, 0x220511b0, 0x22056310, 0x2205c740, 0x2205fb50, 0x220665a0, 0x2206aac0, 0x2206d290, 0x2206e1e0, 0x22075d40, 0x2207a490, 0x22083d40, 0x22087230, 0x2208a950, 0x2208e070, 0x2208fab0, 0x220932b0, 0x22096b20, 0x2209cd20, 0x220a2a50};
struct Setup {
    std::uint32_t person = 0;
    unsigned age = 24;                       // the low byte of the halfword at +0x5c (a signed byte)
    std::vector<Write> tweaks;               // writes to the person, its record and its club
    std::int32_t cursor_back = 20;           // the cursor sits this many samples before the pool's last (0: at it, so the first draw refills)
    std::uint32_t salt = 0;
    std::vector<std::uint32_t> reseeds{0x1234};
    std::vector<std::uint32_t> samples;     // the pool's samples as the routine's draws read them in order (empty: the career's own); the salt then is `salt`
    bool fresh_tables = false;               // the first call's table build
    bool no_record = false;                  // the missing record's assertion
    bool no_club = false;
    std::uint32_t contract = 0;              // a scratch contract answered for 0x10082f90 (a record the contract review needs: +0x38, +0x44, +0x45), or 0
    std::string label;
};
}

GAME_UNIT_CASES("develop") {
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90), start = scenario.toc(-0x7b8c), end = scenario.global(-0x7b88);
    // The people who can be developed: a player record (+0x14) and a club (+0x24), outside the last sixteen (the human managers).
    std::vector<std::uint32_t> candidates;
    for (unsigned i = 0; i + 16 < scenario.people(); ++i)
        if (scenario.r32(scenario.person(i) + 0x14) != 0 && scenario.r32(scenario.person(i) + 0x24) != 0) candidates.push_back(scenario.person(i));
    if (candidates.empty()) return;
    // The people of the human managers' clubs (the last sixteen people are the managers): the contract review's news question (0x102cdbf0) is on for their clubs only.
    std::vector<std::uint32_t> human_clubs, managed;
    for (unsigned i = scenario.people() > 16 ? scenario.people() - 16 : 0; i < scenario.people(); ++i)
        if (const auto club = scenario.r32(scenario.person(i) + 0x24); club != 0) human_clubs.push_back(club);
    for (const auto person : candidates)
        if (std::ranges::find(human_clubs, scenario.r32(person + 0x24)) != human_clubs.end()) managed.push_back(person);
    std::vector<std::uint32_t> injured;
    for (const auto person : injured_in_ref_week) if (std::ranges::find(candidates, person) != candidates.end()) injured.push_back(person);
    const auto build = [&](const Setup& p) {
        std::vector<Write> m = p.tweaks;
        m.push_back(w16(p.person + 0x5c, p.age));
        if (p.no_record) m.push_back(w32(p.person + 0x14, 0));
        if (p.no_club) m.push_back(w32(p.person + 0x24, 0));
        if (p.fresh_tables) m.push_back(w8(program_toc - 0x3957, 1));
        m.push_back(w32(cursor_cell, end - 2 * std::uint32_t(p.cursor_back)));
        m.push_back(w32(salt_cell, p.salt));
        // The j-th draw reads the sample at cursor + 2 (j + 1) while that stays within the pool; the draw after that refills and reads from the first sample on.
        for (std::size_t j = 0; j < p.samples.size(); ++j) {
            const auto back = std::size_t(p.cursor_back);
            const auto at = j < back ? end - 2 * std::uint32_t(back) + 2 * std::uint32_t(j + 1) : start + 2 * std::uint32_t(j - back);
            m.push_back(w16(at, p.samples[j]));
        }
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers;
        if (p.contract != 0) answers.emplace_back(0x10082f90, p.contract);
        for (const auto r : p.reseeds) answers.emplace_back(0x1077b770, r);
        std::string label = "develop " + p.label + " person " + hex(p.person) + " age " + std::to_string(p.age) + " salt " + hex(p.salt) + " cursor " +
                            std::to_string(p.cursor_back) + (p.fresh_tables ? " fresh" : "") + (p.no_record ? " no-record" : "") + (p.no_club ? " no-club" : "");
        // CM_GAME_UNIT_TRACE_ALL=1 traces every case (the checker traces the first few and every 64th, and every case with a poke): an empty poke on the refill is enough.
        std::vector<Case::Poke> pokes;
        if (std::getenv("CM_GAME_UNIT_TRACE_ALL")) pokes.push_back({0x1077b770, {}});
        cases.push_back({.entry = 0x10131e10, .registers = registers_for_develop(p.person), .memory = std::move(m), .label = std::move(label), .answers = std::move(answers),
                         .pokes = std::move(pokes), .clear_fpscr = true});
    };
    // CM_GAME_UNIT_DEVELOP_ALL=1 (a search, not a check): one case for every developable person, to find the ones a state-dependent branch needs (an injury).
    if (std::getenv("CM_GAME_UNIT_DEVELOP_ALL")) {
        for (const auto person : candidates) {
            Setup p;
            p.person = person;
            p.label = "all";
            build(p);
        }
        return;
    }
    std::mt19937 random(0x5eed1e10);
    const auto pick = [&](auto values) { return values[random() % values.size()]; };
    const std::vector<unsigned> ages{15, 17, 19, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 33, 35, 38, 41, 42, 44, 46, 50};
    const std::vector<std::uint32_t> salts{0, 1, 17, 4001, 0xffff, 0x3039, 0xfff0, 0x7fffffff, 0x80000000u, 0x1f40, 0x2710, 0x12345};
    const std::vector<std::uint32_t> reseeds{0x1234, 0, 0xffff, 0x77, 0x8000, 0x4321};
    const std::vector<std::int32_t> backs{20, 20, 20, 0, 1, 2, 3, 4, 5, 6, 8, 10, 13, 17, 21, 26, 31, 40};
    const std::vector<std::uint32_t> bytes{0, 1, 2, 3, 5, 6, 9, 10, 11, 12, 14, 15, 16, 19, 20, 0x7f, 0x80, 0xfb, 0xff};
    const std::vector<std::uint32_t> halves{0, 1, 2, 5, 8, 12, 50, 51, 100, 1000, 0x1483, 0x1a5f, 0x109b, 0x1194, 0x2ee0, 0x7fff, 0x8000, 0xff00, 0xfffb, 0xffff};
    // A random setup: the character bytes, the attribute bytes the peak age reads, the record's years/level/ability/limit/ratings, the club's reputation and flag byte.
    // Samples that make the tests of the routine's draws come out both ways: many zeros (every `% n == 0` and every draw below a limit comes out 0), small values
    // (one, two, three ... below the limits) and arbitrary 16-bit ones.
    const auto random_samples = [&] {
        std::vector<std::uint32_t> values(100);
        const auto zero_share = random() % 4;
        for (auto& v : values) {
            const auto roll = random() % 100;
            v = roll < 20 + 15 * zero_share ? 0 : roll < 60 ? random() % 12 : roll < 80 ? random() % 60 : random() & 0xffff;
        }
        return values;
    };
    const auto random_setup = [&](unsigned ordinal) {
        Setup p;
        p.person = !injured.empty() && random() % 4 == 0 ? pick(injured) : !managed.empty() && random() % 3 == 0 ? pick(managed) : pick(candidates);
        p.age = pick(ages);
        p.salt = pick(salts);
        p.cursor_back = pick(backs);
        p.reseeds = {pick(reseeds), pick(reseeds), pick(reseeds)};
        if (random() % 4 != 0) { p.samples = random_samples(); p.salt = 0; p.reseeds = {0, 0, 0}; }
        const auto record = scenario.r32(p.person + 0x14), club = scenario.r32(p.person + 0x24);
        p.label = "random " + std::to_string(ordinal);
        for (const std::uint32_t offset : {0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u, 0x69u})
            if (random() % 3 == 0) p.tweaks.push_back(w8(p.person + offset, pick(bytes)));
        for (const std::uint32_t offset : {0x0fu, 0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x34u, 0x3cu})
            if (random() % 3 == 0) p.tweaks.push_back(w8(record + offset, offset == 0x0f && random() % 2 ? 0x14 : pick(bytes)));
        for (const std::uint32_t offset : {0x04u, 0x06u, 0x08u, 0x0au, 0x0cu})
            if (random() % 3 == 0) p.tweaks.push_back(w16(record + offset, pick(halves)));
        if (random() % 4 == 0) p.tweaks.push_back(w16(club + 0x1ec, pick(halves)));
        if (random() % 4 == 0) p.tweaks.push_back(w8(club + 0x240, pick(bytes)));
        if (random() % 8 == 0) p.tweaks.push_back(w32(club + 0x30, 0));
        if (random() % 8 == 0) p.tweaks.push_back(w32(club + 0x90, 0));
        if (random() % 8 == 0) p.tweaks.push_back(w32(club + 0x94, 0));
        if (random() % 12 == 0) p.no_club = true;
        // The person's condition (the injury manager's status row, a signed halfword at +0xc of the 0x24-byte row of the person's id): well below, around and above the
        // thresholds the draws compare it with (-500 - a draw below 1000, a draw below 750 plus 750, one below 200 plus 1000, 0x41a).
        if (random() % 2 == 0) {
            const auto rows = scenario.r32(scenario.global(-0x7ba0));
            p.tweaks.push_back(w16(rows + scenario.r32(p.person) * 0x24 + 0x0c,
                                   pick(std::vector<std::uint32_t>{0xf830, 0xfb00, 0xfc18, 0xfe0c, 0, 300, 700, 800, 900, 1000, 1100, 1200, 1500, 2000, 0x7fff})));
        }
        // The contract review's record: +0x38 >> 2 == 2 (0x08..0x0b), then +0x44 negative or +0x45 above 5.
        if (random() % 2 == 0) {
            p.contract = scratch_base + 0x40000;
            p.tweaks.push_back(w8(p.contract + 0x38, pick(std::vector<std::uint32_t>{0x08, 0x09, 0x0a, 0x0b, 0x08, 0x0c, 0x07, 0x88})));
            p.tweaks.push_back(w8(p.contract + 0x44, pick(std::vector<std::uint32_t>{0x80, 0, 6, 0xff, 0x80})));
            p.tweaks.push_back(w8(p.contract + 0x45, pick(std::vector<std::uint32_t>{0, 6, 7, 0x20, 5})));
            p.tweaks.push_back(w16(record + 4, pick(std::vector<std::uint32_t>{0x40, 0x51, 0x60, 0x70, 0x90})));
            p.tweaks.push_back(w16(record + 6, 0x7fff));
        }
        return p;
    };
    for (unsigned i = 0; i < 1100; ++i) build(random_setup(i));
    // A sweep of the cursor over one state: the refill falls at each draw of the path in turn, so each refill site that path reaches is reached with the refill there.
    for (unsigned i = 0; i < 70; ++i) {
        auto p = random_setup(2000 + i);
        p.samples = random_samples();
        p.salt = 0;
        p.reseeds = {0, 0, 0};
        for (std::int32_t back = 0; back <= 56; ++back) {
            p.cursor_back = back;
            p.label = "sweep " + std::to_string(i);
            build(p);
        }
    }
    // Each age against the plain person (no tweaks), with the cursor at several places: the age ranges' branches of every part.
    for (const unsigned age : ages)
        for (const std::int32_t back : {20, 0, 3, 9}) {
            Setup p;
            p.person = candidates[random() % candidates.size()];
            p.age = age;
            p.cursor_back = back;
            p.salt = pick(salts);
            p.label = "age";
            build(p);
        }
    // Past the peak with a long career (the record's years byte 100): the first draw below the years comes out large, so the second, from a double (the limit is ten times the
    // rate of progress), is drawn; the cursor puts the refill at that second draw (the third of the routine).
    for (const unsigned age : {36u, 40u, 45u})
        for (const std::uint32_t years : {100u, 17u, 127u}) {
            Setup p;
            p.person = candidates[(11 + age * 3 + years) % candidates.size()];
            p.age = age;
            p.cursor_back = 2;
            p.samples = std::vector<std::uint32_t>(40, 1);
            p.samples[1] = 50;
            p.salt = 0;
            p.tweaks.push_back(w8(scenario.r32(p.person + 0x14) + 0x34, years));
            p.label = "years";
            build(p);
        }
    // The thresholds the injury draws compare the condition with, at their edges: every sample 0 (so every draw below a limit and every remainder is 0 and the thresholds are
    // -500, 0x2ee and 1000), the condition one below, at and one above each.
    const auto set_condition = [&](Setup& p, std::uint32_t value) {
        const auto rows = scenario.r32(scenario.global(-0x7ba0));
        p.tweaks.push_back(w16(rows + scenario.r32(p.person) * 0x24 + 0x0c, value));
    };
    for (const std::uint32_t value : {0xfe0bu, 0xfe0cu, 0xfe0du, 0x2edu, 0x2eeu, 0x2efu, 999u, 1000u, 1001u, 0x419u, 0x41au, 0x41bu, 1249u, 1250u, 1500u, 0xfa23u, 0xfa24u})
        for (const unsigned age : {19u, 22u, 26u, 28u, 29u, 31u})
            for (const std::int32_t back : {20, 0, 1, 2})
                for (const bool use_injured : {false, true}) {
                    Setup p;
                    p.person = use_injured && !injured.empty() ? injured[(value + age) % injured.size()] : candidates[(value * 7 + age) % candidates.size()];
                    p.age = age;
                    p.cursor_back = back;
                    p.samples = std::vector<std::uint32_t>(100, 0);
                    p.salt = 0;
                    p.reseeds = {0, 0, 0};
                    set_condition(p, value);
                    // A small ability, so that the share of a negative rate (cn(0x4c) times it) can exceed 0.05 of the ability (the second test of that branch).
                    p.tweaks.push_back(w16(scenario.r32(p.person + 0x14) + 4, 3 + 17 * (back + age) % 40));
                    // A peak age of 28 (the record's byte +0x15 at 15 or more), so that a person of 28 or 29 is at or past it and the rate comes out negative.
                    if (age >= 28) p.tweaks.push_back(w8(scenario.r32(p.person + 0x14) + 0x15, 0x14));
                    p.label = "condition";
                    build(p);
                }
    // The club's own standing when its flag byte (+0x240) is 0 (a divisor of the reputation), with a positive rate (a young person), the club's competition link present and
    // absent, and the staff of the club asked (the loop over its slots): the tail of the rate's scaling.
    for (unsigned i = 0; i < 160; ++i) {
        auto p = random_setup(5000 + i);
        p.age = pick(std::vector<unsigned>{16, 17, 18, 19, 20, 21, 22, 23});
        const auto club = scenario.r32(p.person + 0x24);
        p.tweaks.push_back(w8(club + 0x240, i % 2 == 0 ? 0 : pick(bytes)));
        p.tweaks.push_back(w16(club + 0x1ec, pick(halves)));
        if (i % 3 == 0) p.tweaks.push_back(w32(club + 0x30, 0));
        p.label = "standing";
        build(p);
    }
    // The contract review at its table byte's edge (the 100-byte row of the person's id, +0xa, under 10), for the people of the human managers' clubs, a contract answered
    // and the ability above 0x50: the gain against a draw below 20 comes out both ways with small samples.
    for (unsigned i = 0; i < 240 && !managed.empty(); ++i) {
        Setup p;
        p.person = pick(managed);
        p.age = pick(std::vector<unsigned>{17, 19, 21, 23, 25, 27});
        p.cursor_back = pick(backs);
        p.samples = std::vector<std::uint32_t>(100);
        for (auto& v : p.samples) v = random() % 4 == 0 ? random() % 40 : random() % 3;
        p.salt = 0;
        p.reseeds = {0, 0, 0};
        const auto record = scenario.r32(p.person + 0x14);
        p.contract = scratch_base + 0x40000;
        p.tweaks.push_back(w8(p.contract + 0x38, 0x08 + random() % 4));
        p.tweaks.push_back(w8(p.contract + 0x44, 0x80));
        p.tweaks.push_back(w8(p.contract + 0x45, 7));
        p.tweaks.push_back(w16(record + 4, 0x40 + random() % 80));
        p.tweaks.push_back(w16(record + 6, 0x7fff));
        p.tweaks.push_back(w8(scenario.global(-0x7b9c) + scenario.r32(p.person) * 100 + 0xa, i % 2 == 0 ? 9 : 10));
        p.label = "review";
        build(p);
    }
    // Part B (0x10135614..0x10138a00). The table of steps is poked (every halfword to a constant, or each to a random value: the step limit r20 and the rate r14 at B's entry come
    // from it), the record's bytes B reads and writes and the ambition to their edges, the byte at +4 of the person's row in the table the cell -0x7a7c leads to (its signed high
    // nibble is compared with a draw modulo 4 plus 3), the club's flag byte; the ages and the peak bytes put the rate of progress in each of its ranges.
    const auto steps = scenario.toc(-0x5508);
    const auto rows_base = scenario.r32(scenario.global(-0x7a7c) + 0x6328);
    const std::vector<std::uint32_t> step_values{0xfff4, 0xfff8, 0xfffd, 0xffff, 0, 1, 2, 3, 5, 8, 12, 20, 25, 100, 21845, 21846, 0x7fff, 0x8000};
    const std::vector<std::uint32_t> rating_bytes{0, 1, 2, 5, 10, 14, 15, 16, 19, 20, 21, 50, 98, 99, 100, 101, 0x7d, 0x7e, 0x7f, 0x80, 0x83, 0xec, 0xff};
    const std::vector<std::uint32_t> nibble_bytes{0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0, 0xf0, 0x0f, 0xff, 0x8f};
    const std::vector<std::uint32_t> ambitions{0, 1, 3, 5, 6, 10, 15, 20, 0x80, 0xff};
    const auto random_b = [&](unsigned ordinal) {
        auto p = random_setup(ordinal);
        const auto record = scenario.r32(p.person + 0x14), club = scenario.r32(p.person + 0x24);
        p.label = "b " + std::to_string(ordinal);
        p.age = pick(std::vector<unsigned>{15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 35, 38});
        if (random() % 3 == 0) for (unsigned i = 0; i < 13; ++i) p.tweaks.push_back(w16(steps + 2 * i, pick(step_values)));
        else if (random() % 2 == 0) { const auto v = pick(step_values); for (unsigned i = 0; i < 13; ++i) p.tweaks.push_back(w16(steps + 2 * i, v)); }
        for (const std::uint32_t offset : {0x1bu, 0x1du, 0x21u, 0x24u, 0x1eu, 0x2cu, 0x2eu, 0x2fu, 0x34u, 0x36u, 0x39u, 0x3au, 0x3cu, 0x3du, 0x42u, 0x43u, 0x11u})
            if (random() % 3 == 0) p.tweaks.push_back(w8(record + offset, pick(rating_bytes)));
        if (random() % 2 == 0) p.tweaks.push_back(w8(p.person + 0x67, pick(ambitions)));
        if (random() % 2 == 0) p.tweaks.push_back(w8(rows_base + scenario.r32(record) * 8 + 4, pick(nibble_bytes)));
        if (random() % 3 == 0) p.tweaks.push_back(w8(club + 0x240, pick(rating_bytes)));
        if (random() % 4 == 0) p.tweaks.push_back(w8(record + 0x15, 0x14));
        return p;
    };
    for (unsigned i = 0; i < 1500; ++i) build(random_b(7000 + i));
    // The step limit above 21845 (every halfword of the table): the draws below three times it take their large arm, whose second level is the pooled draw 0x10119e90; the
    // young person puts f30 above cn(3), and the samples are small and arbitrary ones so that the draw modulo 2 that scales one of the limits comes out odd as well as even.
    for (unsigned i = 0; i < 400; ++i) {
        auto p = random_b(9000 + i);
        p.age = pick(std::vector<unsigned>{15, 16, 17, 18, 19, 20, 21});
        const auto v = pick(std::vector<std::uint32_t>{21846, 22000, 30000, 0x7fff, 0x7fff, 21846});
        for (unsigned j = 0; j < 13; ++j) p.tweaks.push_back(w16(steps + 2 * j, v));
        p.samples = random_samples();
        p.salt = 0;
        p.reseeds = {0, 0, 0};
        p.cursor_back = pick(backs);
        p.label = "b-large " + std::to_string(i);
        build(p);
    }
    // Pass A's open mutant: the condition test of the rate's hold in apply_rate (the condition above 0x41a, the rate negative, the person under 30). The table of steps holds
    // the negative rate in every halfword (nothing before the test changes a negative rate of a person of 28 or 29 with an ambition of 10 and a peak of 28), the ability is
    // small and large (the hold is -1 or a twentieth of the ability: -2 and below needs 40 and more), and the condition is at, one below and one above the edge.
    for (const std::uint32_t condition : {0x419u, 0x41au, 0x41bu, 0x41cu})
        for (const unsigned age : {28u, 29u})
            for (const std::uint32_t rate : {0xfffeu, 0xfffdu, 0xfffbu, 0xfff4u, 0xffecu})
                for (const std::uint32_t ability : {1u, 2u, 10u, 20u, 39u, 40u, 41u, 60u, 99u, 100u, 120u}) {
                    Setup p;
                    p.person = candidates[(condition + age + rate + ability) % candidates.size()];
                    if (std::ranges::find(injured, p.person) != injured.end()) p.person = candidates[(condition + age + rate + ability + 1) % candidates.size()];
                    p.age = age;
                    p.samples = std::vector<std::uint32_t>(100, 0);
                    p.salt = 0;
                    p.reseeds = {0, 0, 0};
                    set_condition(p, condition);
                    for (unsigned j = 0; j < 13; ++j) p.tweaks.push_back(w16(steps + 2 * j, rate));
                    const auto record = scenario.r32(p.person + 0x14);
                    p.tweaks.push_back(w16(record + 4, ability));
                    p.tweaks.push_back(w16(record + 6, 0x7fff));
                    p.tweaks.push_back(w8(record + 0x15, 0x14));
                    p.tweaks.push_back(w8(p.person + 0x67, 10));
                    p.label = "hold";
                    build(p);
                }
    // A young person far before the peak with every sample the same (31, 32, ...): the injured-condition draws lower the morale count r18 (the condition 1200 passes the
    // second test: 1200 above the sample plus 750; the draw modulo 3 of 31 is 1), and the club's flag byte at the edge of the draw modulo 31 (0 for 31, 1 for 32) decides
    // whether the negative count is forgiven in far_before_peak.
    for (const std::uint32_t sample_value : {31u, 32u, 61u, 62u, 93u, 124u, 155u})
        for (const std::uint32_t flag : {0u, 1u, 2u, 3u, 20u, 0x7fu})
            for (const unsigned age : {15u, 17u, 20u}) {
                Setup p;
                p.person = managed.empty() ? candidates[(sample_value * 5 + flag + age) % candidates.size()] : managed[(sample_value * 5 + flag + age) % managed.size()];
                if (std::ranges::find(injured, p.person) != injured.end()) p.person = candidates[(sample_value + flag + age) % candidates.size()];
                p.age = age;
                p.samples = std::vector<std::uint32_t>(100, sample_value);
                p.salt = 0;
                p.reseeds = {0, 0, 0};
                set_condition(p, 1200);
                p.tweaks.push_back(w8(scenario.r32(p.person + 0x24) + 0x240, flag));
                p.tweaks.push_back(w8(p.person + 0x67, 10));
                p.label = "morale";
                build(p);
            }
    // The refill at the draw below a positive morale count (before the peak, the count above 0 and the level above 15): sweeps over young people with the level byte at 16..20.
    for (unsigned i = 0; i < 40; ++i) {
        auto p = random_b(10000 + i);
        p.age = pick(std::vector<unsigned>{15, 16, 17, 18, 19, 20, 21, 22});
        p.tweaks.push_back(w8(scenario.r32(p.person + 0x14) + 0x3c, 16 + random() % 5));
        p.samples = random_samples();
        p.salt = 0;
        p.reseeds = {0, 0, 0};
        for (std::int32_t back = 20; back <= 100; ++back) {
            p.cursor_back = back;
            p.label = "b-level " + std::to_string(i);
            build(p);
        }
    }
    // The refill at each draw of B's paths: a sweep of the cursor over fewer setups.
    for (unsigned i = 0; i < 36; ++i) {
        auto p = random_b(8000 + i);
        p.samples = random_samples();
        p.salt = 0;
        p.reseeds = {0, 0, 0};
        for (std::int32_t back = 20; back <= 100; ++back) {
            p.cursor_back = back;
            p.label = "b-sweep " + std::to_string(i);
            build(p);
        }
    }
    // Part C (0x10138a00..0x1013ac84). The bands of the person's age, the attribute bytes at 20, the ability around 50 and 100, the ambition, the byte +0x44 and the ratings at
    // their thresholds' edges, the samples random or one value, and the cursor swept so that the refill falls at each of C's draws.
    const std::vector<std::uint32_t> c_ages{30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 41, 44, 29, 0x7f, 0x80, 0xc8, 0xff};
    const std::vector<std::uint32_t> c_ratings{0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17, 18, 19, 20, 21, 0x7d, 0x7f, 0x80, 0xf0, 0xff};
    const std::vector<std::uint32_t> c_abilities{0x30, 0x31, 0x32, 0x33, 0x34, 0x50, 0x63, 0x64, 0x65, 0x66, 0x96, 0xc8, 0x400, 0x7fff, 0x8000, 0, 1};
    const std::vector<std::uint32_t> c_ambitions{0, 1, 2, 5, 10, 11, 12, 15, 16, 17, 20, 21, 22, 25, 30, 50, 100, 0x7f, 0x80, 0xff};
    const std::vector<std::uint32_t> c_bytes44{0, 5, 6, 7, 10, 11, 12, 15, 16, 17, 20, 21, 22, 30, 0x7f, 0x80, 0xff};
    const auto random_c = [&](unsigned ordinal) {
        Setup p;
        p.person = !managed.empty() && random() % 4 == 0 ? pick(managed) : pick(candidates);
        p.age = pick(c_ages);
        p.salt = pick(salts);
        p.cursor_back = pick(backs);
        p.reseeds = {pick(reseeds), pick(reseeds), pick(reseeds)};
        p.label = "c " + std::to_string(ordinal);
        const auto record = scenario.r32(p.person + 0x14);
        if (random() % 5 != 0) { p.samples = random_samples(); p.salt = 0; p.reseeds = {0, 0, 0}; }
        for (const std::uint32_t offset : {0x1bu, 0x1du, 0x1eu, 0x2eu, 0x34u, 0x36u, 0x39u, 0x3cu, 0x3du})
            if (random() % 2 == 0) p.tweaks.push_back(w8(record + offset, pick(c_ratings)));
        if (random() % 2 == 0) p.tweaks.push_back(w8(record + 0x44, pick(c_bytes44)));
        for (const std::uint32_t offset : {0x0fu, 0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u})
            if (random() % 3 == 0) p.tweaks.push_back(w8(record + offset, random() % 6 == 0 ? pick(bytes) : 0x14));
        if (random() % 4 != 0) {
            p.tweaks.push_back(w16(record + 4, pick(c_abilities)));
            p.tweaks.push_back(w16(record + 6, 0x7fff));
        }
        if (random() % 4 != 0) p.tweaks.push_back(w8(p.person + 0x67, pick(c_ambitions)));
        if (random() % 4 == 0) p.tweaks.push_back(w8(p.person + 0x14, 0));
        return p;
    };
    for (unsigned i = 0; i < 1400; ++i) {
        auto p = random_c(11000 + i);
        // Peak ages lower than the person's age (+0x15 at 20 gives 28): the rate of progress is negative and the routine passes the near-peak part as most people of this age do.
        if (random() % 3 == 0) p.tweaks.push_back(w8(scenario.r32(p.person + 0x14) + 0x15, 0x14));
        build(p);
    }
    // Every sample the same value: the draws modulo 2, 3, 6, 10, 11, 15 and 20 and the draws below a limit come out the same way in turn.
    for (const std::uint32_t value : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 9u, 10u, 11u, 12u, 14u, 15u, 16u, 19u, 20u, 21u, 24u, 30u, 33u, 60u, 99u, 0x7fffu, 0xffffu})
        for (unsigned i = 0; i < 24; ++i) {
            auto p = random_c(12000 + i);
            p.samples = std::vector<std::uint32_t>(140, value);
            p.salt = 0;
            p.reseeds = {0, 0, 0};
            p.cursor_back = pick(backs);
            p.label = "c-constant " + std::to_string(value);
            build(p);
        }
    // The refill at each draw of C's paths: the cursor swept over a few setups per band of ages.
    for (unsigned i = 0; i < 22; ++i) {
        auto p = random_c(13000 + i);
        p.age = c_ages[i % 12];
        p.samples = random_samples();
        p.samples.resize(140, 1);
        for (auto& v : p.samples) if (random() % 3 == 0) v = 0;
        p.salt = 0;
        p.reseeds = {0, 0, 0};
        for (std::int32_t back = 0; back <= 130; ++back) {
            p.cursor_back = back;
            p.label = "c-sweep " + std::to_string(i);
            build(p);
        }
    }
    // The draws the random setups seldom put the refill at (the last draw of the oldest band, the ability's drop in the 33-34 band, the 0x3d byte's test that loses on a non-multiple,
    // and the second alternative of the 30-32 band): a person whose record sends C down exactly one path with every sample one value, the cursor swept over every draw ordinal.
    struct Target { const char* name; unsigned age; std::uint32_t sample; std::vector<std::pair<std::uint32_t, std::uint32_t>> bytes; std::uint32_t ability; std::uint32_t ambition; };
    const std::vector<Target> targets{
        {"oldest-0x3d", 38, 0, {{0x3d, 5}, {0x14, 0}, {0x15, 0}, {0x1b, 0}, {0x1d, 0}, {0x2e, 0}, {0x34, 0}, {0x36, 0}, {0x3c, 0}}, 0x20, 10},
        {"oldest-0x3d-more", 41, 3, {{0x3d, 6}, {0x14, 0}, {0x15, 0}, {0x1b, 0}, {0x1d, 0}, {0x2e, 0}, {0x34, 0}, {0x36, 0}, {0x3c, 0}}, 0x20, 10},
        {"33-ability", 33, 20000, {{0x14, 0x14}, {0x15, 0}, {0x0f, 0}, {0x11, 0}, {0x12, 0}}, 0x7000, 0},
        {"34-ability", 34, 9999, {{0x14, 0}, {0x15, 0x14}, {0x0f, 0}, {0x11, 0}, {0x12, 0}}, 0x7000, 0},
        {"33-0x3d", 33, 1, {{0x3d, 0x14}, {0x14, 0}, {0x15, 0}, {0x0f, 0}, {0x11, 0}, {0x12, 0}}, 0x20, 10},
        {"30-second", 31, 7, {{0x15, 0x14}, {0x14, 0}, {0x13, 0}, {0x10, 0}, {0x11, 0}, {0x12, 0}, {0x0f, 0}, {0x44, 50}, {0x1e, 0}}, 0x20, 50},
        {"32-second", 32, 7, {{0x13, 0x14}, {0x14, 0}, {0x15, 0}, {0x10, 0}, {0x11, 0}, {0x12, 0}, {0x0f, 0}, {0x44, 50}, {0x1e, 3}}, 0x20, 50},
    };
    for (const auto& target : targets)
        for (unsigned who = 0; who < 3; ++who) {
            Setup p;
            p.person = candidates[(who * 977 + target.age * 31) % candidates.size()];
            p.age = target.age;
            const auto record = scenario.r32(p.person + 0x14);
            for (const auto& [offset, value] : target.bytes) p.tweaks.push_back(w8(record + offset, value));
            p.tweaks.push_back(w16(record + 4, target.ability));
            p.tweaks.push_back(w16(record + 6, 0x7fff));
            p.tweaks.push_back(w8(p.person + 0x67, target.ambition));
            p.samples = std::vector<std::uint32_t>(190, target.sample);
            p.salt = 0;
            p.reseeds = {0, 0, 0};
            for (std::int32_t back = 0; back <= 170; ++back) {
                p.cursor_back = back;
                p.label = std::string("c-target ") + target.name;
                build(p);
            }
        }
    // The edges of C's comparisons against a drawn value (a draw below the ability against the level plus the ambition plus a bonus; the ratings at +0x1e and +0x39 against 15):
    // the sample is one value v and the draw below the ability a large value gives v itself, so v takes every value around level + ambition + bonus for several levels and
    // ambitions (the passes before C move the level by a few, hence the many values), and the ratings at +0x1e and +0x39 run around 15.
    struct Edge { unsigned age; std::vector<std::pair<std::uint32_t, std::uint32_t>> bytes; std::uint32_t ability; };
    const std::vector<Edge> edges{
        {38, {{0x14, 0x14}, {0x15, 0}}, 0x7000},                                  // 38 and over: the bonus 10 (+0x14)
        {39, {{0x14, 0}, {0x15, 0}, {0x11, 0x14}}, 0x7000},                        // 38 and over: the bonus 0 (+0x11)
        {36, {{0x14, 0x14}, {0x15, 0}}, 0x7000},                                  // 35 to 37: the bonus 10
        {33, {{0x14, 0x14}, {0x15, 0}, {0x0f, 0}, {0x11, 0}, {0x12, 0}}, 0x7000},  // 33 and 34: the bonus 0x32 (+0x14, ability above 100)
    };
    for (const auto& edge : edges)
        for (const std::uint32_t level : {2u, 6u, 11u})
            for (const std::uint32_t ambition : {0u, 5u, 20u})
                for (std::uint32_t v = 4; v <= 90; ++v) {
                    Setup p;
                    p.person = candidates[(edge.age * 131 + level * 7 + ambition) % candidates.size()];
                    p.age = edge.age;
                    const auto record = scenario.r32(p.person + 0x14);
                    for (const auto& [offset, value] : edge.bytes) p.tweaks.push_back(w8(record + offset, value));
                    p.tweaks.push_back(w16(record + 4, edge.ability));
                    p.tweaks.push_back(w16(record + 6, 0x7fff));
                    p.tweaks.push_back(w8(record + 0x3c, level));
                    p.tweaks.push_back(w8(p.person + 0x67, ambition));
                    p.samples = std::vector<std::uint32_t>(190, v);
                    p.salt = 0;
                    p.reseeds = {0, 0, 0};
                    p.label = "c-edge";
                    build(p);
                }
    // The nudged ratings at +0x1e and +0x39 in the 30-32 band (each only below 15): both around 15, with the draw below the ambition not 0 and the sample odd.
    for (const std::uint32_t first : {13u, 14u, 15u, 16u, 17u})
        for (const std::uint32_t second : {13u, 14u, 15u, 16u, 17u})
            for (const bool alternative : {false, true})
                for (const std::uint32_t v : {5u, 7u, 9u, 11u, 13u, 19u}) {
                    Setup p;
                    p.person = candidates[(first * 17 + second * 3 + v) % candidates.size()];
                    p.age = 31;
                    const auto record = scenario.r32(p.person + 0x14);
                    for (const std::uint32_t offset : {0x0fu, 0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u}) p.tweaks.push_back(w8(record + offset, 0));
                    p.tweaks.push_back(w8(record + (alternative ? 0x15 : 0x11), 0x14));
                    p.tweaks.push_back(w8(record + 0x44, 60));
                    p.tweaks.push_back(w8(record + 0x1e, first));
                    p.tweaks.push_back(w8(record + 0x39, second));
                    p.tweaks.push_back(w16(record + 4, 0x20));
                    p.tweaks.push_back(w8(p.person + 0x67, 60));
                    p.samples = std::vector<std::uint32_t>(190, v);
                    p.salt = 0;
                    p.reseeds = {0, 0, 0};
                    p.label = "c-nudge";
                    build(p);
                }
    // The first call's table build, and the missing record's assertion.
    for (unsigned i = 0; i < 3; ++i) {
        Setup p;
        p.person = candidates[(5 + i * 7) % candidates.size()];
        p.fresh_tables = true;
        p.label = "fresh";
        build(p);
    }
    for (unsigned i = 0; i < 2; ++i) {
        Setup p;
        p.person = candidates[(3 + i * 11) % candidates.size()];
        p.no_record = true;
        p.label = "no-record";
        build(p);
    }
}
}
