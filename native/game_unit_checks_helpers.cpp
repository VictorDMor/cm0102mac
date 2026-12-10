// GAME.CPP block `helpers`: cases for the passes over the human managers, the competitions, the clubs and the ranking rows. The
// people, clubs and competition objects are the career's own; a case changes a field or two of them (its memory writes, applied
// on both sides and undone) or points a slot at a row it builds in the scratch area. Each case also carries, where the routine's
// meaning allows, an independent expectation (Case::verify) written from the listing.
#include "game_unit_checks.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <string_view>
#include <cstdlib>
#include <iostream>

namespace cm::aot::game_unit_checks {
namespace {
// The snapshot's r2 is not the program's TOC: a case that reads a TOC slot sets it.
constexpr std::uint32_t program_toc = 0x108bba90;
constexpr unsigned human_count = 16;
constexpr std::uint32_t person_state = 0x6b, person_club = 0x24, club_competition = 0x30;
constexpr std::uint32_t object_club_count = 0x3e, object_kind = 0x43, object_entries = 0xb0;
constexpr std::uint32_t entry_size = 0x44, entry_marker = 0x14;
constexpr std::uint32_t scratch_a = scratch_base + 0x4000;

// A competition object the passes can run on: its entry rows exist, as the original's own callers have them.
struct Usable { std::uint32_t id, object, club; };
std::vector<Usable> usable_competitions(const Scenario& s) {
    std::vector<Usable> found;
    const auto competitions = s.global(-0x7b5c);
    for (unsigned id = 0; id < s.global(-0x7b60); ++id) {
        const auto object = s.r32(competitions + 4 * id);
        if (object == 0 || s.u8(object + object_kind) != 2 || s.u16(object + object_club_count) == 0 || s.u16(object + object_club_count) > 100) continue;
        const auto rows = s.r32(object + object_entries);
        if (rows == 0 || rows >= 0x40000000) continue;
        // A club of the career that plays in it.
        for (unsigned k = 0; k < s.global(-0x7b50); ++k) {
            const auto club = s.club(k);
            const auto holder = s.r32(club + club_competition);
            if (holder != 0 && s.r32(holder) == id) { found.push_back({id, object, club}); break; }
        }
    }
    return found;
}
std::uint32_t human(const Scenario& s, unsigned ordinal) { return s.person(s.people() - human_count + ordinal); }
// Writes that make human `ordinal` a person of the given state and club.
void put_human(std::vector<Write>& to, const Scenario& s, unsigned ordinal, std::uint32_t state, std::uint32_t club) {
    to.push_back(w8(human(s, ordinal) + person_state, state));
    to.push_back(w32(human(s, ordinal) + person_club, club));
}
}

// 0x1013ae50: announces the pairings of the competitions of the human managers' clubs, once each.
GAME_UNIT_CASES("helpers_announce") {
    const auto usable = usable_competitions(scenario);
    if (usable.empty()) return;
    const auto push = [&](const std::string& label, std::vector<Write> memory) {
        cases.push_back({.entry = 0x1013ae50, .registers = {{2, program_toc}}, .memory = std::move(memory), .label = "announce " + label});
    };
    push("the career's state", {});
    std::vector<Write> same, spread, mixed;
    for (unsigned k = 0; k < human_count; ++k) {
        put_human(same, scenario, k, 1, usable[0].club);
        put_human(spread, scenario, k, 1, usable[k % usable.size()].club);
        // States other than 1 and persons without a club are passed over.
        put_human(mixed, scenario, k, k % 4 == 1 ? 2 : k % 4 == 2 ? 0 : 1, k % 4 == 3 ? 0 : usable[k % usable.size()].club);
    }
    push("every human in one club (the list holds it after the first)", same);
    push("humans spread over the competitions", spread);
    push("humans passed over by state or club", mixed);
    // A marked entry row (signed byte +0x14 nonzero) keeps a competition from being announced: the first row, then the last.
    const auto& marked = usable[usable.size() > 1 ? 1 : 0];
    for (const bool last : {false, true}) {
        auto memory = spread;
        const auto row = last ? scenario.u16(marked.object + object_club_count) - 1u : 0u;
        memory.push_back(w8(scenario.r32(marked.object + object_entries) + row * entry_size + entry_marker, 0x80));
        push(last ? "a marked last row" : "a marked first row", memory);
    }
    // A competition with no rows is announced (the row loop never runs); a club without a competition holder is passed over.
    auto empty = spread;
    empty.push_back(w16(usable[0].object + object_club_count, 0));
    push("a competition with no rows", empty);
    auto bare = spread;
    bare.push_back(w32(usable[0].club + club_competition, 0));
    push("a club without a competition holder", bare);
    // A holder naming an id with no object: a word in scratch holds the id of an absent entry of the table.
    for (unsigned id = 0; id < scenario.global(-0x7b60); ++id)
        if (scenario.r32(scenario.global(-0x7b5c) + 4 * id) == 0) {
            auto absent = spread;
            absent.push_back(w32(scratch_a, id));
            absent.push_back(w32(usable[0].club + club_competition, scratch_a));
            push("a holder naming a competition with no object", absent);
            break;
        }
}
}
namespace cm::aot::game_unit_checks {
// 0x1013afc0: the chain step on a competition that is active, and on each competition its +0x20 id names.
GAME_UNIT_CASES("helpers_chain") {
    const auto usable = usable_competitions(scenario);
    const auto objects = scenario.global(-0x7b5c);
    const auto push = [&](const std::string& label, std::uint32_t object, std::vector<Write> memory = {}) {
        cases.push_back({.entry = 0x1013afc0, .registers = {{2, program_toc}, {3, object}}, .memory = std::move(memory), .label = "chain " + label});
    };
    // The competitions 0x104646d0 accepts at once: the three ids the unit's words name.
    std::vector<std::uint32_t> specials;
    for (const int slot : {-0x6888, -0x67bc, -0x6734}) {
        const auto id = scenario.global(slot);
        if (id < scenario.global(-0x7b60) && scenario.r32(objects + 4 * id) != 0) specials.push_back(id);
    }
    // Every competition object of the table, with the chain step's statistics rows answered as none (an object that is not a league may not take
    // the step for real, and the step is called typed, never answered): the activity test and the walk along the +0x20 ids alone are compared.
    for (unsigned id = 0; id < scenario.global(-0x7b60); ++id) {
        const auto object = scenario.r32(objects + 4 * id);
        if (object == 0) continue;
        cases.push_back({.entry = 0x1013afc0, .registers = {{2, program_toc}, {3, object}}, .label = "chain object " + hex(id) + " (rows answered: none)", .answers = {{0x10459db0, 0}}});
    }
    for (const auto id : specials) push("special competition " + hex(id), scenario.r32(objects + 4 * id));
    for (const auto& item : usable) push("usable competition " + hex(item.id), item.object);
    // A chain of three: the special (or first usable) competition names the second, the second the third, the third ends it.
    std::vector<std::uint32_t> ids = specials;
    for (const auto& item : usable) if (ids.size() < 3 && std::ranges::find(ids, item.id) == ids.end()) ids.push_back(item.id);
    if (ids.size() >= 3) {
        const auto object = [&](unsigned k) { return scenario.r32(objects + 4 * ids[k]); };
        push("a chain of three", object(0), {w32(object(0) + 0x20, ids[1]), w32(object(1) + 0x20, ids[2]), w32(object(2) + 0x20, 0xffffffffu)});
        push("a chain of two", object(0), {w32(object(0) + 0x20, ids[1]), w32(object(1) + 0x20, 0xffffffffu)});
    }
    // The next id names an entry the table has no object for: the chain ends there.
    if (!specials.empty())
        for (unsigned id = 0; id < scenario.global(-0x7b60); ++id)
            if (scenario.r32(objects + 4 * id) == 0) {
                const auto object = scenario.r32(objects + 4 * specials[0]);
                push("a chain to an absent entry", object, {w32(object + 0x20, id)});
                break;
            }
}

// 0x1013edd0: the club's 50 squad slots: a person with a contract who dislikes a squad-mate, on the day their id cancels
// the day modulo 14. The persons are the career's (the first 14 have ids 0-13; the ones in one club share its row).
GAME_UNIT_CASES("helpers_squad") {
    const auto club_of = [&](unsigned person) { return scenario.r32(scenario.person(person) + person_club); };
    const auto prefs_of = [&](unsigned person) { return scenario.r32(scenario.person(person) + 0x18); };
    // Persons 1, 3, 8 and 12 play for one club; person 0 and 2 for others.
    const auto club = club_of(3);
    if (club == 0 || club_of(1) != club || club_of(8) != club || club_of(12) != club) return;
    const auto date = scenario.toc(-0x7b80);
    const auto slots = [&](std::initializer_list<unsigned> persons) {
        std::vector<Write> writes;
        for (unsigned slot = 0; slot < 50; ++slot) writes.push_back(w32(club + 0x98 + 4 * slot, 0));
        unsigned slot = 0;
        for (const auto person : persons) writes.push_back(w32(club + 0x98 + 4 * slot++, person ? scenario.person(person) : 0));
        return writes;
    };
    // Person `from` dislikes the persons listed: the preferences' disliked staff list (of three) holds their addresses.
    const auto dislikes = [&](unsigned from, std::initializer_list<unsigned> ids) {
        std::vector<Write> writes;
        unsigned k = 0;
        for (const auto other : ids) writes.push_back(w32(prefs_of(from) + 0x28 + 4 * k++, scenario.person(other)));
        for (; k < 3; ++k) writes.push_back(w32(prefs_of(from) + 0x28 + 4 * k, 0x7fff0000u + k));
        return writes;
    };
    const auto push = [&](const std::string& label, std::uint32_t at, std::vector<Write> memory, int day) {
        memory.push_back(w16(date, std::uint32_t(day)));
        cases.push_back({.entry = 0x1013edd0, .registers = {{2, program_toc}, {3, at}}, .memory = std::move(memory), .label = "squad " + label});
    };
    std::vector<Write> base = slots({1, 3, 8, 12});
    // Person 3 (id 3) settles on a day with remainder -3: -3, -17 (and 11 never, the remainder is not negative).
    auto kind_a = base;  append(kind_a, dislikes(3, {8}));  kind_a.push_back(w32(club + 0x90, scenario.person(8)));  kind_a.push_back(w32(club + 0x94, 0));
    push("disliked is the +0x90 person", club, kind_a, -3);
    push("disliked is the +0x90 person, day -17", club, kind_a, -17);
    auto kind_b = base;  append(kind_b, dislikes(3, {7, 8}));  kind_b.push_back(w32(club + 0x90, scenario.person(1)));  kind_b.push_back(w32(club + 0x94, scenario.person(8)));
    push("disliked is the +0x94 person", club, kind_b, -3);
    auto kind_c = base;  append(kind_c, dislikes(3, {12}));  kind_c.push_back(w32(club + 0x90, scenario.person(8)));  kind_c.push_back(w32(club + 0x94, scenario.person(1)));
    push("disliked is neither", club, kind_c, -3);
    push("the day does not cancel the id", club, kind_c, -2);
    push("the day is positive", club, kind_c, 3);
    auto none = base;  append(none, dislikes(3, {}));
    push("nobody disliked", club, none, -3);
    // Person 1 (id 1) in the first slot dislikes person 12 (last): settles on day -1; person 3 dislikes nobody there.
    auto first = base;  append(first, dislikes(1, {12}));  append(first, dislikes(3, {}));  first.push_back(w32(club + 0x90, scenario.person(12)));
    push("the first slot's person settles", club, first, -1);
    push("the empty squad", club, slots({}), -3);
    // No contract: the person's club is another one, so the lookup at this club answers 0.
    const auto other = club_of(0);
    if (other != 0 && other != club) {
        std::vector<Write> foreign;
        for (unsigned slot = 0; slot < 50; ++slot) foreign.push_back(w32(other + 0x98 + 4 * slot, 0));
        foreign.push_back(w32(other + 0x98, scenario.person(3)));  foreign.push_back(w32(other + 0x9c, scenario.person(8)));
        append(foreign, dislikes(3, {8}));
        push("a person with no contract at the club", other, foreign, -3);
    }
    // Person 0 (id 0) settles on a day with remainder 0.
    auto zero = slots({0, 8});  append(zero, dislikes(0, {8}));  zero.push_back(w32(club + 0x90, scenario.person(8)));
    push("person 0 on day 14", club, zero, 14);
    push("person 0 on day 0", club, zero, 0);
}

// 0x1011b680: the notification to every competition object, then (flag's low byte set) the fixture manager.
GAME_UNIT_CASES("helpers_notify") {
    for (const std::uint32_t flag : {0u, 1u, 0x100u, 0x1ffu, 0x80u, 0xffffffffu})
        cases.push_back({.entry = 0x1011b680, .registers = {{2, program_toc}, {3, flag}}, .label = "notify flag " + hex(flag)});
}

namespace {
// A double written as two words (the guest's byte order).
void put_double(std::vector<Write>& to, std::uint32_t at, std::uint64_t bits) {
    to.push_back(w32(at, std::uint32_t(bits >> 32)));
    to.push_back(w32(at + 4, std::uint32_t(bits)));
}
constexpr std::uint64_t quiet_nan = 0x7ff8000000000000ull, infinity = 0x7ff0000000000000ull;
}

// 0x1011b710: the club reputations rescaled by the statistics row (answered with a row in scratch: the lookup 0x10459b50 is
// still generated), over every club of the career that has a competition with statistics.
GAME_UNIT_CASES("helpers_reputation") {
    const auto row = scratch_base + 0x7000;
    const auto objects = scenario.global(-0x7b5c);
    const auto constants = scenario.toc(-0x54f4);
    // The row: games (+4), the four marks (+0x75..+0x78).
    const auto make_row = [&](unsigned games, unsigned m75, unsigned m76, unsigned m77, unsigned m78) {
        return std::vector<Write>{w8(row + 4, games), w8(row + 0x75, m75), w8(row + 0x76, m76), w8(row + 0x77, m77), w8(row + 0x78, m78)};
    };
    const auto set_teams = [&](std::int16_t teams) {
        std::vector<Write> writes;
        for (unsigned id = 0; id < scenario.global(-0x7b60); ++id) {
            const auto object = scenario.r32(objects + 4 * id);
            if (object != 0 && scenario.r32(object + 8) != 0) writes.push_back(w16(object + object_club_count, std::uint32_t(std::uint16_t(teams))));
        }
        return writes;
    };
    const auto push = [&](const std::string& label, std::vector<Write> memory, std::uint32_t answer = row) {
        cases.push_back({.entry = 0x1011b710, .registers = {{2, program_toc}}, .memory = std::move(memory), .label = "reputation " + label,
                         .answers = {{0x10459b50, answer}}, .clear_fpscr = true});
    };
    // An independent expectation for the first case, in host doubles from the listing's formula: every club's reputation after the call
    // is either what it was (the club did not qualify) or the scaled one, and some club changed.
    struct Before { std::int32_t reputation, teams; };
    std::vector<Before> before;
    for (unsigned k = 0; k < scenario.global(-0x7b50); ++k) {
        const auto holder = scenario.r32(scenario.club(k) + club_competition);
        const auto id = holder != 0 ? scenario.r32(holder) : 0xffffffffu;
        const auto object = id < scenario.global(-0x7b60) ? scenario.r32(objects + 4 * id) : 0;
        before.push_back({std::int16_t(scenario.u16(scenario.club(k) + 0x1ec)), object ? std::int16_t(scenario.u16(object + object_club_count)) : 0});
    }
    const auto clubs = scenario.global(-0x7be8);
    const auto qualifying = [=](State& s) {
        const auto constant = [&](std::uint32_t offset) { return std::bit_cast<double>(s.memory.read<8>(constants + offset)); };
        unsigned changed = 0;
        for (std::size_t k = 0; k < before.size(); ++k) {
            const auto reputation = std::int16_t(s.memory.read<2>(clubs + k * 0x248 + 0x1ec));
            if (reputation == before[k].reputation) continue;
            const double teams = before[k].teams;
            const double share = constant(0x38) * 30.0 / (2.0 * (teams - 1.0));
            double factor = constant(0x30) - share;
            if (factor < constant(0x40)) factor = constant(0x40);
            const double scaled = double(before[k].reputation) * (constant(0x18) + double(20 - 10) / (teams * factor));
            if (!(scaled > -2147483648.0 && scaled < 2147483648.0) || std::int16_t(std::int32_t(scaled)) != reputation) return false;
            ++changed;
        }
        return changed > 0;
    };
    cases.push_back({.entry = 0x1011b710, .registers = {{2, program_toc}}, .memory = make_row(30, 20, 10, 3, 5), .label = "reputation expected values",
                     .answers = {{0x10459b50, row}}, .verify = qualifying, .clear_fpscr = true});
    push("the career's own counts, a row that qualifies", make_row(30, 20, 10, 3, 5));
    push("no row", {}, 0);
    push("games 6 (not above 6)", make_row(6, 20, 10, 3, 5));
    push("games 7", make_row(7, 20, 10, 3, 5));
    push("games 255", make_row(255, 200, 10, 3, 5));
    push("the +0x77 and +0x78 marks equal", make_row(30, 20, 10, 4, 4));
    push("the +0x75 and +0x76 marks equal", make_row(30, 10, 10, 3, 5));
    push("the +0x76 mark above +0x75", make_row(30, 5, 200, 3, 5));
    for (const std::int16_t teams : {std::int16_t(1), std::int16_t(2), std::int16_t(3), std::int16_t(24), std::int16_t(0x7fff), std::int16_t(-5), std::int16_t(0)}) {
        auto memory = make_row(30, 20, 10, 3, 5);
        append(memory, set_teams(teams));
        push("teams " + std::to_string(teams), memory);
        auto many = make_row(255, 10, 200, 3, 5);
        append(many, set_teams(teams));
        push("teams " + std::to_string(teams) + ", many games", many);
    }
    // The unit's doubles: 0x30 less the share (the base), 0x40 (its floor), 0x18, 0x38 (the share's factor).
    for (const auto& [name, at, bits] : {std::tuple{"base NaN", 0x30u, quiet_nan}, {"floor NaN", 0x40u, quiet_nan}, {"floor above the base", 0x40u, 0x4059000000000000ull},
                                       {"base infinite", 0x30u, infinity}, {"step zero", 0x18u, 0ull}, {"share factor NaN", 0x38u, quiet_nan}}) {
        auto memory = make_row(30, 20, 10, 3, 5);
        put_double(memory, constants + at, bits);
        push(name, memory);
    }
}

// 0x10131520: the ranking rows' history on the first day of a month (the statics start the table on the first call).
GAME_UNIT_CASES("helpers_ranking") {
    const auto date = scenario.toc(-0x7b80), starts = scenario.toc(-0x7460), rows = scenario.global(-0x7b98), count_at = scenario.toc(-0x7b04);
    const auto guard = program_toc - 0x3956, fresh = program_toc - 0x3955;
    const auto start_of = [&](unsigned month) { return scenario.u16(starts + 2 * month); };
    const auto row_at = [&](unsigned k) { return rows + k * 0x128; };
    const auto push = [&](const std::string& label, std::vector<Write> memory) {
        cases.push_back({.entry = 0x10131520, .registers = {{2, program_toc}}, .memory = std::move(memory), .label = "ranking " + label, .clear_fpscr = true});
    };
    const auto statics = [&](unsigned guard_value, unsigned fresh_value) { return std::vector<Write>{w8(guard, guard_value), w8(fresh, fresh_value)}; };
    push("not the first day of a month", statics(1, 0));
    for (const unsigned month : {0u, 1u, 6u, 10u}) {
        auto memory = statics(1, 0);
        memory.push_back(w16(date, start_of(month)));
        push("the first day of month " + std::to_string(month), memory);
    }
    // The first call: the guard unset starts the table, the flag set copies each row's first value over its history.
    for (const auto& [name, g, f] : {std::tuple{"first call (guard unset)", 0u, 0u}, {"table flagged new", 1u, 1u}}) {
        auto memory = statics(g, f);
        memory.push_back(w16(date, start_of(3)));
        push(name, memory);
    }
    // The last month's first day folds each row's points in and shifts its history: rows with every month count, points and newest value.
    auto fold = statics(1, 0);
    fold.push_back(w16(date, start_of(11)));
    const std::uint32_t months[] = {0, 5, 11, 12, 100, 0xff, 0x80, 1};
    const std::uint32_t points[] = {0, 100, 0xff9c, 0x7fff, 0x8000, 12, 1, 0xffff};
    for (unsigned k = 0; k < 8; ++k) {
        fold.push_back(w8(row_at(k) + 0x121, months[k]));
        fold.push_back(w16(row_at(k) + 0xac, points[k]));
    }
    put_double(fold, row_at(1) + 0x30, quiet_nan);
    put_double(fold, row_at(2) + 0x30, infinity);
    put_double(fold, row_at(3) + 0x08, 0xfff0000000000000ull);
    put_double(fold, row_at(4) + 0x30, 0x8000000000000000ull);
    put_double(fold, row_at(3) + 0x30, 0x8000000000000000ull);  // months 12: a -0.0 that a fold of zero would turn into +0.0
    {
        // The expectation: each of the first eight rows' history moves down one place, the newest value takes in the points
        // when the row has fewer than 12 months (a signed byte), and the newest value and the month count restart.
        const auto constants = scenario.toc(-0x54f4);
        struct Row { std::uint64_t history[6]; std::uint32_t months, points; };
        std::vector<Row> before;
        for (unsigned k = 0; k < 8; ++k) {
            Row row{};
            for (unsigned h = 0; h < 6; ++h) row.history[h] = (std::uint64_t(scenario.r32(row_at(k) + 8 * (h + 1))) << 32) | scenario.r32(row_at(k) + 8 * (h + 1) + 4);
            row.months = months[k];
            row.points = std::uint32_t(std::int16_t(points[k]));
            before.push_back(row);
        }
        before[1].history[5] = quiet_nan;
        before[2].history[5] = infinity;
        before[3].history[0] = 0xfff0000000000000ull;
        before[4].history[5] = 0x8000000000000000ull;
        before[3].history[5] = 0x8000000000000000ull;
        const auto expect = [=, rows_at = rows](State& s) {
            const auto row_at = [&](unsigned k) { return rows_at + k * 0x128; };
            const auto constant = [&](std::uint32_t offset) { return std::bit_cast<double>(s.memory.read<8>(constants + offset)); };
            const auto same = [](std::uint64_t a, std::uint64_t b) { return a == b || (std::isnan(std::bit_cast<double>(a)) && std::isnan(std::bit_cast<double>(b))); };
            for (unsigned k = 0; k < 8; ++k) {
                const auto& row = before[k];
                const auto at = [&](unsigned offset) { return s.memory.read<8>(row_at(k) + offset); };
                auto newest = std::bit_cast<double>(row.history[5]);
                if (std::int8_t(row.months) < 12) {
                    const double bonus = constant(0x80) * double(12 - std::int32_t(std::int8_t(row.months)));
                    newest = std::fma(bonus, double(std::int32_t(row.points)) / constant(0x50), newest);
                }
                if (!same(at(0x08), row.history[1]) || !same(at(0x10), row.history[2]) || !same(at(0x18), row.history[3]) || !same(at(0x20), row.history[4]) ||
                    !same(at(0x28), std::bit_cast<std::uint64_t>(newest)) || at(0x30) != s.memory.read<8>(constants + 0xc0) || s.memory.read<1>(row_at(k) + 0x121) != 0)
                    return false;
            }
            return true;
        };
        cases.push_back({.entry = 0x10131520, .registers = {{2, program_toc}}, .memory = fold, .label = "ranking the last month, expected history", .verify = expect, .clear_fpscr = true});
    }
    push("the last month (rows with months 0..12+, odd points and values)", fold);
    auto before = fold;
    before.push_back(w16(date, start_of(10)));
    push("the month before the last (no folding)", before);
    // The allocation of the scratch array cannot be satisfied: the assertion is reported and the pass ends.
    auto refused = statics(1, 0);
    refused.push_back(w16(date, start_of(5)));
    refused.push_back(w32(count_at, 0x10000000));
    push("the array cannot be allocated", refused);
    auto refused_new = statics(1, 0);
    refused_new.push_back(w16(date, start_of(11)));
    refused_new.push_back(w32(count_at, 0x7ffffff0));
    push("the array cannot be allocated (last month)", refused_new);
    // A small table: three rows only.
    auto small = fold;
    small.push_back(w32(count_at, 3));
    push("three rows", small);
    auto none = fold;
    none.push_back(w32(count_at, 0));
    push("no rows", none);
}

// 0x1011b330: the daily review of the human managers' news. The object `review` holds the date it last ran (a halfword day, an
// unsigned halfword year and a byte), built in scratch; the callees the pass only reaches through the career's queue and screens
// are answered on both sides (the generated screens and host queries, the rewritten news, human-manager and screen owners: the
// owners decline in a check, so the dispatcher gives the same answer to the original and to the rewrite).
GAME_UNIT_CASES("helpers_review") {
    const auto review = scratch_base + 0x8000;
    const auto date = scenario.toc(-0x7b80);
    const auto busy = scenario.toc(-0x744c);
    const auto manager = scenario.toc(-0x7bb0);
    const auto day = scenario.u16(date), year = scenario.u16(date + 2);
    const auto review_of = [&](std::uint32_t d, std::uint32_t y) { return std::vector<Write>{w16(review, d), w16(review + 2, y), w8(review + 4, 7)}; };
    struct Answers { std::uint32_t screen_a = 1, disk = 0x40, memory = 5, attention = 0, away = 0, discard = 0; };
    // The result: 1 once the pass ran, 0 only when the second pass finds nobody to open (given as `expected`).
    const auto push = [&](const std::string& label, std::vector<Write> memory, const Answers& answers, std::vector<Case::Poke> pokes = {}, std::uint32_t expected = 1) {
        cases.push_back({.entry = 0x1011b330, .registers = {{2, program_toc}, {3, review}}, .memory = std::move(memory), .label = "review " + label,
                         .answers = {{0x103556e0, answers.screen_a}, {0x101c7370, 0}, {0x10338a90, 0}, {0x1073c730, 0}, {0x1073afc0, answers.disk}, {0x1073b0b0, answers.memory},
                                     {0x102cd8b0, answers.attention}, {0x10147e70, answers.away}, {0x102ce710, 0}, {0x1001dae0, answers.discard}},
                         .pokes = std::move(pokes),
                         .verify = [expected](State& s) { return std::uint32_t(s.r<4>(guest::reg::gpr(3))) == expected; }});
    };
    const auto humans_in_play = [&](std::initializer_list<unsigned> ordinals, std::uint32_t club, std::uint32_t link) {
        std::vector<Write> writes;
        for (unsigned k = 0; k < human_count; ++k) {
            const bool on = std::ranges::find(ordinals, k) != ordinals.end();
            writes.push_back(w8(human(scenario, k) + person_state, on ? 1 : 0));
            writes.push_back(w32(human(scenario, k) + person_club, on ? club : 0));
            writes.push_back(w32(human(scenario, k) + 0x20, on ? link : 0));
        }
        return writes;
    };
    const auto a_club = usable_competitions(scenario).empty() ? 0u : usable_competitions(scenario)[0].club;
    const auto join = [](std::vector<Write> one, const std::vector<Write>& more) { append(one, more); return one; };
    // Early exit: the first screen query is 0 and the busy byte is set.
    push("early exit", join(review_of(day, year), {w8(busy, 1)}), {.screen_a = 0});
    push("screen query 0, busy byte clear", join(review_of(day, year), {w8(busy, 0)}), {.screen_a = 0});
    push("screen query nonzero, busy byte set", join(review_of(day, year), {w8(busy, 1)}), {});
    // The pass over every human (A): the same date, or little disk, or little memory.
    const Answers attended{.attention = 1}, unattended{.attention = 0};
    // Another day or year with plenty of disk and memory is the second pass (no human flagged answers 0); the same date is the first.
    for (const auto& [name, memory, answers, second_pass] : {std::tuple{"same date, attention", review_of(day, year), attended, false}, {"same date, no attention", review_of(day, year), unattended, false},
                                               {"same year, other day", review_of(day + 1, year), unattended, true}, {"same day, other year", review_of(day, year + 1), attended, true}}) {
        for (const auto& [shape, humans] : {std::pair{"the career's humans", std::vector<Write>{}}, {"one human with no club", humans_in_play({3}, 0, 0)},
                                             {"one human with a link only", humans_in_play({3}, 0, 0x1234)}, {"humans with a club", humans_in_play({0, 5, 15}, a_club, 0)},
                                             {"no human", humans_in_play({}, 0, 0)}, {"all humans", humans_in_play({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, a_club, 0)}}) {
            const bool someone = std::string_view(shape) != "no human";
            push(std::string(name) + ", " + shape, join(memory, humans), answers, {}, !second_pass || (someone && (answers.attention & 0xff) != 0 && (answers.away & 0xff) == 0) ? 1u : 0u);
        }
    }
    push("other date, disk 0x18", review_of(day + 1, year), {.disk = 0x18, .attention = 1});
    push("other date, disk 0x19, memory 2 (the second pass)", review_of(day + 1, year), {.disk = 0x19, .memory = 2, .attention = 1});
    push("other date, disk 0x1a, memory 2 (the second pass)", review_of(day + 1, year), {.disk = 0x1a, .memory = 2, .attention = 1});
    push("other date, disk 0x18, memory 9 (the first pass)", review_of(day + 1, year), {.disk = 0x18, .memory = 9, .attention = 1});
    push("other date, disk 0x7fffffff, memory 2", review_of(day + 1, year), {.disk = 0x7fffffffu, .memory = 2, .attention = 1});
    push("other date, disk 0x7fffffff, memory 0x7fffffff", review_of(day + 1, year), {.disk = 0x7fffffffu, .memory = 0x7fffffffu, .attention = 1});
    push("other date, disk 0x19, memory 1", review_of(day + 1, year), {.disk = 0x19, .memory = 1, .attention = 1});
    push("other date, disk negative", review_of(day + 1, year), {.disk = 0xffffffffu, .attention = 1});
    push("other date, memory negative", review_of(day + 1, year), {.memory = 0x80000000u, .attention = 1});
    // The second pass (B): another date, enough disk and memory.
    for (const auto& [name, answers] : {std::pair{"attention, not away", Answers{.attention = 1}}, {"attention, away", Answers{.attention = 1, .away = 1}},
                                       {"no attention", Answers{.attention = 0}}, {"low-byte-clear attention", Answers{.attention = 0x100}}, {"low-byte-set away", Answers{.attention = 1, .away = 0x101}}})
        for (const auto& [shape, humans] : {std::pair{"the career's humans", std::vector<Write>{}}, {"humans with and without a club", humans_in_play({0, 2, 5, 6, 15}, a_club, 0)},
                                             {"a link only", humans_in_play({4, 9}, 0, 0x55)}, {"all humans", humans_in_play({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, a_club, 0)}})
            push(std::string("second pass, ") + name + ", " + shape, join(review_of(day + 1, year), humans), answers, {},
                 (answers.attention & 0xff) != 0 && (answers.away & 0xff) == 0 ? 1u : 0u);
    // The manager's halfword at +0x2581ac (a busy screen) set: no human is opened.
    push("second pass, screen busy", join(review_of(day + 1, year), {w16(manager + 0x2581ac, 1)}), {.attention = 1}, {}, 0);
    // Discarded news (a human with a club that attention does not ask for) in the second pass's last loop.
    push("second pass, humans discarded", join(review_of(day + 1, year), humans_in_play({0, 5}, a_club, 0)), {.attention = 1, .discard = 9});
    // The first human opened makes the screen busy (a poke at the open call): the others are left to the last loop, which discards
    // those with a club or link and opens the rest.
    for (const auto& [name, club, link] : {std::tuple{"with a club", a_club, 0u}, {"with a link", 0u, 0x77u}, {"with neither", 0u, 0u}})
        push(std::string("second pass, the first opened then busy, the rest ") + name, join(review_of(day + 1, year), humans_in_play({0, 5, 9, 15}, club, link)), {.attention = 1, .discard = 3},
             {{0x102ce710, {w16(manager + 0x2581ac, 1)}}});
}

// 0x101317c0: the splash. Everything it calls is answered in order on both sides (the event pump, the data path, the region
// loader and its bitmap blit, fade and free, the sound player, the clock and the pooled generator's refill), so each case scripts
// the pictures that load, the sound answers and the milliseconds the waits see; the generator's cursor and salt are the career's
// own, set by a case's writes to pick the second picture and the wrap.
GAME_UNIT_CASES("helpers_splash") {
    const auto pool_cells = std::array<std::uint32_t, 3>{scratch_base + 0x9000, scratch_base + 0x9100, scratch_base + 0x9200};
    const auto cursor = scenario.toc(-0x7b84), salt = scenario.toc(-0x7b90), skip = scenario.toc(-0x7bac), player = scenario.toc(-0x7468);
    const auto width = scenario.toc(-0x746c), height = scenario.toc(-0x7470);
    const auto end = scenario.global(-0x7b88), start = scenario.toc(-0x7b8c);
    const auto sample_after = [&](std::uint32_t at) { return scenario.u16(at + 2); };
    const auto here = scenario.r32(cursor);
    struct Script {
        std::vector<std::uint32_t> regions = {pool_cells[0], pool_cells[1], pool_cells[2]};
        std::vector<std::uint32_t> finished = {};   // empty: no sound player
        std::vector<std::uint32_t> clock = {1000, 3499, 3500, 5000, 7499, 7500};  // the logo's wait, then the third picture's
        std::uint32_t remainder = 7, cursor_at = 0 /* 0: the career's */, skip = 0, window_width = 640, window_height = 480, reseed = 0x00012345;
        bool wrap = false;
    };
    const auto push = [&](const std::string& label, const Script& script) {
        std::vector<Write> memory;
        for (unsigned k = 0; k < 3; ++k) { memory.push_back(w32(pool_cells[k], 100 + 60 * k)); memory.push_back(w32(pool_cells[k] + 4, 50 + 30 * k)); }
        memory.push_back(w32(width, script.window_width));
        memory.push_back(w32(height, script.window_height));
        memory.push_back(w8(skip, script.skip));
        memory.push_back(w32(player, script.finished.empty() ? 0 : scratch_base + 0xa000));
        // The cursor: a place where the advance stays inside the pool, or the last sample (the advance wraps).
        const auto at = script.wrap ? end : script.cursor_at ? script.cursor_at : here;
        memory.push_back(w32(cursor, at));
        // The sample after the advance (or, after a wrap, the first) plus the salt leaves the remainder wanted.
        const auto after = script.wrap ? start : at + 2;
        const std::uint32_t wanted = script.remainder;
        memory.push_back(w32(salt, (wanted + 20 * 5000 - sample_after(after - 2) % 20) % 20 + 20 * 100));
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{{0x1076fe80, 0}, {0x10746280, scratch_base + 0xb000}, {0x1076b140, 0}, {0x10769460, 0}, {0x1076b7e0, 0},
                                                                    {0x10744860, 0x5151}, {0x10744700, 0}, {0x1077b770, script.reseed}};
        for (const auto region : script.regions) answers.emplace_back(0x1076b2f0, region);
        if (script.regions.empty()) answers.emplace_back(0x1076b2f0, 0);
        for (const auto value : script.finished) answers.emplace_back(0x10744c50, value);
        if (script.finished.empty()) answers.emplace_back(0x10744c50, 0);
        for (const auto value : script.clock) answers.emplace_back(0x10746a30, value);
        cases.push_back({.entry = 0x101317c0, .registers = {{2, program_toc}}, .memory = std::move(memory), .label = "splash " + label, .answers = std::move(answers)});
    };
    push("no sound, the second picture", {});
    push("no sound, the third-from-remainder picture (remainder 0)", {.remainder = 0});
    push("no sound, the remainder 19", {.remainder = 19});
    push("no sound, the pool wraps", {.wrap = true});
    push("no sound, the pool wraps (remainder 0)", {.remainder = 0, .wrap = true});
    push("no sound, the reseed's high bits dropped", {.reseed = 0xabcd1234, .wrap = true});
    push("no sound, the cursor one step before the end", {.cursor_at = end - 2});
    push("no sound, skip asked", {.skip = 1});
    push("no sound, window smaller than the pictures", {.window_width = 100, .window_height = 40});
    push("no sound, window one pixel off", {.window_width = 161, .window_height = 111});
    push("no sound, waits exactly 2.5 s then 2.4999", {.clock = {1000, 3500, 5000, 7499, 7500}});
    push("no sound, the clock wraps", {.clock = {0xfffff000u, 0xfffff9c3u, 0xfffff9c4u, 0xfffffff0u, 0x9b3, 0x9b4}});
    push("no sound, the clock one past 2.5 s", {.clock = {1000, 3501, 5000, 7501}});
    // The pictures that do not load.
    push("the logo does not load", {.regions = {0}});
    push("the second picture does not load", {.regions = {pool_cells[0], 0}});
    push("the second picture (remainder 0) does not load", {.regions = {pool_cells[0], 0}, .remainder = 0});
    push("the third picture does not load", {.regions = {pool_cells[0], pool_cells[1], 0}});
    // The sound: the first intro finishes at once; the second runs on.
    push("sound, both intros finish at once", {.finished = {0, 0}});
    push("sound, the second intro keeps running then ends", {.finished = {0, 1, 1, 0}});
    push("sound, the first intro busy twice", {.finished = {1, 1, 0, 0}});
    push("sound, busy and skip asked", {.finished = {1}, .skip = 1});
    push("sound, the second intro running and skip asked", {.finished = {0, 1, 1}, .skip = 1});
    push("sound, finished answers a nonzero word with a clear low byte", {.finished = {0, 0x100, 0x100}});
    push("sound, skip asked with no sound running", {.finished = {0, 0}, .skip = 1});
}
}
