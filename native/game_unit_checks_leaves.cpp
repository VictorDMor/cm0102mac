// GAME.CPP block `leaves`: cases for the byte and halfword queries, the two comparators, the watched-fixtures callback and the
// slot-table search. Rows the cases build live in the scratch area; the people and the fixture queue are the career's own.
// Each case also carries an independent expectation (Case::verify) written from the entry's meaning, so that a wrong
// reading shared by the original's reference and the rewrite would still fail.
#include "game_unit_checks.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>

namespace cm::aot::game_unit_checks {
namespace {
std::uint32_t r3_of(State& s) { return std::uint32_t(s.r<4>(guest::reg::gpr(3))); }
// What the registers hold above the byte (pad) or the halfword (pad_high) an entry looks at: the garbage the original's
// extsb/extsh drops.
constexpr std::uint32_t pad(unsigned index) {
    constexpr std::array<std::uint32_t, 4> patterns{0x00000000u, 0xffffff00u, 0x12345600u, 0x80000000u};
    return patterns[index % patterns.size()];
}
constexpr std::uint32_t pad_high(unsigned index) { return pad(index) & 0xffff0000u; }
constexpr std::int32_t bytes[] = {-128, -127, -64, -1, 0, 1, 63, 126, 127};
constexpr std::int32_t minimums[] = {-128, -100, -1, 0, 1, 125, 127};
constexpr std::int32_t maximums[] = {-128, -125, -1, 0, 100, 127};
constexpr std::int32_t halfwords[] = {-32768, -32767, -256, -1, 0, 1, 255, 256, 32766, 32767};
constexpr std::uint32_t pair_a = scratch_base + 0x100, pair_b = scratch_base + 0x102;
constexpr std::uint32_t slot_a = scratch_base + 0x200, slot_b = scratch_base + 0x204, record_a = scratch_base + 0x300, record_b = scratch_base + 0x400;
constexpr std::uint32_t cycle_word = scratch_base + 0x500;
constexpr std::uint32_t table = scratch_base + 0x1000, preferences = scratch_base + 0x2000;
// +0x98 of an object: the person slots; a person record's +0x18 is its preferences, whose disliked list is at +0x28.
constexpr std::uint32_t first_slot = 0x98, slot_count = 0x32, preferences_offset = 0x18, disliked_list = 0x28;
}

// 0x1013aca0: every combination of a byte value, a change, a minimum and a maximum (a minimum above the maximum included),
// with garbage above the byte in the registers.
GAME_UNIT_CASES("leaves_add_clamped") {
    unsigned index = 0;
    for (const auto value : bytes) for (const auto change : bytes) for (const auto minimum : minimums) for (const auto maximum : maximums) {
        const auto sum = std::int16_t(value + change);
        // The meaning: below the minimum the minimum; otherwise the smaller of the sum and the maximum; the low byte of it.
        const auto expected = std::int8_t(sum < minimum ? minimum : std::min<std::int32_t>(sum, maximum));
        cases.push_back({.entry = 0x1013aca0,
                         .registers = {{3, pad(index) | std::uint32_t(value & 0xff)}, {4, pad(index + 1) | std::uint32_t(change & 0xff)},
                                       {5, pad(index + 2) | std::uint32_t(minimum & 0xff)}, {6, pad(index + 3) | std::uint32_t(maximum & 0xff)}},
                         .label = "add_clamped " + std::to_string(value) + " " + std::to_string(change) + " [" + std::to_string(minimum) + "," + std::to_string(maximum) + "]",
                         .verify = [expected](State& s) { return r3_of(s) == std::uint32_t(std::int32_t(expected)); }});
        ++index;
    }
}

// 0x1013acf0: two signed halfwords, also the same element twice.
GAME_UNIT_CASES("leaves_compare_halfwords") {
    for (const auto a : halfwords) for (const auto b : halfwords)
        cases.push_back({.entry = 0x1013acf0, .registers = {{3, pair_a}, {4, pair_b}}, .memory = {w16(pair_a, std::uint32_t(a)), w16(pair_b, std::uint32_t(b))},
                         .label = "compare_halfwords " + std::to_string(a) + " " + std::to_string(b),
                         .verify = [a, b](State& s) { return r3_of(s) == std::uint32_t(a - b); }});
    cases.push_back({.entry = 0x1013acf0, .registers = {{3, pair_a}, {4, pair_a}}, .memory = {w16(pair_a, 0x8000)}, .label = "compare_halfwords one element",
                     .verify = [](State& s) { return r3_of(s) == 0; }});
}

// 0x1013ad10: two slots pointing at records whose halfwords at +4 and +6 order them.
GAME_UNIT_CASES("leaves_compare_records") {
    for (const auto a4 : halfwords) for (const auto b4 : halfwords) for (const auto a6 : {-32768, -1, 0, 7, 32767}) for (const auto b6 : {-32768, -1, 0, 7, 32767}) {
        if (a4 != b4 && (a6 != 0 || b6 != 0) && (a4 + b4) % 3 != 0) continue;  // the +6 values only matter on a tie: sample the rest
        const auto expected = a4 != b4 ? a4 - b4 : a6 - b6;
        cases.push_back({.entry = 0x1013ad10, .registers = {{3, slot_a}, {4, slot_b}},
                         .memory = {w32(slot_a, record_a), w32(slot_b, record_b), w16(record_a + 4, std::uint32_t(a4)), w16(record_a + 6, std::uint32_t(a6)),
                                    w16(record_b + 4, std::uint32_t(b4)), w16(record_b + 6, std::uint32_t(b6))},
                         .label = "compare_records " + std::to_string(a4) + "/" + std::to_string(a6) + " " + std::to_string(b4) + "/" + std::to_string(b6),
                         .verify = [expected](State& s) { return r3_of(s) == std::uint32_t(expected); }});
    }
    // The same slot twice (one record against itself).
    cases.push_back({.entry = 0x1013ad10, .registers = {{3, slot_a}, {4, slot_a}}, .memory = {w32(slot_a, record_a), w16(record_a + 4, 5), w16(record_a + 6, 9)},
                     .label = "compare_records one slot", .verify = [](State& s) { return r3_of(s) == 0; }});
}

// 0x1013ad50: a day against the three remainders of a word modulo 365 (each plus 120 again), over words of both signs, the
// extremes and the cycle boundaries. The days are the three remainders, their neighbours and unrelated ones, with garbage
// above the halfword.
GAME_UNIT_CASES("leaves_three_part_cycle") {
    unsigned index = 0;
    for (const std::int32_t word : {0, 1, 119, 120, 121, 239, 240, 241, 364, 365, 366, 484, 729, 730, 1000, 100000, 2147483647, -1, -119, -120,
                                    -121, -244, -245, -364, -365, -366, -730, -100000, std::int32_t(-2147483647 - 1)}) {
        const auto one = word % 365, two = (one + 120) % 365, three = (two + 120) % 365;
        for (const std::int32_t day : {one, two, three, one + 1, two - 1, three + 1, 0, -1, 77, 32767, -32768}) {
            const auto wanted = std::int16_t(day);
            const bool expected = wanted == one || wanted == two || wanted == three;
            cases.push_back({.entry = 0x1013ad50, .registers = {{3, pad_high(index++) | std::uint32_t(wanted & 0xffff)}, {4, cycle_word}}, .memory = {w32(cycle_word, std::uint32_t(word))},
                             .label = "cycle word " + std::to_string(word) + " day " + std::to_string(day),
                             .verify = [expected](State& s) { return r3_of(s) == (expected ? 1u : 0u); }});
        }
    }
}

// 0x1013ae10: the four values and their neighbours, with garbage above the halfword.
GAME_UNIT_CASES("leaves_marker_value") {
    unsigned index = 0;
    for (const std::int32_t value : {0, 1, -1, 0x4f, 0x50, 0x51, 0xac, 0xad, 0xae, 0xf9, 0xfa, 0xfb, 0x150, 0x8050, -0x7f50, 0x7fff, -32768}) {
        const auto wanted = std::int16_t(value);
        const bool expected = wanted == 0 || wanted == 0x50 || wanted == 0xad || wanted == 0xfa;
        cases.push_back({.entry = 0x1013ae10, .registers = {{3, pad_high(index++) | std::uint32_t(wanted & 0xffff)}}, .label = "marker " + std::to_string(value),
                         .verify = [expected](State& s) { return r3_of(s) == (expected ? 1u : 0u); }});
    }
}

// 0x10131dd0: no queue (the callee is not reached) and the career's own queue (the match engine's advance runs for real on both
// sides: the original's generated call reaches its owner in place, which a case cannot answer).
GAME_UNIT_CASES("leaves_watched_fixtures") {
    // The snapshot's r2 is not the program's TOC: the entry reads it, so a case gives the real one.
    constexpr std::uint32_t toc = 0x108bba90;
    const auto cell = scenario.toc(-0x7420);
    // No queue: the callee is not reached and r3 is the cell's address.
    cases.push_back({.entry = 0x10131dd0, .registers = {{2, toc}}, .memory = {w32(cell, 0)}, .label = "watched no queue", .verify = [cell](State& s) { return r3_of(s) == cell; }});
    cases.push_back({.entry = 0x10131dd0, .registers = {{2, toc}}, .label = "watched the career's queue"});
    // Control (CM_GAME_UNIT_CONTROL_CALL=1): the same call with the callee answered on the rewrite's side only (the original's call
// reaches its owner in place, which no answer touches), so the two bodies differ and the check must fail.
    if (std::getenv("CM_GAME_UNIT_CONTROL_CALL"))
        cases.insert(cases.begin(), {.entry = 0x10131dd0, .registers = {{2, toc}}, .memory = {w32(cell, scratch_base + 0x3000)}, .label = "control: callee answered on one side",
                                     .answers = {{0x101ccdb0, 0xabcd}}});
    // An empty queue (a zeroed object in scratch): the engine's advance runs for real on both sides.
    cases.push_back({.entry = 0x10131dd0, .registers = {{2, toc}}, .memory = {w32(cell, scratch_base + 0x3000)}, .label = "watched empty queue"});
}

// 0x1013ef40: the first person in the slot table whom the person dislikes. The person is a real record of the career (its own
// preferences record, or one the case points it at in scratch); the table and the disliked ids are scratch rows.
GAME_UNIT_CASES("leaves_first_disliked") {
    std::vector<std::uint32_t> people;
    for (unsigned n = 0; n < scenario.people() && people.size() < 3; ++n)
        if (scenario.r32(scenario.person(n) + preferences_offset) != 0) people.push_back(scenario.person(n));
    // A person without a preferences record, and one the case gives a scratch record.
    const auto bare = scenario.person(scenario.people() > 5 ? 5 : 0);
    const auto given = scenario.person(scenario.people() > 6 ? 6 : 0);
    const auto record_of = [&](std::uint32_t person) { return person == given ? preferences : scenario.r32(person + preferences_offset); };
    // A slot's id is its index plus a base, so that no two differ; `liked` lists the slots the person dislikes.
    const auto occupant = [](unsigned slot) { return 0x7000u + 4 * slot; };
    struct Shape { const char* name; std::vector<unsigned> dislikes; std::vector<unsigned> empty; bool self_at; unsigned self_slot; std::int32_t expected_slot; };
    // dislikes: up to three slots the person dislikes (its disliked list holds their ids); empty: slots left null.
    const std::vector<Shape> shapes = {
        {"none disliked", {}, {}, false, 0, -1},
        {"slot 0", {0}, {}, false, 0, 0},
        {"slot 1 of list", {7, 1}, {}, false, 0, 1},
        {"third list entry", {30, 31, 2}, {}, false, 0, 2},
        {"last slot", {49}, {}, false, 0, 49},
        {"after empty slots", {5}, {0, 1, 2, 3, 4}, false, 0, 5},
        {"empty slot disliked", {3, 8}, {3}, false, 0, 8},
        {"the person itself first", {2, 6}, {}, true, 2, 6},
        {"only itself disliked", {4}, {}, true, 4, -1},
        {"all empty", {}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49}, false, 0, -1},
    };
    const auto build = [&](const Shape& shape, std::uint32_t person) {
        std::vector<Write> writes;
        for (unsigned slot = 0; slot < slot_count; ++slot) {
            const bool empty = std::ranges::find(shape.empty, slot) != shape.empty.end();
            writes.push_back(w32(table + first_slot + 4 * slot, empty ? 0 : shape.self_at && slot == shape.self_slot ? person : occupant(slot)));
        }
        if (person == given) writes.push_back(w32(person + preferences_offset, preferences));
        const auto record = record_of(person) ? record_of(person) : preferences;
        for (unsigned k = 0; k < 3; ++k) {
            // The ids of the disliked list: those the shape names, then ids no slot holds.
            const auto id = k < shape.dislikes.size() ? (shape.self_at && shape.dislikes[k] == shape.self_slot ? person : occupant(shape.dislikes[k])) : 0x9000u + k;
            writes.push_back(w32(record + disliked_list + 4 * k, id));
        }
        return writes;
    };
    const auto add = [&](std::uint32_t person, const Shape& shape) {
        // The first slot the person dislikes that is neither itself nor empty.
        std::uint32_t expected = 0;
        for (unsigned slot = 0; slot < slot_count && !expected; ++slot) {
            const bool empty = std::ranges::find(shape.empty, slot) != shape.empty.end();
            const auto id = shape.self_at && slot == shape.self_slot ? person : occupant(slot);
            if (empty || id == person) continue;
            for (unsigned k = 0; k < std::min<std::size_t>(3, shape.dislikes.size()); ++k)
                if ((shape.self_at && shape.dislikes[k] == shape.self_slot ? person : occupant(shape.dislikes[k])) == id) expected = id;
        }
        cases.push_back({.entry = 0x1013ef40, .registers = {{3, table}, {4, person}}, .memory = build(shape, person),
                         .label = std::string("first_disliked ") + shape.name + " person " + hex(person),
                         .verify = [expected](State& s) { return r3_of(s) == expected; }});
    };
    for (const auto person : people) for (const auto& shape : shapes) add(person, shape);
    for (const auto& shape : shapes) add(given, shape);
    // No preferences record: the table is not looked at.
    cases.push_back({.entry = 0x1013ef40, .registers = {{3, table}, {4, bare}}, .memory = {w32(bare + preferences_offset, 0), w32(table + first_slot, 0x7000)},
                     .label = "first_disliked no preferences", .verify = [](State& s) { return r3_of(s) == 0; }});
}
}
