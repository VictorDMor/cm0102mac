// cm-cup-engine-checks: the cup engine's English cups (cup_engine_routines.inc) against their generated bodies, on the common
// harness (competition_engine_checks.hpp). The world is a career (--world): its live Charity Shield, and the FA Trophy the
// career lacks, built as SETUP's England builder 0x103510d0 does (an allocation of 0xb4, the original constructor with the year and
// the record at records + [TOC -0x6878] * 0x6c); under the 00/01 edition (CM_COMPETITION_EDITION=cm0001_389) also the Conference
// Cup (the record of TOC -0x687c); the live League Cup (drafts). CM_CUP_ENGINE_EXPECT_389=1 attaches the 00/01 expectations whatever the edition (their control:
// each must fail without its rule).
#include "competition_engine_checks.hpp"
#include "cup_engine_adapter.hpp"
#include "cup_engine_detail.hpp"
#include "english_cup_rules_389.hpp"
#include "routine_check.hpp"
#include "season_competition_rules.hpp"
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <stdexcept>

using namespace cm::aot;
namespace ce = cm::aot::competition_engine_checks;
using ce::Case;
using ce::w8;
using ce::w16;
using ce::w32;

namespace {
constexpr std::uint32_t program_toc = 0x108bba90, new_object = 0x10773520, object_size = 0xb4;
constexpr std::uint32_t load = 0x104831a0, fixture_tree = 0x10479100, new_block = 0x10775130, placed_club = 0x10463a90,
                        zeroed_block = 0x10775200, read_block = 0x10775fe0, write_block = 0x10776360;
constexpr std::uint32_t fresh_base = ce::scratch_base + 0x1000, fresh_stride = 0x200, out_base = ce::scratch_base + 0x8000;

struct Cup {
    const char* name;
    const cup_engine::Profile* profile;
    std::uint32_t object = 0, record = 0;
    bool built = false;
};
struct World {
    Cup cups[4] = {{"charity", &cup_engine::england::charity}, {"fa_trophy", &cup_engine::england::fa_trophy},
                   {"conference_cup", &cup_engine::england::fa_trophy}, {"league_cup", &cup_engine::england::league_cup}};
    std::uint32_t year = 0;
} world;

std::uint32_t r32(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<4>(at)); }
std::uint32_t toc(State& s, std::int32_t slot) { return r32(s, program_toc + std::uint32_t(slot)); }

std::uint32_t call_guest(State& s, std::uint32_t entry, std::initializer_list<std::uint32_t> arguments, bool original) {
    const auto registers = s.registers;
    const auto pc = s.pc;
    guest::Cpu c(s);
    c.set(2, program_toc);
    unsigned n = 3;
    for (const auto argument : arguments) c.set(n++, argument);
    c.set_lr(return_sentinel);
    s.pc = entry;
    s.budget = s.executed + 4'000'000'000ULL;
    if (original) run_original_body(s, entry, cup_engine_declining);
    else run_until(s, return_sentinel);
    const auto result = std::uint32_t(c.r(3));
    s.registers = registers;
    s.pc = pc;
    return result;
}

bool edition_389(State& s) { return competition_edition(s) == CompetitionEdition::cm0001_389; }
bool expect_389(State& s) { return edition_389(s) || std::getenv("CM_CUP_ENGINE_EXPECT_389"); }

// The competition table's object whose vtable word is the cup's.
std::uint32_t live_object(State& s, std::int32_t vtable_slot) {
    const auto table = r32(s, toc(s, -0x7b5c)), count = r32(s, toc(s, -0x7b60));
    for (std::uint32_t id = 0; id < count && id < 4096; ++id)
        if (const auto object = r32(s, table + id * 4); object && r32(s, object) == toc(s, vtable_slot)) return object;
    return 0;
}

void prepare_world(State& s) {
    const auto saved = cup_engine_declining;
    cup_engine_declining = true;  // the world is made of the originals
    const auto records = r32(s, toc(s, -0x7bbc));
    auto& charity = world.cups[0];
    charity.object = live_object(s, -0x6120);
    if (charity.object) {
        charity.record = r32(s, charity.object + 4);
        world.year = std::uint16_t(s.memory.read<2>(charity.object + 0x40));
    }
    if (!world.year) world.year = 2001;
    auto& league_cup = world.cups[3];
    league_cup.object = live_object(s, -0x6124);
    if (league_cup.object) league_cup.record = r32(s, league_cup.object + 4);
    const auto build = [&](Cup& cup, std::int32_t id_cell) {
        // The cell points at the competition's id word (SETUP: lwz r5,-0x6878(r2); lwz r0,0(r5)).
        const auto record = records + r32(s, toc(s, id_cell)) * 0x6c;
        try {
            const auto object = call_guest(s, new_object, {object_size}, false);
            if (!object) throw std::runtime_error("the allocation failed");
            const auto result = call_guest(s, 0x104c6930, {object, world.year, record}, true);
            cup.object = result ? object : 0;
            cup.record = record;
            cup.built = true;
        } catch (const std::exception& error) {
            std::fprintf(stderr, "world: %s could not be built (%s)\n", cup.name, error.what());
        }
    };
    build(world.cups[1], -0x6878);
    if (expect_389(s)) build(world.cups[2], -0x687c);
    for (const auto& cup : world.cups)
        std::fprintf(stderr, "world: %-14s %s object %08x record %08x\n", cup.name, cup.built ? "built" : "live ", cup.object, cup.record);
    cup_engine_declining = saved;
}

std::string num(std::uint32_t value) { return std::to_string(std::int32_t(value)); }

ce::CaseRegistry registry;
struct Emit {
    std::vector<Case>& cases;
    void add(std::uint32_t entry, Case item, const std::string& label) {
        item.entry = entry;
        item.label = label;
        cases.push_back(std::move(item));
    }
};

// 00/01 expectations (rules on): pinned on the C++ side (--verify-rewrite).
bool conference_calendar_expected(State& s, std::uint32_t object) {
    guest::Cpu c(s);
    const auto schedule = c.r(3);
    if (!schedule || c.u16(object + 0x3c) != english_rules::conference_cup_389.rounds.size()) return false;
    for (unsigned n = 0; n < english_rules::conference_cup_389.rounds.size(); ++n) {
        const auto& rule = english_rules::conference_cup_389.rounds[n];
        const auto row = schedule + n * 0x78;
        if (c.u16(row + 8) != rule.label || c.u16(row + 0x12) != rule.second_leg_rules || c.u16(row + 0x1a) != rule.entrants ||
            c.u8(row + 0x23) != rule.leg_rule || c.u32(row + 0x70) != rule.field_70)
            return false;
    }
    return true;
}
std::uint32_t level_id(State& s, std::int32_t cell) { return r32(s, toc(s, cell)); }
bool in_level(State& s, std::uint32_t club, std::int32_t cell) {
    const auto at = r32(s, club + 0x30);
    return at && r32(s, at) == level_id(s, cell);
}
bool conference_entrants_expected(State& s, std::uint32_t object) {
    guest::Cpu c(s);
    const auto rows = c.u32(object + 0xa4);
    if (c.r(3) != 1 || c.u16(object + 0x3e) != english_rules::conference_cup_389.entrants || !rows) return false;
    bool past_promoted = false;
    for (unsigned n = 0; n < english_rules::conference_cup_389.entrants; ++n) {
        const auto club = c.u32(rows + n * 8);
        if (!in_level(s, club, -0x6874)) return false;
        const auto previous = c.u32(club + 0x34);
        const bool promoted = !previous || c.u32(previous) == level_id(s, -0x7a0c);
        if (promoted && past_promoted) return false;  // promoted clubs first
        past_promoted = past_promoted || !promoted;
    }
    return true;
}
bool trophy_qualifiers_expected(State& s, std::uint32_t object) {
    guest::Cpu c(s);
    const auto rows = c.u32(object + 0xa4);
    if (!rows || c.u16(object + 0x3e) != 32) return false;
    for (unsigned n = 0; n < 10; ++n)
        if (!in_level(s, c.u32(rows + n * 8), -0x7a0c)) return false;
    for (unsigned n = 10; n < 32 && c.r(3) == 1; ++n)
        if (!in_level(s, c.u32(rows + n * 8), -0x6874)) return false;
    return true;
}
bool refusal_expected(State& s, std::uint32_t object) {
    guest::Cpu c(s);
    return c.r(3) == 0 && c.u32(object + 0xa4) == 0;
}

void cases(State& s, std::vector<Case>& out) {
    Emit emit{out};
    using cup_engine::Role;
    const auto year = world.year;
    const auto today = toc(s, -0x7b80);
    const auto game_year = std::uint16_t(s.memory.read<2>(r32(s, toc(s, -0x7a48)) + 0x4b2));
    for (unsigned n = 0; n < 4; ++n) {
        const auto& cup = world.cups[n];
        const auto& p = *cup.profile;
        const auto entry = [&](Role role) { return p.binding.entry(role); };
        const auto name = std::string(cup.name) + " ";
        const auto fresh = fresh_base + n * fresh_stride;
        // construct: a fresh object (the allocator's block is the scratch area here) with the cup's record; each allocation
        // and set-up step failing; the save holding the cup (vt +0x20 nonzero); other years.
        if (cup.record && (n != 2 || expect_389(s))) {
            const auto make = [&](std::uint32_t y) { return std::vector<std::pair<unsigned, std::uint32_t>>{{3, fresh}, {4, y}, {5, cup.record}}; };
            emit.add(entry(Role::construct), {.registers = make(year)}, name + "fresh");
            for (const std::uint32_t y : {year - 1, year + 1, 1999u}) emit.add(entry(Role::construct), {.registers = make(y)}, name + "year " + num(y));
            emit.add(entry(Role::construct), {.registers = make(year), .answers = {{load, 1}}}, name + "held by the save");
            for (const std::uint32_t answer : {0u, 0xffffffffu}) {
                emit.add(entry(Role::construct), {.registers = make(year), .answers = {{entry(Role::configure), answer}}, .answered_checked = {entry(Role::configure)}},
                         name + "configure answers " + num(answer));
                emit.add(entry(Role::construct), {.registers = make(year), .answers = {{fixture_tree, answer}}}, name + "fixture tree answers " + num(answer));
            }
            for (const unsigned nth : {1u, 2u}) emit.add(entry(Role::construct), {.registers = make(year), .nth_answers = {{new_block, nth, 0}}}, name + "block " + num(nth) + " fails");
            emit.add(entry(Role::construct), {.registers = make(year), .answers = {{new_object, 0}}}, name + "statistics allocation fails");
            emit.add(entry(Role::construct), {.registers = make(year), .answers = {{zeroed_block, 0}}}, name + "zeroed rows fail");
        }
        const auto object = cup.object;
        if (!object) continue;
        // destroy, on the object (a child's copy): kept and deleted.
        for (const std::uint32_t deleting : {0u, 1u, 0xffffu}) emit.add(entry(Role::destroy), {.registers = {{3, object}, {4, deleting}}}, name + "deleting " + num(deleting));
        emit.add(entry(Role::destroy), {.registers = {{3, 0}, {4, 1}}}, name + "null");
        emit.add(entry(Role::destroy), {.registers = {{3, object}, {4, 1}}, .memory = {w32(object + 8, 0), w32(object + 0xac, 0)}}, name + "no statistics, no matches");
        // new_season: the next season; other years; the set-up steps failing.
        emit.add(entry(Role::new_season), {.registers = {{3, object}}}, name + "live");
        for (const std::uint32_t y : {year + 1, 1998u, 2004u}) emit.add(entry(Role::new_season), {.registers = {{3, object}}, .memory = {w16(object + 0x40, y)}}, name + "year " + num(y));
        for (const unsigned nth : {1u, 2u, 3u}) emit.add(entry(Role::new_season), {.registers = {{3, object}}, .nth_answers = {{new_block, nth, 0}}}, name + "block " + num(nth) + " fails");
        emit.add(entry(Role::new_season), {.registers = {{3, object}}, .answers = {{entry(Role::configure), 0xffffffffu}}, .answered_checked = {entry(Role::configure)}},
                 name + "configure fails");
        emit.add(entry(Role::new_season), {.registers = {{3, object}}, .answers = {{fixture_tree, 0xffffffffu}}}, name + "fixture tree fails");
        emit.add(entry(Role::new_season), {.registers = {{3, object}}, .answers = {{zeroed_block, 0}}}, name + "zeroed rows fail");
        emit.add(entry(Role::new_season), {.registers = {{3, object}}, .memory = {w32(object + 8, 0), w32(object + 0xac, 0), w32(object + 0xa0, 0)}}, name + "empty object");
        // stage_calendar: stage -1 with and without the enabled byte; other stages; the allocation failing; years.
        const auto outs = std::vector<std::pair<unsigned, std::uint32_t>>{{3, object}, {4, 0xffffffffu}, {5, out_base}, {6, out_base + 2}, {7, out_base + 4}};
        emit.add(entry(Role::stage_calendar), {.registers = outs}, name + "stage -1");
        {
            auto no_flag = outs;
            no_flag[4].second = 0;
            Case item{.registers = no_flag};
            if (n == 2 && expect_389(s)) item.verify = [object](State& st) { return conference_calendar_expected(st, object); };
            emit.add(entry(Role::stage_calendar), std::move(item), name + "stage -1 no flag");
        }
        for (const std::uint32_t stage : {0u, 1u, 0x7fu, 0x80u}) {
            auto other = outs;
            other[1].second = stage;
            emit.add(entry(Role::stage_calendar), {.registers = other}, name + "stage " + num(stage));
        }
        emit.add(entry(Role::stage_calendar), {.registers = outs, .answers = {{new_block, 0}}}, name + "allocation fails");
        for (const std::uint32_t y : {1999u, 2002u, 2005u}) emit.add(entry(Role::stage_calendar), {.registers = outs, .memory = {w16(object + 0x40, y)}}, name + "year " + num(y));
        // configure: as it is, other years, the calendar's allocation failing.
        emit.add(entry(Role::configure), {.registers = {{3, object}}}, name + "live");
        emit.add(entry(Role::configure), {.registers = {{3, object}}, .answers = {{new_block, 0}}}, name + "allocation fails");
        // select_entrants: as it is; the allocation failing; fewer clubs; the levels' ids moved (fewer or no clubs in a level).
        {
            Case item{.registers = {{3, object}}};
            if (n == 2 && expect_389(s)) item.verify = [object](State& st) { return conference_entrants_expected(st, object); };
            if (n == 1 && expect_389(s)) item.verify = [object](State& st) { return trophy_qualifiers_expected(st, object); };
            emit.add(entry(Role::select_entrants), std::move(item), name + "live");
        }
        emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .answers = {{new_block, 0}}}, name + "allocation fails");
        const auto count_cell = toc(s, -0x7b50);
        for (const std::uint32_t clubs : {0u, 1u, 40u, 400u}) {
            Case item{.registers = {{3, object}}, .memory = {w32(count_cell, clubs)}};
            if (n == 2 && expect_389(s) && clubs == 400) item.verify = [object](State& st) { return refusal_expected(st, object); };
            emit.add(entry(Role::select_entrants), std::move(item), name + "club count " + num(clubs));
        }
        for (const std::int32_t cell : {-0x6874, -0x7a0c, -0x67a0})
            for (const std::uint32_t id : {0u, 0xffffffffu})
                emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .memory = {w32(program_toc + std::uint32_t(cell), out_base + 0x40), w32(out_base + 0x40, id)}},
                         name + "level cell " + num(std::uint32_t(cell)) + " id " + num(id));
        // Clubs with no division (+0x30 null) among the levels the rules read: the shared division loop skips them.
        {
            std::vector<ce::Write> memory;
            const auto table = r32(s, toc(s, -0x7be8)), total = r32(s, toc(s, -0x7b50));
            for (std::uint32_t k = 0; k < total && k < 20000 && memory.size() < 12; ++k) {
                const auto club = table + k * 0x248, at = r32(s, club + 0x30);
                if (!at) continue;
                for (const std::int32_t cell : {-0x6874, -0x67a0, -0x67ac})
                    if (r32(s, at) == r32(s, toc(s, cell)) && k % 2 == 0) memory.push_back(w32(club + 0x30, 0));
            }
            emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .memory = memory}, name + "clubs with no division");
        }
        // The League Cup: its daily on the set-up morning (the year the game's, +0x45 clear, the phase byte set) and on others; its
        // extra byte (the European entrants) through the calendar, select_entrants and load/save; its other levels and seeds.
        if (cup.profile == &cup_engine::england::league_cup) {
            const auto daily = entry(Role::daily_update);
            const auto clear = [&](std::uint32_t y) { return std::vector<ce::Write>{w8(object + 0x45, 0), w16(object + 0x40, y)}; };
            for (const std::uint32_t phase : {0u, 1u, 0x100u}) {
                emit.add(daily, {.registers = {{3, object}, {4, today}, {5, phase}}}, name + "daily live phase " + num(phase));
                emit.add(daily, {.registers = {{3, object}, {4, today}, {5, phase}}, .memory = clear(game_year)}, name + "daily set-up morning phase " + num(phase));
            }
            emit.add(daily, {.registers = {{3, object}, {4, today}, {5, 1}}, .memory = {w8(object + 0x45, 1), w16(object + 0x40, game_year)}}, name + "daily set up already");
            for (const std::uint32_t y : {game_year + 1u, game_year - 1u})
                emit.add(daily, {.registers = {{3, object}, {4, today}, {5, 1}}, .memory = clear(y)}, name + "daily year " + num(y));
            emit.add(daily, {.registers = {{3, object}, {4, today}, {5, 1}}, .memory = clear(game_year), .nth_answers = {{new_block, 1, 0}}}, name + "daily rows fail");
            emit.add(daily, {.registers = {{3, object}, {4, today}, {5, 1}}, .memory = clear(game_year), .answers = {{entry(Role::configure), 0xffffffffu}}, .answered_checked = {entry(Role::configure)}},
                     name + "daily configure fails");
            emit.add(daily, {.registers = {{3, object}, {4, today}, {5, 1}}, .memory = clear(game_year), .answers = {{fixture_tree, 0xffffffffu}}}, name + "daily fixture tree fails");
            {
                auto empty = clear(game_year);
                for (const auto field : {0xa0u, 0xa4u, 0xacu}) empty.push_back(w32(object + field, 0));
                emit.add(daily, {.registers = {{3, object}, {4, today}, {5, 1}}, .memory = empty}, name + "daily set-up morning, empty object");
            }
            for (const std::uint32_t answer : {1u, 0u, 2u, 0xffffffffu})
                emit.add(entry(Role::load_extra), {.registers = {{3, object}, {4, out_base + 0x100}}, .answers = {{read_block, answer}}}, name + "load reads " + num(answer));
            for (const std::uint32_t answer : {1u, 0u})
                emit.add(entry(Role::save_extra), {.registers = {{3, object}, {4, out_base + 0x100}}, .answers = {{write_block, answer}}}, name + "save writes " + num(answer));
            for (const std::uint32_t count : {0u, 3u, 12u, 0x7fu, 0x80u})
                emit.add(entry(Role::stage_calendar), {.registers = outs, .memory = {w8(object + 0xb4, count)}}, name + "stage -1, European count " + num(count));
            for (const std::int32_t cell : {-0x67a4, -0x67a8, -0x67ac})
                for (const std::uint32_t id : {0u, 0xffffffffu})
                    emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .memory = {w32(program_toc + std::uint32_t(cell), out_base + 0x40), w32(out_base + 0x40, id)}},
                             name + "level cell " + num(std::uint32_t(cell)) + " id " + num(id));
            // The clubs of the four levels: European or not, previous division and place moved.
            std::vector<std::uint32_t> clubs;
            const auto table = r32(s, toc(s, -0x7be8)), total = r32(s, toc(s, -0x7b50));
            for (std::uint32_t k = 0; k < total && k < 20000; ++k) {
                const auto club = table + k * 0x248, at = r32(s, club + 0x30);
                if (!at) continue;
                const auto id = r32(s, at);
                for (const std::int32_t cell : {-0x67a0, -0x67a4, -0x67a8, -0x67ac})
                    if (id == r32(s, toc(s, cell))) clubs.push_back(club);
            }
            const auto mutate = [&](const char* what, auto&& write, std::size_t count, std::size_t step) {
                std::vector<ce::Write> memory;
                for (std::size_t k = 0; k < clubs.size() && memory.size() < count; k += step) write(memory, clubs[k]);
                emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .memory = memory}, name + what);
            };
            mutate("no European clubs", [](auto& m, std::uint32_t club) { m.push_back(w32(club + 0x14, 0xffffffffu)); }, 100000, 1);
            mutate("three European clubs", [](auto& m, std::uint32_t club) { m.push_back(w32(club + 0x14, 0)); }, 3, 7);
            mutate("twenty European clubs (past the cap)", [](auto& m, std::uint32_t club) { m.push_back(w32(club + 0x14, 0)); }, 20, 3);
            mutate("no previous division", [](auto& m, std::uint32_t club) { m.push_back(w32(club + 0x34, 0)); }, 40, 2);
            mutate("places 127 and 255", [](auto& m, std::uint32_t club) { m.push_back(w8(club + 0x23c, m.size() % 2 ? 0x7f : 0xff)); }, 40, 2);
            emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .memory = {w8(object + 0xb4, 50)}}, name + "European count left at 50");
            emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .answers = {{0x10768300, 0}}}, name + "sort answered");
        }
        // The Charity Shield's places: the champion or the FA Cup winner missing, the same club twice, its runner-up missing.
        if (n == 0) {
            const auto club = r32(s, r32(s, object + 0xa4));
            emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .nth_answers = {{placed_club, 1, 0}}}, name + "no champion");
            emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .nth_answers = {{placed_club, 2, 0}}}, name + "no cup winner");
            emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .answers = {{placed_club, club}}}, name + "the same club");
            emit.add(entry(Role::select_entrants), {.registers = {{3, object}}, .answers = {{placed_club, club}, {placed_club, club}, {placed_club, 0}}}, name + "the same club, no runner-up");
        }
    }
}
const bool registered = [] {
    registry.blocks.emplace_back("english cups", cases);
    return true;
}();

bool family_code(std::uint32_t address) {
    return (address >= 0x104c1d00 && address < 0x104c3d20) || (address >= 0x104c6930 && address < 0x104c7730);
}
void print_case_counts(const std::vector<Case>& all) {
    std::map<std::uint32_t, unsigned> per_entry;
    for (const auto& item : all) ++per_entry[item.entry];
    std::map<std::string, unsigned> per_role;
    unsigned without = 0;
    for (const auto entry : cup_engine_entries()) {
        const auto count = per_entry.count(entry) ? per_entry[entry] : 0;
        for (const auto* p : {&cup_engine::england::charity, &cup_engine::england::fa_trophy, &cup_engine::england::league_cup})
            for (std::size_t r = 0; r < cup_engine::role_count; ++r)
                if (p->binding.entries[r] && p->binding.entries[r] == entry) per_role[cup_engine::role_name(cup_engine::Role(r))] += count;
        if (!count) {
            ++without;
            std::cout << "  no case for " << std::hex << entry << std::dec << '\n';
        }
    }
    std::cout << "cases by role:";
    for (const auto& [name, count] : per_role) std::cout << ' ' << name << '=' << count;
    std::cout << "\nentries with no case: " << without << '\n';
}
}

// Entries whose r4-r10 at return no caller reads, with the listing's proof (the others are compared):
constexpr std::uint32_t volatile_free[] = {
    // construct: the only callers, SETUP's 0x1035147c and 0x103514c8, read none of r4-r10 after it (register_contract.py --after).
    0x104c3280, 0x104c6930,
    // select_entrants: its callers (construct, new_season) read none after it but through the glue to vt +0x94, this class's
    // configure, which reads only r3 of them (register_contract.py: configure e1, its own glue target stage_calendar 1f: r3-r7,
    // which configure sets), and the assertion chain, whose arguments the caller sets.
    0x104c37e0, 0x104c7150,
    // The League Cup's construct: its only caller, SETUP's 0x10351400, reads none (register_contract.py --after 0x104c1d00).
    0x104c1d00,
    // The League Cup's select_entrants (r4-r8 its last loop's): its only caller, the daily's 0x104c27bc, reads r3-r10 only through
    // the glue to vt +0x94, this class's configure 0x104c3140 (register_contract.py: e1, i.e. r3 and r8-r10 only through its own
    // glue to vt +0x44, the class's stage_calendar 0x104c20d0: 1f, r3-r7, which configure sets), and the assertion chain, whose
    // arguments the caller sets (--after 0x104c2940: r3-r10, all of them this way).
    0x104c2940,
};
// stage_calendar: of the 358 glue sites loading slot 0x44, one (0x10450fb0) reads r8-r10 after the call, none r4-r7
// (.local/rewrites/ita_series/engine/virtual_after.py 0x44); it has no direct caller.
constexpr ce::VolatileRead volatile_read[] = {{0x104c3650, 0x70}, {0x104c6cf0, 0x70}, {0x104c20d0, 0x70}};
int main(int argc, char** argv) {
    static const ce::Family family{
        .binary = "cm-cup-engine-checks",
        .description = "English cup",
        .env_prefix = "CM_CUP_ENGINE",
        .routines_file = "cup_engine_routines.inc",
        .family_code = family_code,
        .routine_count = 21,
        .lists = cup_engine_lists,
        .code = cup_engine_code,
        .end_of = cup_engine_end,
        .results = cup_engine_results,
        .entries = cup_engine_entries,
        .production_entries = cup_engine_production_entries,
        .run_original = cup_engine_run_original,
        .run_rewrite = cup_engine_run_rewrite,
        .set_declining = [](bool declining) { cup_engine_declining = declining; },
        .volatile_free = volatile_free,
        .volatile_read = volatile_read,
        .accepted = {},
        .typed_sites = {},
        .registry = &registry,
        .prepare_world = prepare_world,
        .print_case_counts = print_case_counts,
    };
    return ce::run_checks(argc, argv, family);
}
