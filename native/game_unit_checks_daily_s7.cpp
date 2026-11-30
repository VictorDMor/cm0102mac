// Cases of 0x1011c330's section `s7` (game_unit_daily_s7.cpp): windows that visit one person (the people before him skipped), built with
// game_unit_checks_daily.hpp. Run them with CM_GAME_UNIT_BLOCK="daily s7" while writing, then with every block.
//
// Each group has a base (pokes and callee answers that let the person pass every test of a stretch of the section) and variants (one test failed, or a
// value moved to its edge); a case is the base, one variant, or a few random ones, and the base and some variants are repeated with the pool's cursor
// moved draw by draw (each refill falls at another draw site) and with other samples. Every case carries a poke that changes nothing, so that the call
// trace compares it. Contract records are found as the game does: the index row of the person's id names the contract's number in the manager's array.
#include "game_unit_checks_daily.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <random>

using namespace cm::aot::game_unit_checks;
using namespace cm::aot::game_unit_checks::daily_cases;

namespace {
struct Spec {
    std::vector<Write> memory;
    std::map<std::uint32_t, std::vector<std::uint32_t>> answers;
    std::optional<std::uint32_t> constant;  // every sample this value (0: draws below a limit come out 0)
    bool sort = false;                      // the loop's sort flag is set when the person is visited, so the walk's end sorts and reads the leftover registers r3..r10
    Spec& write(Write w) { memory.push_back(w); return *this; }
    Spec& answer(std::uint32_t entry, std::vector<std::uint32_t> values) { answers[entry] = std::move(values); return *this; }
};
Spec merged(Spec first, const Spec& second) {
    append(first.memory, second.memory);
    for (const auto& [entry, values] : second.answers) first.answers[entry] = values;
    if (second.constant) first.constant = second.constant;
    first.sort = first.sort || second.sort;
    return first;
}
struct Variant { std::string name; Spec spec; };
}

GAME_UNIT_CASES("daily s7") {
    const auto seen = visited(scenario);
    if (seen.size() < 700) return;
    const auto manager = scenario.global(-0x7b7c);
    const auto contracts = scenario.global(-0x7b9c);
    const auto clubs = scenario.global(-0x7be8);
    const auto date = scenario.toc(-0x7b80);
    const auto contract_of = [&](std::uint32_t person) {
        const auto row = contracts + scenario.r32(person + person_at::id) * 0x64;
        const auto number = scenario.r32(row);
        return number == 0xffffffffu ? 0u : scenario.r32(manager) + number * 0x64;
    };
    // Candidates before index 652 (the archive file's reader): players and staff with a club and a contract at that club.
    std::vector<unsigned> players, staff;
    for (const auto index : seen) {
        if (index >= 652) break;
        const auto person = scenario.person(index);
        const auto contract = contract_of(person);
        const auto club = scenario.r32(person + person_at::club);
        if (contract == 0 || club == 0 || clubs + scenario.r32(contract + 4) * 0x248 != club) continue;
        if (scenario.r32(person + person_at::player) != 0) players.push_back(index);
        else if (scenario.r32(person + 0x1c) != 0 && scenario.r32(person + 0x20) == 0) staff.push_back(index);
    }
    if (players.size() < 6 || staff.size() < 2) return;
    const auto noop = [&] {  // a poke that writes what is there: makes the case traced
        const auto at = scenario.person(0) + 0x6f;
        return Case::Poke{0x10082f20, {w8(at, scenario.u8(at))}};
    };
    const auto cells = pool(scenario);
    const auto size = (cells.end - cells.start) / 2 + 1;
    (void)size;

    // One window for person `index` under `spec`.
    const auto make = [&](unsigned index, std::string label, const Spec& spec, std::vector<Write> extra = {}) {
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{file_answer};
        for (const auto& [entry, values] : spec.answers) for (const auto value : values) answers.push_back({entry, value});
        auto item = window(scenario, index, std::move(label), skipping(scenario, 0, index), answers);
        // The loop runs a person on a day outside his cycle only with a record of 4750 or more, a day of his remainder, or a contract at a club whose competition has an
        // object: this world has none, so every person with a contract gets an (unused) one, and the rating tests below 4750 are reached.
        if (const auto contract_row = contract_of(scenario.person(index)); contract_row != 0) {
            const auto club_row = clubs + scenario.r32(contract_row + 4) * 0x248;
            const auto competition = scenario.r32(club_row + 0x30);
            const auto table = scenario.global(-0x7b5c);
            std::uint32_t object = 0;
            for (unsigned n = 0; table != 0 && n < 400 && object == 0; ++n) object = scenario.r32(table + n * 4);
            if (competition != 0 && table != 0 && object != 0 && scenario.r32(table + scenario.r32(competition) * 4) == 0) item.memory.push_back(w32(table + scenario.r32(competition) * 4, object));
        }
        append(item.memory, spec.memory);
        if (spec.constant) append(item.memory, constant_samples(scenario, *spec.constant, 0));  // the case's own extra writes (samples of a seed, a moved pool end) come after it
        append(item.memory, extra);
        auto marker = noop();
        if (spec.sort) append(marker.writes, std::vector<Write>{w8(scenario.sp() - 0x340 + 0x2a4, 1)});
        item.pokes = {marker};
        // A marker poke on every answered callee: a call the rewrite skips changes the count of firings (the answer itself writes nothing).
        for (const auto& [entry, values] : spec.answers)
            if (entry != 0x10082f20) item.pokes.push_back({entry, noop().writes});
        return item;
    };
    const auto sweep = [&](unsigned index, const std::string& label, const Spec& spec, unsigned last, unsigned first = 0) {
        // The pool's end is moved (not the cursor) so that every sample before the refill is the walk's own: the refill falls at draw `back` + 1 of the call.
        const auto end_cell = scenario.toc(-0x7b88), cursor_now = scenario.r32(cells.cursor_cell);
        for (unsigned back = first; back <= last; ++back)
            cases.push_back(make(index, label + " refill " + std::to_string(back), spec, {w32(end_cell, cursor_now + 2 * back)}));
    };
    std::mt19937 random(7);
    // `full`: the variants and random pairs too; otherwise only the base, its samples and the refill sweep (a second and third person see the same code with other ids).
    const auto group = [&](unsigned index, const std::string& name, const Spec& base, const std::vector<Variant>& variants, unsigned pairs, unsigned sweep_to, bool full = true, unsigned sweep_from = 0) {
        cases.push_back(make(index, name + " base", base));
        if (full) for (const auto& variant : variants) cases.push_back(make(index, name + " " + variant.name, merged(base, variant.spec)));
        for (unsigned n = 0; full && n < pairs && variants.size() > 1; ++n) {
            const auto& one = variants[random() % variants.size()];
            const auto& two = variants[random() % variants.size()];
            cases.push_back(make(index, name + " " + one.name + " + " + two.name, merged(merged(base, one.spec), two.spec)));
        }
        for (std::uint32_t seed = 1; seed <= 2; ++seed) cases.push_back(make(index, name + " seed " + std::to_string(seed), base, samples(scenario, seed, seed * 0x1111)));
        cases.push_back(make(index, name + " samples ffff", base, constant_samples(scenario, 0xffff, 0)));
        cases.push_back(make(index, name + " samples 0", base, constant_samples(scenario, 0, 0)));
        if (full) sweep(index, name, base, sweep_to, sweep_from);
    };

    const auto person_of = [&](unsigned index) { return scenario.person(index); };
    // Common pieces of the other groups. A person that stops early in the arrival (age 20) and in the later tests, so a group sees only its own stretch.
    const auto nibble = [&](std::uint32_t c, std::uint32_t n) { return w8(c + 0x60, (scenario.u8(c + 0x60) & 0x0f) | n << 4); };
    const auto start_days = [&](std::uint32_t c, std::int32_t target) { return std::vector<Write>{w16(c + 0x2a, scenario.u16(date + 2)), w16(c + 0x28, std::uint32_t(std::int32_t(scenario.u16(date)) - target))}; };
    const auto joined_days = [&](std::uint32_t person, std::int32_t target, std::int32_t day = -1) { return std::vector<Write>{w16(person + 0x4e, scenario.u16(date + 2)), w16(person + 0x4c, std::uint32_t((day < 0 ? std::int32_t(scenario.u16(date)) : day) - target))}; };
    const auto nation_of = [&](std::uint32_t club_row) { return scenario.r32(club_row + 0x2c); };
    std::vector<std::uint32_t> nations;  // distinct nations of clubs (the person's nation words are poked with them)
    for (unsigned n = 0; n < 600 && nations.size() < 4; ++n) {
        const auto nation = nation_of(scenario.club(n));
        if (nation != 0 && std::find(nations.begin(), nations.end(), nation) == nations.end()) nations.push_back(nation);
    }
    if (nations.size() < 4) return;
    const auto variant = [&](std::vector<Variant>& list, std::string name, Spec spec) { list.push_back({std::move(name), std::move(spec)}); };
    const auto quiet = [&](Spec& spec, std::uint32_t person, std::uint32_t c) {
        // The arrival stops at the age; no flag bit set; the counter at 12; the person's nation is the club's (the contract age stops first).
        spec.write(w16(person + 0x5c, (scenario.u16(person + 0x5c) & 0xff00) | 20)).write(w32(c + 0x50, 0)).write(nibble(c, 12)).write(w32(person + 0xc, nation_of(scenario.r32(person + person_at::club))));
        spec.answer(0x103d4390, {0});  // the advice stretch stops at once (the injury group answers it again)
    };
    const auto set_age = [&](std::uint32_t person, std::uint32_t age) { return w16(person + 0x5c, (scenario.u16(person + 0x5c) & 0xff00) | age); };

    const auto manager_record = scenario.person(0);  // a record whose byte +0x15 (part of its player pointer) is nonzero
    const unsigned chosen_third = players[3];
    const auto player_groups = [&](const unsigned player, const std::string& tag_text, const bool full) {
    const std::string tag = " #" + tag_text;
    const auto p = person_of(player);
    const auto contract = contract_of(p);
    const auto club = scenario.r32(p + person_at::club);
    const auto record = scenario.r32(p + person_at::player);
    const auto id = scenario.r32(p + person_at::id);
    const auto day = scenario.u16(date);
    const auto year_cell = date + 2;
    const auto age_byte = [&](std::uint32_t value) { return w16(p + 0x5c, (scenario.u16(p + 0x5c) & 0xff00) | value); };
    const auto at_day = [&](std::uint32_t target) { return w16(date, target); };
    // The day on which the id plus the day leaves 5 modulo 14.
    const std::uint32_t arrival_day = 140 + (5 + 14 - id % 14) % 14;
    (void)day;
    (void)year_cell;

    // ---- arrival (0x1012d948..0x1012dfac) ----
    Spec arrive;
    arrive.write(age_byte(30)).write(w8(contract + 0x45, 5)).write(w8(p + 0x63, 20)).write(w8(p + 0x69, 8)).write(w8(p + 0x67, 10)).write(w16(record + 0xa, 0x7000)).write(at_day(arrival_day));
    arrive.answer(0x10187680, {0}).answer(0x100e7920, {0}).answer(0x103f43b0, {1}).answer(0x1007c140, {1}).answer(0x100d3150, {0}).answer(0x10658480, {1});
    std::vector<Variant> arrival_variants;
    variant(arrival_variants, "job 7", Spec().write(w8(p + 0x62, 7)));
    variant(arrival_variants, "age 0x17", Spec().write(age_byte(0x17)));
    variant(arrival_variants, "age 0x18", Spec().write(age_byte(0x18)));
    variant(arrival_variants, "moved", Spec().write(w32(p + person_at::club, scenario.r32(p + person_at::club) == scenario.club(0) ? scenario.club(1) : scenario.club(0))));
    variant(arrival_variants, "no competition", Spec().write(w32(club + 0x30, 0)));
    variant(arrival_variants, "level 2", Spec().write(w8(contract + 0x45, 2)));
    variant(arrival_variants, "level 3", Spec().write(w8(contract + 0x45, 3)));
    variant(arrival_variants, "level -1", Spec().write(w8(contract + 0x45, 0xff)));
    variant(arrival_variants, "rating low", Spec().write(w16(record + 0xa, 0)));
    variant(arrival_variants, "rating edge", Spec().write(w16(record + 0xa, 0x1000)));
    variant(arrival_variants, "temperament -128", Spec().write(w8(p + 0x63, 0x80)));
    variant(arrival_variants, "temperament 127", Spec().write(w8(p + 0x63, 0x7f)).write(w8(p + 0x69, 0x7f)));
    variant(arrival_variants, "temperament 0 prof -128", Spec().write(w8(p + 0x63, 0)).write(w8(p + 0x69, 0x80)));
    variant(arrival_variants, "injury 2", Spec().answer(0x10187680, {2}));
    variant(arrival_variants, "injury 0x102", Spec().answer(0x10187680, {0x102}));
    variant(arrival_variants, "duty 1", Spec().answer(0x100e7920, {1}));
    variant(arrival_variants, "duty 0x100", Spec().answer(0x100e7920, {0x100}));
    variant(arrival_variants, "morale 0", Spec().answer(0x103f43b0, {0}));
    variant(arrival_variants, "morale 0x100", Spec().answer(0x103f43b0, {0x100}));
    variant(arrival_variants, "kind 2", Spec().answer(0x1007c140, {0, 2}));
    variant(arrival_variants, "kind 3", Spec().answer(0x1007c140, {0, 0, 3}));
    variant(arrival_variants, "kind 0", Spec().answer(0x1007c140, {0, 0, 0}));
    variant(arrival_variants, "kind 4", Spec().answer(0x1007c140, {4, 4, 4}));
    variant(arrival_variants, "kind 3 first", Spec().answer(0x1007c140, {3, 3, 3}));
    variant(arrival_variants, "100d3150 1", Spec().answer(0x100d3150, {1}));
    variant(arrival_variants, "temperament 10", Spec().write(w8(p + 0x63, 10)));
    variant(arrival_variants, "temperament 11", Spec().write(w8(p + 0x63, 11)));
    variant(arrival_variants, "day +1", Spec().write(at_day(arrival_day + 1)));
    variant(arrival_variants, "day -1", Spec().write(at_day(arrival_day - 1)));
    variant(arrival_variants, "day sums to 19", Spec().write(at_day(arrival_day + 14)));
    variant(arrival_variants, "counters 0", Spec().answer(0x10658480, {0}));
    variant(arrival_variants, "counters 0x100", Spec().answer(0x10658480, {0x100}));
    variant(arrival_variants, "ambition 0", Spec().write(w8(p + 0x67, 0)));
    variant(arrival_variants, "ambition -3", Spec().write(w8(p + 0x67, 0xfd)));
    variant(arrival_variants, "ambition 127", Spec().write(w8(p + 0x67, 0x7f)));
    variant(arrival_variants, "ambition 127 counters 0", Spec().write(w8(p + 0x67, 0x7f)).answer(0x10658480, {0}));
    const bool arrival_runs = player != chosen_third;  // the third person's generated code faults (a garbage pointer) after the arrival's pokes on both sides: nothing of the section is reached
    if (arrival_runs) group(player, "daily s7 arrival" + tag, arrive, arrival_variants, 4, 28, full);
    // The ability test at its edge: a temperament of 65 and a professionalism of 0 make the limit 0 (nothing is drawn), so the record's +0xa must exceed 4000.
    if (arrival_runs) for (const std::uint32_t rating : {0xf9fu, 0xfa0u, 0xfa1u})
        cases.push_back(make(player, tag + "daily s7 arrival rating " + hex(rating), merged(arrive, Spec().write(w16(record + 0xa, rating)).write(w8(p + 0x63, 65)).write(w8(p + 0x69, 0)))));

    // ---- the flag word (0x1012dfac..0x1012eb48) ----
    {
        // A player whose id is a multiple of 14 reaches the draw of 0x800000.
        unsigned who = player;
        for (const auto index : players) if (scenario.r32(person_of(index) + person_at::id) % 14 == 0) { who = index; break; }
        const auto q = person_of(who);
        const auto c = contract_of(q);
        Spec base;
        quiet(base, q, c);
        base.write(w32(c + 0x50, 0x81c680)).write(w8(c + 0x4c, 50)).answer(0x100d3150, {1}).answer(0x103f43b0, {1}).answer(0x103d5e80, {0});
        base.constant = 0;
        std::vector<Variant> list;
        for (const std::uint32_t bit : {0x200u, 0x400u, 0x80u, 0x10000u, 0x800000u, 0x4000u, 0x8000u, 0u}) variant(list, "only " + hex(bit), Spec().write(w32(c + 0x50, bit)));
        for (const std::uint32_t morale : {106u, 105u, 100u, 96u, 95u, 0u, 0x9c + 0u, 0x9b + 0u, 0x80u, 0x7fu, 0x56u, 0x55u, 0xb0u}) variant(list, "morale " + hex(morale), Spec().write(w8(c + 0x4c, morale)));
        variant(list, "100d3150 0", Spec().answer(0x100d3150, {0}));
        variant(list, "103f43b0 0,1", Spec().answer(0x103f43b0, {0, 1}));
        variant(list, "103f43b0 0,0", Spec().answer(0x103f43b0, {0, 0}));
        variant(list, "103d5e80 1", Spec().answer(0x103d5e80, {1}));
        variant(list, "103d5e80 0x100", Spec().answer(0x103d5e80, {0x100}));
        variant(list, "sums 50", Spec().write(w8(q + 0x65, 0x20)).write(w8(q + 0x67, 0x12)));
        variant(list, "sums 40", Spec().write(w8(q + 0x65, 0x20)).write(w8(q + 0x67, 8)));
        variant(list, "sums 105", Spec().write(w8(q + 0x65, 0x50)).write(w8(q + 0x67, 0x19)));
        variant(list, "sums 100", Spec().write(w8(q + 0x65, 0x50)).write(w8(q + 0x67, 0x14)));
        variant(list, "sums -256", Spec().write(w8(q + 0x65, 0x80)).write(w8(q + 0x67, 0x80)));
        variant(list, "sums 254", Spec().write(w8(q + 0x65, 0x7f)).write(w8(q + 0x67, 0x7f)));
        variant(list, "professionalism -5", Spec().write(w8(q + 0x69, 0xfb)));
        variant(list, "professionalism 120", Spec().write(w8(q + 0x69, 0x78)));
        group(who, "daily s7 flags" + tag, base, list, 4, 40, full, 24);  // the contract flags' draws in the earlier sections push this person's section to its 27th draw
        if (full) sweep(who, "daily s7 flags e" + tag, merged(base, Spec().write(w32(c + 0x50, 0x800000)).answer(0x103f43b0, {0})), 98, 86);  // this person's earlier sections draw 91 times with only this bit set
        if (full && who != player) {  // and on this player (an id that is not a multiple of 14 asks 0x103f43b0 again at once)
            const auto q2 = p;
            const auto c2 = contract;
            Spec second;
            quiet(second, q2, c2);
            second.write(w32(c2 + 0x50, 0x81c680)).write(w8(c2 + 0x4c, 50)).answer(0x100d3150, {0}).answer(0x103f43b0, {0, 0}).answer(0x103d5e80, {1});
            second.constant = 0;
            std::vector<Variant> list2;
            variant(list2, "103f43b0 1", Spec().answer(0x103f43b0, {1}));
            variant(list2, "103f43b0 0,1", Spec().answer(0x103f43b0, {0, 1}));
            variant(list2, "103f43b0 0,0 id", Spec().answer(0x103f43b0, {0, 0}));
            variant(list2, "only 0x800000", Spec().write(w32(c2 + 0x50, 0x800000)));
            group(player, "daily s7 flags again" + tag, second, list2, 3, 28, full);
        }
    }

    // ---- the counter's review (0x1012eb48..0x1012eda4) and the contract's age (0x1012eda4..0x1012f430) ----
    {
        const auto q = p;
        const auto c = contract;
        Spec base;
        quiet(base, q, c);
        base.write(nibble(c, 3)).write(w8(q + 0x61, 5));
        base.answer(0x10309680, {0}).answer(0x10309940, {0});
        base.constant = 0;
        std::vector<Variant> list;
        for (const std::uint32_t n : {0u, 1u, 2u, 8u, 9u, 10u, 11u, 15u}) variant(list, "counter " + std::to_string(n), Spec().write(nibble(c, n)));
        for (const std::uint32_t form : {0u, 26u, 27u, 28u, 127u, 0x80u, 0xe4u, 0xffu, 0x9cu}) variant(list, "form " + std::to_string(form), Spec().write(w8(q + 0x61, form)));
        group(player, "daily s7 review" + tag, base, list, 4, 28, full);
        // The statistics object's own routines run (not answered): they save the registers r13..r16 the draw left, which the call trace compares.
        if (full) for (const std::uint32_t n : {0u, 1u, 3u, 9u}) {
            Spec spec = base;
            spec.answers.erase(0x10309680);
            spec.answers.erase(0x10309940);
            spec.write(nibble(c, n));
            cases.push_back(make(player, tag + "daily s7 review real statistics counter " + std::to_string(n), spec));
        }

        {
        std::uint32_t nation_a = 0, nation_b = 0;
        for (const auto nation : nations) {
            if (nation == nation_of(club)) continue;
            if (nation_a == 0) nation_a = nation;
            else if (nation_b == 0) nation_b = nation;
        }
        // The contract's age: the counter below 10 with a nonzero draw (samples 60: 60 % 82 is not 0), then the sample % 30 test.
        Spec age;
        quiet(age, q, c);
        age.write(nibble(c, 3)).write(w8(q + 0x61, 5)).write(w32(q + 0xc, nation_a)).write(w32(q + 0x10, nation_b)).write(w32(c + 0x50, 0x20)).write(w8(c + 0x4c, 0x9c));
        age.write(w8(q + 0x65, 3)).write(w8(q + 0x66, 3)).write(w16(record + 0xa, 0x1000)).write(w8(nation_a + 0x117, 0x10)).write(w8(nation_of(club) + 0x117, 0x10));
        for (const auto& w : start_days(c, 300)) age.write(w);
        age.answer(0x10003dc0, {0}).answer(0x103f43b0, {0}).answer(0x10006900, {0}).answer(0x1037fa80, {0}).answer(0x10309680, {0}).answer(0x10309940, {0});
        age.constant = 60;
        // the whole pool 60: the review's draw (60 % 82) is not 0, the sample tests (% 30, % 12) are
        std::vector<Variant> aged;
        for (const std::int32_t target : {10, 50, 51, 299, 499, 500, 600, 0}) {
            Spec spec;
            for (const auto& w : start_days(c, target)) spec.write(w);
            variant(aged, "days " + std::to_string(target), spec);
        }
        for (const std::uint32_t n : {0u, 1u, 4u, 9u, 10u, 15u}) variant(aged, "counter " + std::to_string(n), Spec().write(nibble(c, n)));
        for (const std::uint32_t morale : {0u, 0x9cu, 0x64u, 0xcdu, 0xceu, 0xcfu}) variant(aged, "morale " + hex(morale), Spec().write(w8(c + 0x4c, morale)));
        for (const std::int32_t target : {10, 50, 500, 600}) {
            Spec spec;
            spec.write(nibble(c, 5));
            for (const auto& w : start_days(c, target)) spec.write(w);
            variant(aged, "counter 5 days " + std::to_string(target), spec);
        }
        variant(aged, "flag 0x20 clear", Spec().write(w32(c + 0x50, 0)));
        variant(aged, "flag 0x20000", Spec().write(w32(c + 0x50, 0x20000)));
        variant(aged, "flag both", Spec().write(w32(c + 0x50, 0x20020)));
        variant(aged, "nation = person's", Spec().write(w32(q + 0xc, nation_of(club))));
        variant(aged, "second nation = club's", Spec().write(w32(q + 0x10, nation_of(club))));
        variant(aged, "form 10", Spec().write(w8(q + 0x61, 10)));
        variant(aged, "form 9", Spec().write(w8(q + 0x61, 9)));
        variant(aged, "10003dc0 1", Spec().answer(0x10003dc0, {1}));
        variant(aged, "103f43b0 1", Spec().answer(0x103f43b0, {1}));
        variant(aged, "drive 5", Spec().write(w8(q + 0x65, 5)));
        variant(aged, "drive 4", Spec().write(w8(q + 0x65, 4)));
        variant(aged, "bearing 0", Spec().write(w8(q + 0x66, 0)));
        variant(aged, "bearing 7", Spec().write(w8(q + 0x66, 7)));
        variant(aged, "no player record", Spec().write(w32(q + 0x14, 0)));
        variant(aged, "rating 0xcb2", Spec().write(w16(record + 0xa, 0xcb2)));
        variant(aged, "rating 0xcb3", Spec().write(w16(record + 0xa, 0xcb3)));
        variant(aged, "rating_c 8000, same league", Spec().write(w16(record + 0xc, 8000)).write(w32(nation_a + 0x74, scenario.r32(nation_of(club) + 0x74))));
        variant(aged, "rating_c 7000, same league", Spec().write(w16(record + 0xc, 7000)).write(w32(nation_a + 0x74, scenario.r32(nation_of(club) + 0x74))));
        const auto league = scenario.club(3);
        variant(aged, "league differs", Spec().write(w32(nation_a + 0x74, league)).write(w32(league + 8, scenario.global(-0x7a70) + 1)));
        variant(aged, "league the same id", Spec().write(w32(nation_a + 0x74, league)).write(w32(league + 8, scenario.global(-0x7a70))));
        variant(aged, "league none", Spec().write(w32(nation_a + 0x74, 0)));
        variant(aged, "query person", Spec().answer(0x100dc4d0, {q}));
        variant(aged, "query other", Spec().answer(0x100dc4d0, {scenario.club(5)}));
        variant(aged, "query person days 400", Spec().answer(0x100dc4d0, {q}).write(start_days(c, 400)[1]));
        // The threshold: id % 200 + 20 form + 400 - 20 (age - 20) + 50 drive + 50 ambition; the nation bytes differ.
        const auto threshold = std::int32_t(id % 200) + 5 * 20 + 400;
        for (const std::int32_t delta : {-1, 0, 1}) {
            Spec spec;
            spec.write(w8(nation_a + 0x117, 0x11)).write(w8(q + 0x65, 0)).write(w8(q + 0x67, 0)).write(set_age(q, 20));
            for (const auto& w : start_days(c, threshold + delta)) spec.write(w);
            spec.sort = true;  // the walk's end sorts, so that the registers this test leaves (r9 survives the later calls) reach a reader (0x10768300 reads r3..r10)
            variant(aged, "threshold " + std::to_string(delta), spec);
            Spec flag;
            flag.write(w8(nation_a + 0x117, 0x11)).write(w8(q + 0x65, 0)).write(w8(q + 0x67, 0)).write(w32(c + 0x50, 0)).write(start_days(c, threshold + 1)[1]);
            variant(aged, "threshold flags clear " + std::to_string(delta), flag);
        }
        variant(aged, "threshold: drive 5 ambition -5", Spec().write(w8(nation_a + 0x117, 0x11)).write(w8(q + 0x65, 5)).write(w8(q + 0x67, 0xfb)).write(set_age(q, 0x21)).write(start_days(c, 700)[1]));
        group(player, "daily s7 age" + tag, age, aged, 4, 28, full);
        // The same with the pool at 60 for every sample.
        cases.push_back(make(player, tag + "daily s7 age 60", age, constant_samples(scenario, 60, 0)));
        if (full) for (const std::int32_t target : {10, 100, 299, 301, 499})
            for (const std::uint32_t value : {60u, 120u, 0u, 30u, 12u, 360u}) {
                Spec spec = age;
                for (const auto& w : start_days(c, target)) spec.write(w);
                cases.push_back(make(player, tag + "daily s7 age days " + std::to_string(target) + " samples " + std::to_string(value), spec, constant_samples(scenario, value, 0)));
            }
        }
    }

    // ---- the injury and advice draws (0x101303d4..0x10130aac) ----
    {
        const auto q = p;
        const auto c = contract;
        Spec base;
        quiet(base, q, c);
        base.write(w8(q + 0x67, 2)).write(w8(c + 0x4c, 2)).write(w8(record + 0x34, 1)).write(w32(q + 0x1c, 0));
        base.answer(0x103d4390, {manager_record}).answer(0x10187680, {0}).answer(0x1018c340, {0}).answer(0x10003dc0, {0}).answer(0x101877e0, {100}).answer(0x10186a20, {0});
        base.answer(0x102b7c70, {0}).answer(0x100090a0, {0}).answer(0x10363ca0, {0});
        base.constant = 39;
        std::vector<Variant> list;
        for (const std::uint32_t ambition : {0u, 1u, 3u, 40u, 41u, 100u, 127u, 0x80u, 0xfbu}) variant(list, "ambition " + std::to_string(ambition), Spec().write(w8(q + 0x67, ambition)));
        for (const std::uint32_t morale : {0u, 1u, 3u, 39u, 127u, 0x80u, 0xffu}) variant(list, "morale " + std::to_string(morale), Spec().write(w8(c + 0x4c, morale)));
        for (const std::uint32_t count : {0u, 2u, 3u, 127u, 0x80u, 0xffu}) variant(list, "count " + std::to_string(count), Spec().write(w8(record + 0x34, count)));
        variant(list, "no manager", Spec().answer(0x103d4390, {0}));
        variant(list, "manager byte 0", Spec().write(w8(manager_record + 0x15, 0)));
        variant(list, "manager byte -1", Spec().write(w8(manager_record + 0x15, 0xff)));
        variant(list, "record set", Spec().write(w32(q + 0x1c, scenario.r32(person_of(staff[0]) + 0x1c))));
        variant(list, "injury 2", Spec().answer(0x10187680, {2}));
        variant(list, "injury 1", Spec().answer(0x10187680, {1}));
        variant(list, "no contract", Spec().answer(0x10082f90, {0}));
        variant(list, "1018c340 1", Spec().answer(0x1018c340, {1}));
        variant(list, "1018c340 0x100", Spec().answer(0x1018c340, {0x100}));
        variant(list, "10003dc0 1", Spec().answer(0x10003dc0, {1}));
        variant(list, "10003dc0 0x100", Spec().answer(0x10003dc0, {0x100}));
        for (const std::uint32_t base_value : {0u, 3900u, 3901u, 12000u, 11900u, 0xffff0000u}) variant(list, "101877e0 " + std::to_string(base_value), Spec().answer(0x101877e0, {base_value}));
        variant(list, "102b7c70 1", Spec().answer(0x102b7c70, {1}));
        variant(list, "ability 0x1f40", Spec().answer(0x101877e0, {3900 + 0x1f40}));
        variant(list, "ability 0x1f41", Spec().answer(0x101877e0, {3900 + 0x1f41}));
        group(player, "daily s7 injury" + tag, base, list, 4, 28, full);
        // Constant samples: the pairs (value, ambition) are the grid's; the later ones make the draws reach the edges of the section's own tests with every sample alike:
        // the chance of the injury draw (the sample % 40 * 100 / the count against the sample % 750 + 1000, equal for 14250 at an ambition of 2 or 3, for 2250 at 0, 23250 at 1,
        // 35250 at 4), and the floor of the limit (an ambition of -5 gives a negative base, so the limit is the floor 20, which the samples 20, 40, 42 and 3200 tell from 21).
        if (full) for (const auto& [value, ambition] : std::vector<std::pair<std::uint32_t, std::uint32_t>>{
                 {39, 2}, {38, 2}, {40, 2}, {0, 2}, {1, 2}, {77, 2}, {0xffff, 2}, {789, 2}, {1500, 2}, {39, 100}, {0xffff, 100}, {1500, 127},
                 {14250, 2}, {14250, 3}, {2250, 0}, {14250, 0}, {23250, 1}, {35250, 4}, {20, 0xfb}, {40, 0xfb}, {42, 0xfb}, {3200, 0xfb}, {0, 0xfb}}) {
            Spec spec = base;
            spec.write(w8(q + 0x67, ambition));
            spec.constant = value;
            cases.push_back(make(player, tag + "daily s7 injury samples " + std::to_string(value) + " ambition " + std::to_string(ambition), spec));
        }
    }

    // ---- the day's test, develop, and the closing draws (0x10130aac..0x10130f5c) ----
    {
        const auto q = p;
        const auto c = contract;
        const auto row = contracts + id * 0x64;
        Spec base;
        quiet(base, q, c);
        base.write(w16(record + 0xa, 0x7000)).write(w16(record + 0xc, 5000)).write(w8(q + 0x5e, 20)).write(w8(row + 0xc, scenario.u8(row + 0xc) & 0x0f)).write(w32(c + 0x50, 1));
        base.answer(0x100d3150, {1}).answer(0x10363ca0, {0});
        base.constant = 0;
        std::vector<Variant> list;
        for (const std::uint32_t rating : {0u, 1u, 100u, 5000u, 8000u, 28672u, 32767u, 0x8000u}) variant(list, "rating_a " + std::to_string(rating), Spec().write(w16(record + 0xa, rating)));
        for (const std::uint32_t rating : {0u, 2999u, 3000u, 3001u, 20000u}) variant(list, "rating_c " + std::to_string(rating), Spec().write(w16(record + 0xc, rating)));
        for (const std::uint32_t years : {0u, 1u, 9u, 10u, 200u}) variant(list, "years " + std::to_string(years), Spec().write(w8(q + 0x5e, years)));
        variant(list, "row nibble 1", Spec().write(w8(row + 0xc, (scenario.u8(row + 0xc) & 0x0f) | 0x10)));
        variant(list, "row nibble 15", Spec().write(w8(row + 0xc, scenario.u8(row + 0xc) | 0xf0)));
        variant(list, "flags 0", Spec().write(w32(c + 0x50, 0)));
        variant(list, "flags negative", Spec().write(w32(c + 0x50, 0x80000000)));
        variant(list, "no contract", Spec().answer(0x10082f90, {0}));
        variant(list, "no contract, 100d3150 0", Spec().answer(0x10082f90, {0}).answer(0x100d3150, {0}));
        variant(list, "100d3150 0", Spec().write(w32(c + 0x50, 0)).answer(0x100d3150, {0}));
        variant(list, "competition", Spec().write(w32(club + 0x30, 0)));
        variant(list, "no club", Spec().answer(0x10082f20, {0}));
        group(player, "daily s7 closing" + tag, base, list, 4, 28, full);
        if (full) sweep(player, "daily s7 closing low" + tag, merged(base, Spec().write(w16(record + 0xa, 4800))), 28);
        if (full) sweep(player, "daily s7 closing low competition" + tag, merged(base, Spec().write(w16(record + 0xa, 4800)).write(w32(club + 0x30, 0))), 28);
        // The closing draws after the sample % 17 test (constant samples 1 and 20; 20 reaches the last draw's morale question): the base's samples of 0 end it there.
        // On the person's own cycle day the typed day test holds and develop runs; its answer decides the sort flag. Several samples, since develop draws.
        if (full) for (std::uint32_t seed = 1; seed <= 6; ++seed) {
            Spec spec = base;
            spec.constant.reset();
            spec.write(w16(date, std::uint32_t(id % 365)));
            cases.push_back(make(player, tag + "daily s7 closing cycle day seed " + std::to_string(seed), spec, samples(scenario, seed, seed * 0x777)));
        }
        if (full) for (const std::uint32_t value : {1u, 20u}) {
            Spec spec = merged(base, Spec().write(w16(record + 0xa, 4800)).write(w32(club + 0x30, 0)));
            spec.constant = value;
            sweep(player, "daily s7 closing tail constant " + std::to_string(value) + tag, spec, 30);
        }
        // Constant samples against the record's rating: the closing draws' tests at their edges (the first test is rating > sample % 3000 + 5000: a rating of 5001 with a
        // sample of 0 is its edge, and with the years at 0 the other branch gives the opposite answer; 17 is the question's own remainder; 0xfffe makes the wide draw cross its cap).
        if (full) {
            for (const std::uint32_t value : {0u, 1u, 17u, 34u, 20u, 340u, 3000u, 3001u, 7999u, 0xffffu, 0xfffeu, 60u, 5u})
                for (const std::uint32_t rating : {0x7000u, 4800u}) {
                    Spec spec = base;
                    spec.write(w16(record + 0xa, rating));
                    spec.constant = value;
                    cases.push_back(make(player, tag + "daily s7 closing samples " + std::to_string(value) + " rating " + std::to_string(rating), spec));
                    Spec staffless = spec;
                    staffless.write(w32(club + 0x30, 0));
                    cases.push_back(make(player, tag + "daily s7 closing no competition samples " + std::to_string(value) + " rating " + std::to_string(rating), staffless));
                }
            for (const std::uint32_t value : {0u, 1u, 7u, 2999u, 20u}) {
                for (const std::int32_t offset : {0, 1, 2}) {
                    Spec spec = base;
                    spec.write(w16(record + 0xa, value % 3000 + 5000 + offset)).write(w8(q + 0x5e, 0));
                    spec.constant = value;
                    cases.push_back(make(player, tag + "daily s7 closing edge samples " + std::to_string(value) + " offset " + std::to_string(offset), spec));
                }
            }
        }
    }
    };
    const std::vector<unsigned> chosen{players[1], players[2], players[3]};  // players that the day's pass takes to this section under every group's pokes (checked with a draw log: the early groups' people near the end of the list did not reach it)
    for (unsigned n = 0; n < chosen.size(); ++n) player_groups(chosen[n], std::to_string(chosen[n]), n == 0);

    // ---- the staff arm (0x1012f430..0x1012faa4): a person without a player record ----
    for (const auto who : {staff[0], staff[staff.size() / 2]}) {
        const auto q = person_of(who);
        const auto c = contract_of(q);
        const auto rec = scenario.r32(q + 0x1c);
        const auto k = scenario.r32(q + person_at::club);
        Spec base;
        base.write(nibble(c, 3)).write(w8(q + 0x61, 5)).write(w8(q + 0x62, 7)).write(set_age(q, 30)).write(w16(rec + 0x24, 50)).write(w16(rec + 0x26, 100)).write(w16(rec + 0x2a, 80));
        base.answer(0x10309680, {0}).answer(0x10309940, {0}).answer(0x100c3870, {0});
        base.constant = 0;
        std::vector<Variant> list;
        for (const std::uint32_t n : {0u, 1u, 2u, 8u, 9u, 10u, 15u}) variant(list, "counter " + std::to_string(n), Spec().write(nibble(c, n)));
        for (const std::uint32_t form : {0u, 27u, 127u, 0x80u, 0xffu}) variant(list, "form " + std::to_string(form), Spec().write(w8(q + 0x61, form)));
        for (const std::uint32_t age : {10u, 0x27u, 0x28u, 0x29u, 0x7fu, 0x80u}) variant(list, "age " + hex(age), Spec().write(set_age(q, age)));
        variant(list, "job 5", Spec().write(w8(q + 0x62, 5)));
        variant(list, "job 12", Spec().write(w8(q + 0x62, 12)));
        variant(list, "no club", Spec().answer(0x10082f20, {0}));
        variant(list, "no contract", Spec().answer(0x10082f90, {0}));
        variant(list, "no record", Spec().write(w32(q + 0x1c, 0)));
        variant(list, "limit 0", Spec().write(w16(rec + 0x26, 0)));
        variant(list, "limit negative", Spec().write(w16(rec + 0x26, 0xff00)));
        variant(list, "value negative", Spec().write(w16(rec + 0x24, 0xff00)));
        variant(list, "value 200", Spec().write(w16(rec + 0x24, 200)));
        variant(list, "base negative", Spec().write(w16(rec + 0x2a, 0xff80)));
        variant(list, "base 30000", Spec().write(w16(rec + 0x2a, 30000)));
        variant(list, "reputation 20000", Spec().write(w16(k + 0x1ec, 20000)));
        variant(list, "reputation -20000", Spec().write(w16(k + 0x1ec, 0xb1e0)));
        variant(list, "reputation 1", Spec().write(w16(k + 0x1ec, 1)));
        variant(list, "value -1", Spec().write(w16(rec + 0x24, 0xffff)).write(w16(k + 0x1ec, 0)));
        group(who, "daily s7 staff", base, list, 4, 28, who == staff[0]);
        if (who == staff[0]) for (const auto& [age, value] : {std::pair{30u, 1u}, std::pair{30u, 0u}, std::pair{50u, 0u}, std::pair{50u, 20u}}) {
            Spec spec = base;
            spec.write(set_age(q, age));
            spec.constant = value;
            sweep(who, "daily s7 staff age " + hex(age) + " constant " + std::to_string(value), spec, 28);
        }
        if (who == staff[0]) for (const std::uint32_t age : {10u, 30u, 0x28u, 50u})
            for (const std::uint32_t value : {0u, 1u, 3u, 4u, 5u, 8u, 12u, 20u, 60u, 61u, 0xffffu}) {
                Spec spec = base;
                spec.write(set_age(q, age));
                spec.constant.reset();
                cases.push_back(make(who, "daily s7 staff age " + hex(age) + " samples " + std::to_string(value), spec, constant_samples(scenario, value, 0)));
            }
    }

    // ---- a staff person without a club (the staff arm stops at the club test; the tail runs for days 361..524 with the record at +0x1c) ----
    for (const auto who : {staff[0], staff[staff.size() / 2], staff[staff.size() - 1]}) {
        const auto q = person_of(who);
        const auto record_s = scenario.r32(q + 0x1c);
        const auto nation_a = nations[0] == scenario.r32(q + 0xc) ? nations[1] : nations[0];
        Spec base;
        base.answer(0x10082f20, {0}).write(w8(q + 0x5e, 5)).write(w32(q + 0xc, nation_a)).write(w8(nation_a + 0x120, 0)).write(w16(record_s + 0x24, 60)).write(w16(record_s + 0x26, 100)).write(w16(record_s + 0x2a, 200));
        for (const auto& w : joined_days(q, 400)) base.write(w);
        std::vector<Variant> list;
        for (const std::int32_t target : {0, 70, 71, 360, 361, 362, 400, 524, 525, 700}) {
            Spec spec;
            for (const auto& w : joined_days(q, target)) spec.write(w);
            variant(list, "days " + std::to_string(target), spec);
        }
        for (const std::uint32_t years : {0u, 1u, 29u, 30u, 200u}) variant(list, "years " + std::to_string(years), Spec().write(w8(q + 0x5e, years)));
        variant(list, "record at +0x1c none", Spec().write(w32(q + 0x1c, 0)));
        variant(list, "record at +0x20 set", Spec().write(w32(q + 0x20, record_s)));
        variant(list, "nation byte 1", Spec().write(w8(nation_a + 0x120, 1)));
        variant(list, "nation byte -1", Spec().write(w8(nation_a + 0x120, 0xff)));
        for (const std::uint32_t value : {0u, 10u, 200u, 0xff00u}) variant(list, "record value " + std::to_string(value), Spec().write(w16(record_s + 0x24, value)));
        for (const std::uint32_t value : {0u, 100u, 0x7fffu, 0x8000u}) variant(list, "record base " + std::to_string(value), Spec().write(w16(record_s + 0x2a, value)));
        variant(list, "record value 3", Spec().write(w16(record_s + 0x24, 3)).write(w16(record_s + 0x2a, 90)));
        group(who, "daily s7 staff clubless #" + std::to_string(who), base, list, 6, 28, who == staff[0]);
        if (who == staff[0]) for (const std::uint32_t value : {0u, 7u, 30u, 59u}) {
            Spec spec = base;
            spec.constant = value;
            sweep(who, "daily s7 staff clubless #" + std::to_string(who) + " constant " + std::to_string(value), spec, 10);
        }
    }

    // ---- a person without a club (0x1012faa4..0x101303d4) ----
    for (const auto who : {players[1], players[2], players[3]}) {
        const auto nation_a = nations[0] == nation_of(scenario.r32(person_of(players[1]) + person_at::club)) ? nations[1] : nations[0];
        const auto q = person_of(who);
        // The person's own cycle day (the id's remainder by 365): the day's pass runs him without a club or a rating of 4750.
        const std::int32_t day_q = std::int32_t(scenario.r32(q) % 365);
        const auto some_record = scenario.r32(person_of(staff[0]) + 0x1c);
        const auto record_q = scenario.r32(q + person_at::player);
        Spec base;
        base.write(w16(date, std::uint32_t(day_q)));
        base.answer(0x10082f20, {0}).write(w32(q + 0x1c, some_record)).write(w32(q + 0x20, 0)).write(w8(q + 0x5e, 5)).write(w32(q + 0xc, nation_a)).write(w8(nation_a + 0x120, 0));
        base.write(w16(record_q + 4, 100)).write(w16(record_q + 0xa, 400)).write(w16(record_q + 0xc, 600)).write(w16(some_record + 0x24, 60)).write(w16(some_record + 0x26, 100)).write(w16(some_record + 0x2a, 200));
        for (const auto& w : joined_days(q, 400, day_q)) base.write(w);
        std::vector<Variant> list;
        for (const std::int32_t target : {0, 69, 70, 71, 100, 359, 360, 361, 364, 365, 524, 525, 526, 700}) {
            Spec spec;
            for (const auto& w : joined_days(q, target, day_q)) spec.write(w);
            variant(list, "days " + std::to_string(target), spec);
        }
        for (const std::uint32_t years : {0u, 1u, 29u, 30u, 200u, 255u}) variant(list, "years " + std::to_string(years), Spec().write(w8(q + 0x5e, years)));
        variant(list, "no record", Spec().write(w32(q + 0x14, 0)));
        variant(list, "record at +0x1c none", Spec().write(w32(q + 0x1c, 0)));
        variant(list, "record at +0x20 set", Spec().write(w32(q + 0x20, some_record)));
        variant(list, "nation byte 1", Spec().write(w8(nation_a + 0x120, 1)));
        variant(list, "nation byte -1", Spec().write(w8(nation_a + 0x120, 0xff)));
        for (const std::uint32_t ability : {0u, 3u, 100u, 20000u}) variant(list, "ability " + std::to_string(ability), Spec().write(w16(record_q + 4, ability)));
        for (const std::uint32_t rating : {0u, 50u, 399u, 400u, 5000u, 0xf000u}) variant(list, "rating_a " + std::to_string(rating), Spec().write(w16(record_q + 0xa, rating)));
        for (const std::uint32_t rating : {0u, 600u, 100000u & 0xffff, 0x8000u}) variant(list, "rating_c " + std::to_string(rating), Spec().write(w16(record_q + 0xc, rating)));
        for (const std::uint32_t value : {0u, 10u, 200u, 0xff00u}) variant(list, "record value " + std::to_string(value), Spec().write(w16(some_record + 0x24, value)));
        for (const std::uint32_t value : {0u, 100u, 0x7fffu, 0x8000u}) variant(list, "record base " + std::to_string(value), Spec().write(w16(some_record + 0x2a, value)));
        group(who, "daily s7 clubless #" + std::to_string(who), base, list, 6, 28, who == players[1]);
        if (who == players[1]) for (const std::int32_t target : {100, 300, 400, 500})
            for (const std::uint32_t value : {0u, 1u, 7u, 29u, 30u, 31u, 59u, 0xffffu}) {
                Spec spec = base;
                for (const auto& w : joined_days(q, target, day_q)) spec.write(w);
                cases.push_back(make(who, "daily s7 clubless #" + std::to_string(who) + " days " + std::to_string(target) + " samples " + std::to_string(value), spec, constant_samples(scenario, value, 0)));
            }
    }

}
