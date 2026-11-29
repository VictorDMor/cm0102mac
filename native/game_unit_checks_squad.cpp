// GAME.CPP block `squad`: cases for 0x1013d7a0, the daily pass over the squads' dislikes. Its three passes run on records the cases build in the scratch
// area (the first pass's club, squad and persons; the generated callees that need records the snapshot can't give are answered with scratch records, the dislike
// queries run for real on the scratch preferences) or on the career's own persons (the second pass, whose settle 0x1013edd0 and callees run for real, and the
// third, whose contract lookups are answered with a scratch holder and contract so that one real club stands for every person). The pooled generator's cursor
// and salt are set per case: a sweep of salts reaches the draws' outcomes the pass branches on, and a salt searched for the large arm's result makes it
// land on a club the scratch table holds.
#include "game_unit_checks.hpp"
#include <algorithm>
#include <cstdint>
#include <random>
#include <tuple>

namespace cm::aot::game_unit_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90;
const std::vector<std::pair<unsigned, std::uint32_t>> leftovers = {{4, 0x44444444}, {5, 0x55555555}, {6, 0x66666666}, {7, 0x77777777},
                                                                    {8, 0x88888888}, {9, 0x99999999}, {10, 0xaaaaaaaa}};
std::vector<std::pair<unsigned, std::uint32_t>> registers_for_case() {
    std::vector<std::pair<unsigned, std::uint32_t>> registers{{2, program_toc}};
    registers.insert(registers.end(), leftovers.begin(), leftovers.end());
    for (unsigned n = 13; n <= 31; ++n) registers.emplace_back(n, 0x0b1c2d00u + n);
    return registers;
}
// The callees of the first pass that a case answers: 0x100eb5e0 only (a generated routine on records the scratch persons don't have). DATABASE.CPP's routines it calls
// (the dislike queries and the preference-list changes) run for real on the scratch preferences, on both sides.
const std::vector<std::pair<std::uint32_t, std::uint32_t>> quiet_answers = {{0x100eb5e0, 0}};
}

// The first pass in a scratch club: 50 squad slots of scratch persons, each disliking three others of the ring; the club table is the scratch rows. The pass picks ten
// pairs; a sweep of salts reaches the pairs with a dislike, the byte draws that come out 0 or not and the three-way splits. The contract manager's lookups are answered
// with a holder and a contract (the answers' order decides which of the four lookups of a feud agree).
GAME_UNIT_CASES("squad_pairs") {
    const auto date = scenario.toc(-0x7b80), club_count = scenario.toc(-0x7b50), clubs_cell = scenario.toc(-0x7be8);
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90), start = scenario.toc(-0x7b8c), end = scenario.global(-0x7b88);
    const auto rows = scratch_base + 0x4000000, persons = scratch_base + 0x14000, details = scratch_base + 0x16000, prefs = scratch_base + 0x18000;
    const auto holder_a = scratch_base + 0x1a000, holder_b = scratch_base + 0x1a100, contract_800 = scratch_base + 0x1a200, contract_plain = scratch_base + 0x1a300;
    const auto cursor0 = start + 10;
    const auto person_at = [&](unsigned i) { return persons + 0x70 * i; };
    // The persons' bytes (+0x67 is the limit of the draw that decides whether the feud is looked at: 0 draws nothing) and the ring of dislikes.
    constexpr int bytes[6] = {0, 3, 100, -4, 2, 1};
    const auto world = [&](bool holes) {
        std::vector<Write> memory;
        for (unsigned club = 0; club < 6; ++club)
            for (unsigned slot = 0; slot < 50; ++slot)
                memory.push_back(w32(rows + club * 0x248 + 0x98 + 4 * slot, (holes && slot % 5 == 4) || (club == 1 && slot > 20) ? 0 : person_at(slot)));
        for (unsigned i = 0; i < 50; ++i) {
            memory.push_back(w32(person_at(i), 500 + i));
            memory.push_back(w32(person_at(i) + 0x14, details + 0x80 * i));
            memory.push_back(w32(person_at(i) + 0x18, prefs + 0x40 * i));
            memory.push_back(w8(person_at(i) + 0x67, std::uint32_t(bytes[i % 6])));
            memory.push_back(w32(prefs + 0x40 * i + 0x28, person_at((i + 1) % 50)));
            memory.push_back(w32(prefs + 0x40 * i + 0x2c, person_at((i + 2) % 50)));
            memory.push_back(w32(prefs + 0x40 * i + 0x30, person_at((i + 25) % 50)));
        }
        // The 49 words below the first club's slots (a negative slot index reads there): persons, so that a negative remainder picks one.
        for (unsigned k = 1; k < 50; ++k) memory.push_back(w32(rows + 0x98 - 4 * k, person_at((k * 7) % 50)));
        for (const auto holder : {holder_a, holder_b}) memory.push_back(w32(holder + 4, holder == holder_a ? 0 : 1));
        memory.push_back(w32(contract_800 + 0x50, 0x800));
        memory.push_back(w32(contract_plain + 0x50, 0x7ff));
        memory.push_back(w32(clubs_cell, rows));
        // A day divisible by 50: the second pass runs no iteration for a club count below 100.
        memory.push_back(w16(date, 100));
        return memory;
    };
    struct Pattern { const char* name; std::vector<std::uint32_t> lookups; };
    const std::vector<Pattern> patterns = {{"one club", {holder_a}},          {"the second pick's club differs", {holder_a, holder_b, holder_a, holder_a}},
                                           {"no club for the first", {0}},    {"no club for the second", {holder_a, 0, holder_a, holder_a}},
                                           {"no club for the second and the third lookup", {holder_a, 0}}, {"the third lookup differs", {holder_a, holder_a, holder_b}}};
    const std::vector<std::pair<const char*, std::vector<std::uint32_t>>> contracts = {{"contract 0x800", {contract_800}}, {"contract no flag", {contract_plain}}, {"no contract", {0}}};
    const auto push = [&](const std::string& label, std::vector<Write> memory, const Pattern& pattern, const std::vector<std::uint32_t>& contract, std::uint32_t salt,
                          std::uint32_t count, std::uint32_t cursor = 0, std::vector<std::uint32_t> reseeds = {0x1234}) {
        memory.push_back(w32(club_count, count));
        memory.push_back(w32(cursor_cell, cursor == 0 ? cursor0 : cursor));
        memory.push_back(w32(salt_cell, salt));
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers = quiet_answers;
        for (const auto value : pattern.lookups) answers.emplace_back(0x10082f20, value);
        for (const auto value : contract) answers.emplace_back(0x10082f90, value);
        for (const auto value : reseeds) answers.emplace_back(0x1077b770, value);
        // The answered callees leave nothing in memory, so a poke marks that each was dispatched: a rewrite that skips the contract lookup (0x10082f90) or the
        // 0x100eb5e0 call, or reaches either from the wrong test, leaves a mark the original does not (or the reverse).
        cases.push_back({.entry = 0x1013d7a0, .registers = registers_for_case(), .memory = std::move(memory), .label = "pairs " + label, .answers = std::move(answers),
                         .pokes = {{0x10082f90, {w8(scratch_base + 0x1c000, 1)}}, {0x100eb5e0, {w8(scratch_base + 0x1c001, 1)}}}, .clear_fpscr = true});
    };
    for (const bool holes : {false, true}) {
        const auto base = world(holes);
        for (const auto& pattern : patterns)
            for (const auto& [contract_name, contract] : contracts)
                for (std::uint32_t salt = 0; salt < 14; ++salt)
                    push(std::string(holes ? "holes, " : "dense, ") + pattern.name + ", " + contract_name + ", salt " + std::to_string(salt * 193 + 7), base, pattern, contract,
                         salt * 193 + 7, 1 + salt % 6);
    }
    const auto base = world(false);
    // No clubs: the draw below the club count is skipped (the first club's row serves).
    push("no clubs", base, patterns[0], contracts[0].second, 11, 0);
    push("one club, salt 0", base, patterns[0], contracts[0].second, 0, 1);
    // The cursor at the pool's last sample: the first draw refills (answered), and later draws wrap again at a cursor nearer the end.
    for (const auto offset : {2u, 4u, 8u, 16u})
        for (const std::uint32_t salt : {0x1234u, 0u, 0xffffu, 3u})
            push("cursor " + std::to_string(offset) + " before the end, reseed " + hex(salt), base, patterns[0], contracts[0].second, 21, 3, end - offset, {salt, 0x77, 0x4321});
    // A salt that makes the sample plus the salt negative (only a poked cell: the refill masks it to 16 bits): the slot is the signed remainder, below the squad's first.
    for (const std::uint32_t salt : {0x7fffffffu, 0x80000000u, 0xfffffff0u, 0xffffffffu, 0xfffffe00u})
        push("negative sums, salt " + hex(salt), base, patterns[0], contracts[0].second, salt, 3);
    // The large arm: a club count above 0xffff. The salt is chosen so that the first level's quotient is `wanted` (the sample plus the salt is 0xffff + wanted): the second
    // level, a draw below 10, adds 0 or 1, and the club is one of the six rows. The limit's sign, and a count of exactly 0xffff, 0x10000 and -0x10000.
    const auto sample = scenario.u16(cursor0 + 2);
    for (const std::uint32_t count : {0x10000u, 0x10001u, 0x20000u, 0x7fffffffu, 0xffff0000u, 0xffffffffu - 0xffffu, 0xffffu, 0xfffffu})
        for (const std::uint32_t wanted : {0u, 1u, 2u, 3u}) {
            const auto salt = 0xffffu - sample + wanted;
            push("large arm, count " + hex(count) + ", quotient " + std::to_string(wanted), base, patterns[0], contracts[0].second, salt, count);
        }
}

// The second pass: on a day divisible by 50 a hundredth of the clubs settle their squads' dislikes (0x1013edd0, real, on the career's club of persons 1, 3, 8 and 12).
// The clubs table is shifted so that the draw's club (limit 100, salt chosen) is that club; the persons dislike and the days cancel their ids as the helpers' cases do.
GAME_UNIT_CASES("squad_settle") {
    const auto date = scenario.toc(-0x7b80), club_count = scenario.toc(-0x7b50), clubs_cell = scenario.toc(-0x7be8);
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90), start = scenario.toc(-0x7b8c);
    const auto club_of = [&](unsigned person) { return scenario.r32(scenario.person(person) + 0x24); };
    const auto prefs_of = [&](unsigned person) { return scenario.r32(scenario.person(person) + 0x18); };
    const auto club = club_of(3);
    if (club == 0 || club_of(1) != club || club_of(8) != club || club_of(12) != club) return;
    const auto cursor0 = start + 10;
    const auto sample = scenario.u16(cursor0 + 2);
    const auto slots = [&](std::initializer_list<unsigned> persons) {
        std::vector<Write> writes;
        for (unsigned slot = 0; slot < 50; ++slot) writes.push_back(w32(club + 0x98 + 4 * slot, 0));
        unsigned slot = 0;
        for (const auto person : persons) writes.push_back(w32(club + 0x98 + 4 * slot++, scenario.person(person)));
        return writes;
    };
    const auto dislikes = [&](unsigned from, std::initializer_list<unsigned> ids) {
        std::vector<Write> writes;
        unsigned k = 0;
        for (const auto other : ids) writes.push_back(w32(prefs_of(from) + 0x28 + 4 * k++, scenario.person(other)));
        for (; k < 3; ++k) writes.push_back(w32(prefs_of(from) + 0x28 + 4 * k, 0));
        return writes;
    };
    const auto push = [&](const std::string& label, std::vector<Write> memory, std::int32_t day, std::uint32_t count, unsigned index) {
        // The first iteration's club is the club the draw gives: (sample + salt) % count == index, with the table shifted so that row `index` is `club`.
        const auto salt = count == 0 ? 0 : (index + count - sample % count) % count;
        memory.push_back(w16(date, std::uint32_t(day)));
        memory.push_back(w32(club_count, count));
        memory.push_back(w32(cursor_cell, cursor0));
        memory.push_back(w32(salt_cell, salt));
        memory.push_back(w32(clubs_cell, club - index * 0x248));
        cases.push_back({.entry = 0x1013d7a0, .registers = registers_for_case(), .memory = std::move(memory), .label = "settle " + label, .answers = {{0x1077b770, 0x1234}},
                         .pokes = {{0x100ea600, {w8(scratch_base + 0x1c011, 1)}}}, .clear_fpscr = true});
    };
    // Person 8 settles on day -50 (-50 % 14 = -8), person 12 on day -250 (-12), person 0 on day 0 and -350 (0).
    for (const unsigned index : {0u, 7u, 99u}) {
        auto kind_a = slots({1, 3, 8, 12});  append(kind_a, dislikes(8, {3}));  kind_a.push_back(w32(club + 0x90, scenario.person(3)));  kind_a.push_back(w32(club + 0x94, 0));
        push("the +0x90 person, day -50", kind_a, -50, 100, index);
        auto kind_b = slots({1, 3, 8, 12});  append(kind_b, dislikes(12, {1, 3}));  kind_b.push_back(w32(club + 0x90, scenario.person(8)));  kind_b.push_back(w32(club + 0x94, scenario.person(3)));
        push("the +0x94 person, day -250", kind_b, -250, 100, index);
        auto kind_c = slots({1, 3, 8, 12});  append(kind_c, dislikes(8, {12}));  kind_c.push_back(w32(club + 0x90, scenario.person(1)));  kind_c.push_back(w32(club + 0x94, scenario.person(3)));
        push("neither, day -50", kind_c, -50, 100, index);
        push("neither, day -250 (not person 8's)", kind_c, -250, 100, index);
        auto zero = slots({0, 8});  append(zero, dislikes(0, {8}));  zero.push_back(w32(club + 0x90, scenario.person(8)));
        push("person 0, day 0", zero, 0, 100, index);
        push("person 0, day -350", zero, -350, 100, index);
    }
    // Fewer than a hundred clubs: no iteration; 200: two; 300: three (the later clubs are the table's own).
    auto plain = slots({1, 3, 8, 12});  append(plain, dislikes(8, {3}));
    for (const std::uint32_t count : {0u, 1u, 99u, 100u, 199u, 200u, 300u}) push("count " + std::to_string(count), plain, -50, count, 0);
    // The large arm of the second pass: a club count above 0xffff has at least 655 iterations, each a draw below the count. The club table is the scratch's middle, zero
    // everywhere (an empty squad for every club the draws reach: the settle finds nothing), so every iteration returns; a negative count has no iteration.
    for (const std::uint32_t count : {0x10000u, 0x10001u, 0x1ffffu, 0xffffffffu, 0xffff0000u})
        cases.push_back({.entry = 0x1013d7a0, .registers = registers_for_case(),
                         .memory = {w16(date, std::uint32_t(-50)), w32(club_count, count), w32(cursor_cell, cursor0), w32(salt_cell, 77), w32(clubs_cell, scratch_base + 0x4000000)},
                         .label = "settle large arm, count " + hex(count), .answers = {{0x1077b770, 0x1234}}, .clear_fpscr = true});
}

// The third pass: every person of a window of the career's persons (the people table's base poked to the first, the count to the window and the last sixteen), on a day that is
// not a multiple of 50. Every person is the first club's (the answered holder names it) with an answered contract; the bytes, flags, reputations and dislikes of the
// persons are drawn at random for each case (a fixed generator), and each case sweeps its salt, so the draws' outcomes branch the score, the final draw and the
// dislike's three kinds.
GAME_UNIT_CASES("squad_people") {
    const auto date = scenario.toc(-0x7b80), people_cell = scenario.toc(-0x7be0), people_count = scenario.toc(-0x7be4);
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90), start = scenario.toc(-0x7b8c);
    const auto club_of = [&](unsigned person) { return scenario.r32(scenario.person(person) + 0x24); };
    const auto prefs_of = [&](unsigned person) { return scenario.r32(scenario.person(person) + 0x18); };
    const auto club = club_of(3);
    if (club == 0 || club_of(1) != club || club_of(8) != club || club_of(12) != club) return;
    const auto club_index = (club - scenario.global(-0x7be8)) / 0x248;
    const auto holder = scratch_base + 0x30000, holder_other = scratch_base + 0x30100, contract_a = scratch_base + 0x30200, contract_b = scratch_base + 0x30300, contract_c = scratch_base + 0x30400;
    const auto cursor0 = start + 10;
    constexpr unsigned window = 13;  // persons 0..12 (the ids 0-12)
    const auto slots = [&] {
        std::vector<Write> writes;
        for (unsigned slot = 0; slot < 50; ++slot) writes.push_back(w32(club + 0x98 + 4 * slot, 0));
        unsigned slot = 0;
        for (const auto person : {1u, 3u, 8u, 12u}) writes.push_back(w32(club + 0x98 + 4 * slot++, scenario.person(person)));
        return writes;
    };
    std::mt19937 random(0x5eed);
    const auto pick = [&](std::initializer_list<int> values) { return *(values.begin() + random() % values.size()); };
    const auto build = [&](unsigned index, std::int32_t day, std::uint32_t salt, std::uint32_t flags, bool varied) {
        std::vector<Write> memory = slots();
        memory.push_back(w16(date, std::uint32_t(day)));
        memory.push_back(w32(people_cell, scenario.person(0)));
        memory.push_back(w32(people_count, 0x11 + window));
        memory.push_back(w32(cursor_cell, cursor0));
        memory.push_back(w32(salt_cell, salt));
        memory.push_back(w32(holder + 4, club_index));
        memory.push_back(w32(holder_other + 4, club_index + 1));
        memory.push_back(w32(contract_a + 0x50, flags));
        memory.push_back(w32(contract_b + 0x50, 0));
        memory.push_back(w32(contract_c + 0x50, 0x800));
        // The club's captain and vice-captain are among the four, or none.
        const unsigned captain = unsigned(pick({0, 1, 3, 8, 12})), vice = unsigned(pick({0, 1, 3, 8, 12}));
        memory.push_back(w32(club + 0x90, captain ? scenario.person(captain) : 0));
        memory.push_back(w32(club + 0x94, vice ? scenario.person(vice) : 0));
        memory.push_back(w16(club + 0x1ec, std::uint32_t(pick({0, 3000, 0x1194, 0x1195, 6000, 0x7fff}))));
        for (unsigned person = 0; person < window; ++person) {
            const auto at = scenario.person(person);
            // The bytes the pass reads (+0x65..+0x69, the halfword's low byte at +0x5d): the draws' limits are these plus five or as they are.
            for (const std::uint32_t offset : {0x65u, 0x66u, 0x67u, 0x68u, 0x69u, 0x5du})
                memory.push_back(w8(at + offset, std::uint32_t(varied ? pick({-6, -5, -4, -2, 0, 1, 2, 3, 5, 10, 60, 127, -128}) : 2)));
            if (scenario.r32(at + 0x14) != 0) memory.push_back(w16(scenario.r32(at + 0x14) + 0xa, std::uint32_t(pick({0, 2000, 0x1194, 0x1195, 5000, 0x7fff, -100}))));
            // The dislikes: a subset of the club's four persons (the disliked staff list of three).
            const unsigned first = unsigned(pick({1, 3, 8, 12})), second = unsigned(pick({1, 3, 8, 12})), third = unsigned(pick({0, 8, 12}));
            const bool dislikes = random() % 3 != 0;
            const bool second_too = random() % 2, third_too = random() % 4 == 0;
            if (prefs_of(person) == 0) continue;
            memory.push_back(w32(prefs_of(person) + 0x28, dislikes ? scenario.person(first) : 0u));
            memory.push_back(w32(prefs_of(person) + 0x2c, dislikes && second_too ? scenario.person(second) : 0u));
            memory.push_back(w32(prefs_of(person) + 0x30, dislikes && third_too ? scenario.person(third) : 0u));
        }
        // A person without a record or without preferences is skipped.
        if (index % 7 == 3) memory.push_back(w32(scenario.person(1 + index % 5) + 0x14, 0));
        if (index % 7 == 5) memory.push_back(w32(scenario.person(2 + index % 4) + 0x18, 0));
        return memory;
    };
    const auto push = [&](const std::string& label, std::vector<Write> memory, std::vector<std::uint32_t> lookups, std::vector<std::uint32_t> contracts) {
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers = {{0x1077b770, 0x1234}};
        for (const auto value : lookups) answers.emplace_back(0x10082f20, value);
        for (const auto value : contracts) answers.emplace_back(0x10082f90, value);
        // A poke on the lookup makes every case of the group traced (the call trace pairs its calls and arguments); it only marks scratch.
        cases.push_back({.entry = 0x1013d7a0, .registers = registers_for_case(), .memory = std::move(memory), .label = "people " + label, .answers = std::move(answers),
                         .pokes = {{0x10082f20, {w8(scratch_base + 0x1c010, 1)}}}, .clear_fpscr = true});
    };
    unsigned index = 0;
    for (const std::int32_t day : {-1, -2, -3, -4, -5, -6, -7, -8, -9, -10, -11, -12, -13, -15, 3, 14, -64, 1})
        for (const std::uint32_t flags : {0u, 0x800u, 0x7ffu, 0x80000000u}) {
            const auto limited = (index++ % 5 != 0);
            for (std::uint32_t salt = 0; salt < 3; ++salt) {
                const auto salt_value = salt * 3571 + index * 17 + 5;
                push("day " + std::to_string(day) + ", flags " + hex(flags) + (limited ? ", varied" : ", plain") + ", salt " + std::to_string(salt_value), build(index, day, salt_value, flags, limited),
                     {holder}, {contract_a});
            }
        }
    // One person eligible for the dislike (their id cancels the day) whose score leaves a limit of 2 for the final draw (the bytes +0x65, +0x66 and +0x69 make the three early
    // draws skip or fail, the others sum to 10 less the 3 and 5 those draws cost): the draw comes out 0 or 1, and the pass acts on it only when it is below 1. The disliked
    // person is the captain, the vice-captain or neither.
    for (const unsigned x : {1u, 2u, 3u, 5u, 8u, 12u})
        for (unsigned mode = 0; mode < 3; ++mode)
            for (std::uint32_t salt = 0; salt < 8; ++salt) {
                const auto at = scenario.person(x);
                const unsigned dislikes_person = x == 8 ? 12 : 8;
                auto memory = build(7 * (x + 1), -std::int32_t(x), salt * 977 + x, 0, false);
                for (const auto& [offset, value] : std::initializer_list<std::pair<std::uint32_t, std::uint32_t>>{{0x65, 0}, {0x66, 0}, {0x69, 0xfb}, {0x67, 4}, {0x68, 3}, {0x5d, 3}})
                    memory.push_back(w8(at + offset, value));
                if (scenario.r32(at + 0x14) != 0) memory.push_back(w16(scenario.r32(at + 0x14) + 0xa, 0));
                if (prefs_of(x) != 0) {
                    memory.push_back(w32(prefs_of(x) + 0x28, scenario.person(dislikes_person)));
                    memory.push_back(w32(prefs_of(x) + 0x2c, 0));
                    memory.push_back(w32(prefs_of(x) + 0x30, 0));
                }
                memory.push_back(w32(club + 0x90, mode == 0 ? scenario.person(dislikes_person) : 0));
                memory.push_back(w32(club + 0x94, mode == 1 ? scenario.person(dislikes_person) : 0));
                push("target " + std::to_string(x) + ", mode " + std::to_string(mode) + ", salt " + std::to_string(salt * 977 + x), std::move(memory), {holder}, {contract_a});
            }
    // Lookups that fail (no club; the club is the next one; the contract is absent) for some persons.
    for (const std::uint32_t salt : {5u, 3700u, 9001u, 30011u})
        for (const auto& [lookups, contracts, name] : std::vector<std::tuple<std::vector<std::uint32_t>, std::vector<std::uint32_t>, const char*>>{
                 {{holder, 0, holder, holder_other}, {contract_a}, "the lookups alternate"}, {{0}, {contract_a}, "no club"},
                 {{holder}, {contract_b, 0, contract_c}, "contracts alternate"}, {{holder}, {0}, "no contract"}, {{holder_other}, {contract_c}, "the next club"}})
            push(std::string(name) + ", salt " + std::to_string(salt), build(2, -3, salt, 0x800, true), lookups, contracts);
    // A window of no person, of one, and the minimum: the end is the base plus (count - 0x11) rows, compared as an unsigned address.
    for (const std::uint32_t count : {0x11u, 0x12u, 0x10u, 0u})
        push("people count " + hex(count), [&] { auto m = build(1, -3, 5, 0x800, true); m.push_back(w32(people_count, count)); return m; }(), {holder}, {contract_c});
}

// The third pass over the whole career: the people table untouched, the lookups real (the contract manager's), on days that are or are not the persons' ids' complement.
GAME_UNIT_CASES("squad_career") {
    const auto date = scenario.toc(-0x7b80), cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90), start = scenario.toc(-0x7b8c);
    const auto cursor0 = start + 10;
    for (const std::int32_t day : {-3, -8, 3, 14, 1, -1})
        for (const std::uint32_t salt : {0u, 17u, 4001u}) {
            cases.push_back({.entry = 0x1013d7a0, .registers = registers_for_case(), .memory = {w16(date, std::uint32_t(day)), w32(cursor_cell, cursor0), w32(salt_cell, salt)},
                             .label = "career, day " + std::to_string(day) + ", salt " + std::to_string(salt), .answers = {{0x1077b770, 0x1234}},
                             .pokes = {{0x10082f20, {w8(scratch_base + 0x1c010, 1)}}}, .clear_fpscr = true});
        }
    // The career's own state and date, and the second pass on the career's clubs (day 0 and 50: a hundredth of the clubs settle).
    cases.push_back({.entry = 0x1013d7a0, .registers = registers_for_case(), .label = "career as it is", .answers = {{0x1077b770, 0x1234}}, .clear_fpscr = true});
    for (const std::int32_t day : {0, 50, -50, 150})
        cases.push_back({.entry = 0x1013d7a0, .registers = registers_for_case(), .memory = {w16(date, std::uint32_t(day)), w32(cursor_cell, cursor0), w32(salt_cell, 9)},
                         .label = "career, day " + std::to_string(day), .answers = {{0x1077b770, 0x1234}}, .clear_fpscr = true});
}
}
