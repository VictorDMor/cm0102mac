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
#include <tuple>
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
    Cup cups[6] = {{"charity", &cup_engine::england::charity}, {"fa_trophy", &cup_engine::england::fa_trophy},
                   {"conference_cup", &cup_engine::england::fa_trophy}, {"league_cup", &cup_engine::england::league_cup},
                   {"fa_cup", &cup_engine::england::fa_cup}, {"auto_cup", &cup_engine::england::auto_cup}};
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
    auto& fa_cup = world.cups[4];
    fa_cup.object = live_object(s, -0x611c);
    if (fa_cup.object) fa_cup.record = r32(s, fa_cup.object + 4);
    auto& auto_cup = world.cups[5];
    auto_cup.object = live_object(s, -0x612c);
    if (auto_cup.object) auto_cup.record = r32(s, auto_cup.object + 4);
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

// The Auto Windscreens Shield (drafts): its pool, sections and final, its stage roles. Its live object (the career's, mid-season) has
// its second section's stage (stage 0); a case that needs the pool (freed after the set-up) gets one in the scratch area made of the
// two sections' clubs, as the set-up left them.
void auto_cup_cases(State& s, Emit& emit, std::uint32_t object, const std::vector<std::pair<unsigned, std::uint32_t>>& outs) {
    using cup_engine::Role;
    const auto& p = cup_engine::england::auto_cup;
    const auto entry = [&](Role role) { return p.binding.entry(role); };
    const std::string name = "auto_cup ";
    const auto stage0 = r32(s, r32(s, object + 0xc));
    const auto rows = r32(s, object + 0xa4);
    const auto clubs = std::int16_t(s.memory.read<2>(object + 0x3e));
    std::fprintf(stderr, "world: auto_cup stage 0 %08x rows %08x clubs %d last stage %d\n", stage0, rows, clubs, std::int32_t(r32(s, object + 0x30)));
    const auto nation = r32(s, r32(s, object + 4) + 8);
    const auto flags = std::uint32_t(s.memory.read<1>(nation + 0x120));
    const auto flag = [&](bool set) { return w8(nation + 0x120, set ? flags | 4u : flags & ~4u); };
    const auto self = std::vector<std::pair<unsigned, std::uint32_t>>{{3, object}};
    // select_pool: the nation's flag either way; the allocation failing; the caller's r22 a Conference club (the came-down club's
    // stand-in when none is found); fewer clubs; the levels' ids moved (flag clear: with the flag set an empty Conference never ends,
    // in the original too); the reserved count; places moved.
    const auto pool_entry = entry(Role::select_pool);
    const auto table = r32(s, toc(s, -0x7be8)), total = r32(s, toc(s, -0x7b50));
    std::uint32_t conference = 0, came_down = 0;
    std::vector<std::uint32_t> conference_clubs;
    for (std::uint32_t k = 0; k < total && k < 20000; ++k) {
        const auto club = table + k * 0x248, at = r32(s, club + 0x30);
        if (!at || r32(s, at) != r32(s, toc(s, -0x6874))) continue;
        conference_clubs.push_back(club);
        if (!conference) conference = club;
        const auto before = r32(s, club + 0x34);
        if (!came_down && before && r32(s, before) == r32(s, toc(s, -0x67ac))) came_down = club;
    }
    std::fprintf(stderr, "world: auto_cup Conference clubs %zu, came down %08x\n", conference_clubs.size(), came_down);
    for (const bool set : {false, true}) {
        const auto label = std::string(set ? " flag set" : " flag clear");
        emit.add(pool_entry, {.registers = self, .memory = {flag(set)}}, name + "pool" + label);
        emit.add(pool_entry, {.registers = {{3, object}, {22, conference}}, .memory = {flag(set)}}, name + "pool, r22 a Conference club" + label);
        if (came_down)
            emit.add(pool_entry, {.registers = self, .memory = {flag(set), w32(came_down + 0x34, 0)}}, name + "pool, no came-down club" + label);
        emit.add(pool_entry, {.registers = self, .memory = {flag(set)}, .answers = {{new_block, 0}}}, name + "pool allocation fails" + label);
        std::vector<ce::Write> places{flag(set)};
        for (std::size_t k = 0; k < conference_clubs.size(); ++k) places.push_back(w8(conference_clubs[k] + 0x23c, k % 3 == 0 ? 0x7f : k % 3 == 1 ? 0xff : 9 + k));
        emit.add(pool_entry, {.registers = self, .memory = places}, name + "pool, places moved" + label);
    }
    for (const std::uint32_t count : {0u, 1u, 40u, 400u})
        emit.add(pool_entry, {.registers = self, .memory = {flag(false), w32(toc(s, -0x7b50), count)}}, name + "pool, club count " + num(count));
    for (const std::int32_t cell : {-0x67a8, -0x67ac, -0x6874, -0x7a0c})
        for (const std::uint32_t id : {0u, 0xffffffffu})
            emit.add(pool_entry, {.registers = self, .memory = {flag(false), w32(program_toc + std::uint32_t(cell), out_base + 0x40), w32(out_base + 0x40, id)}},
                     name + "pool, level cell " + num(std::uint32_t(cell)) + " id " + num(id));
    // Both levels empty: the drawn list is read far past its end (into the original's saved registers above it).
    emit.add(pool_entry, {.registers = self, .memory = {flag(false), w32(program_toc - 0x67a8, out_base + 0x40), w32(program_toc - 0x67ac, out_base + 0x40),
                                                        w32(out_base + 0x40, 0)}},
             name + "pool, both levels empty");
    for (const std::uint32_t reserved : {0u, 1000u})
        emit.add(pool_entry, {.registers = self, .memory = {flag(false), w32(r32(s, program_toc - 0x7b04), reserved)}}, name + "pool, reserved " + num(reserved));
    emit.add(pool_entry, {.registers = self, .memory = {flag(false), w32(toc(s, -0x7a10), 0xffffffffu)}}, name + "pool, no nation (no outside clubs)");
    if (!stage0 || !rows || clubs <= 0) return;
    // The pool as the set-up left it: the first section's clubs (stage 0), then the cup's own.
    const auto pool = out_base + 0x800;
    std::vector<ce::Write> with_pool{w32(object + 0xb4, pool), w32(object + 0xb8, 56)};
    const auto stage_rows = r32(s, stage0 + 0xa4);
    for (std::int32_t k = 0; k < 28; ++k) {
        with_pool.push_back(w32(pool + 4 * k, r32(s, stage_rows + 8 * k)));
        with_pool.push_back(w32(pool + 0x70 + 4 * k, r32(s, rows + 8 * k)));
    }
    const auto plus = [](std::vector<ce::Write> a, std::initializer_list<ce::Write> b) { a.insert(a.end(), b); return a; };
    // select_entrants (the cup's own section) and the sections' stage.
    emit.add(entry(Role::select_entrants), {.registers = self, .memory = with_pool}, name + "section");
    emit.add(entry(Role::select_entrants), {.registers = self, .memory = with_pool, .answers = {{new_block, 0}}}, name + "section allocation fails");
    emit.add(entry(Role::create_sections), {.registers = self, .memory = with_pool}, name + "sections");
    for (const unsigned nth : {1u, 2u})
        emit.add(entry(Role::create_sections), {.registers = self, .memory = with_pool, .nth_answers = {{new_block, nth, 0}}}, name + "sections block " + num(nth) + " fails");
    emit.add(entry(Role::create_sections), {.registers = self, .memory = with_pool, .answers = {{new_object, 0}}}, name + "sections stage allocation fails");
    emit.add(entry(Role::create_sections), {.registers = self, .memory = plus(with_pool, {w8(object + 0x4b, 0x20), w16(object + 0x3e, 20)})}, name + "sections region 0x20, 20 clubs");
    // The final: the section winners (state 1) found or not, the allocations failing; advance_stage into it and past the stages.
    const auto winners = std::vector<ce::Write>{w8(rows + 8 * 3 + 5, 1), w8(stage_rows + 8 * 5 + 5, 1)};
    emit.add(entry(Role::create_final), {.registers = self, .memory = winners}, name + "final");
    emit.add(entry(Role::create_final), {.registers = self}, name + "final as the career has it");
    for (const unsigned nth : {1u, 2u})
        emit.add(entry(Role::create_final), {.registers = self, .memory = winners, .nth_answers = {{new_block, nth, 0}}}, name + "final block " + num(nth) + " fails");
    emit.add(entry(Role::create_final), {.registers = self, .memory = winners, .answers = {{new_object, 0}}}, name + "final stage allocation fails");
    for (const std::uint32_t last : {0xffffffffu, 0u, 1u, 2u})
        for (const std::uint32_t count : {2u, 3u, 0u})
            emit.add(entry(Role::advance_stage), {.registers = self, .memory = plus(winners, {w32(object + 0x30, last), w32(object + 0x2c, count)})},
                     name + "advance from " + num(last) + " of " + num(count));
    emit.add(entry(Role::advance_stage), {.registers = self, .memory = plus(winners, {w32(object + 0x30, 0)}), .nth_answers = {{new_block, 1, 0}}}, name + "advance, final block fails");
    emit.add(entry(Role::record_final_places), {.registers = self, .memory = {w32(r32(s, object + 0xc) + 4, stage0)}}, name + "final places (stage 0 as the final)");
    // stage_calendar: the final's allocation failing.
    {
        auto final_stage = outs;
        final_stage[1].second = 1;
        emit.add(entry(Role::stage_calendar), {.registers = final_stage, .answers = {{new_block, 0}}}, name + "stage 1 allocation fails");
    }
    // club_event: each event in the sections' rounds and the final, a fixture in the scratch area (its round +0x34 the first or the last).
    const auto fixture = out_base + 0x900, club = r32(s, rows);
    for (const std::uint32_t round : {0u, 3u})
        for (const std::uint32_t event : {0xffffffffu, 0u, 1u, 2u, 3u})
            for (const std::uint32_t stage : {0xffffffffu, 0u, 1u, 2u})
                emit.add(entry(Role::club_event), {.registers = {{3, object}, {4, club}, {5, event}, {6, stage}, {7, out_base + 0x980}, {8, fixture}, {9, 0x77}},
                                                   .memory = {w16(fixture + 0x30, 3), w16(fixture + 0x32, 5), w16(fixture + 0x34, round)}},
                         name + "event " + num(event) + " stage " + num(stage) + " round " + num(round));
    // club_event with a real fixture: the cup's own first fixture (its matches block's first row: +0x00 the competition id (the
    // staff routines index the competition table with it), +0x14 its record,
    // +0x1c and +0x20 the two clubs) when the career has one, else one made of the same real objects; r9 the played match's two
    // 0x664-byte team blocks the staff routines add to (zeroed scratch). Each event that reaches a staff routine, in the sections'
    // rounds (first and last round) and the final, for the home club and the away club.
    {
        const auto matches = r32(s, object + 0xac);
        auto real = matches ? r32(s, matches) : 0;
        const auto valid = [&](std::uint32_t f) {
            return f && r32(s, f) == r32(s, r32(s, object + 4)) && r32(s, f + 0x14) == r32(s, object + 4) && r32(s, f + 0x1c) && r32(s, f + 0x20);
        };
        std::vector<ce::Write> made;
        if (!valid(real)) {
            real = out_base + 0xd00;
            made = {w32(real, r32(s, r32(s, object + 4))), w32(real + 0x14, r32(s, object + 4)), w32(real + 0x1c, r32(s, rows)), w32(real + 0x20, r32(s, rows + 8)),
                    w16(real + 0x30, 0x96), w16(real + 0x32, 0), w16(real + 0x34, 4)};
        }
        std::fprintf(stderr, "world: auto_cup fixture %08x (%s) home %08x away %08x\n", real, made.empty() ? "the career's" : "made of real objects",
                     made.empty() ? r32(s, real + 0x1c) : r32(s, rows), made.empty() ? r32(s, real + 0x20) : r32(s, rows + 8));
        const auto home = made.empty() ? r32(s, real + 0x1c) : r32(s, rows), away = made.empty() ? r32(s, real + 0x20) : r32(s, rows + 8);
        const auto match = out_base + 0x1000;  // two 0x664-byte blocks, zero
        for (const auto& [side, who] : {std::make_pair("home", home), std::make_pair("away", away)})
            for (const auto& [event, stage] : {std::make_pair(1u, 1u), {2u, 1u}, {1u, 0u}, {0u, 0u}, {2u, 0u}, {0xffffffffu, 0u}, {0u, 0xffffffffu}})
                for (const std::uint32_t round : {0u, 4u}) {
                    if (stage == 1 && round) continue;
                    auto memory = made;
                    memory.push_back(w16(real + 0x34, stage == 1 ? r32(s, real + 0x34) >> 16 : round));
                    emit.add(entry(Role::club_event), {.registers = {{3, object}, {4, who}, {5, event}, {6, stage}, {7, out_base + 0x980}, {8, real}, {9, match}},
                                                       .memory = std::move(memory)},
                             name + "real fixture " + side + " event " + num(event) + " stage " + num(stage) + " round " + num(round));
                }
    }
    // describe_fixture: its stack bytes in a scratch stack (r1), the output a zeroed text; with the form set, r8 (the stage text's
    // record) a scratch record whose words are the club.
    const auto stack = ce::scratch_base + 0x3f0000, text_out = out_base + 0xa00;
    const auto index = (club - table) / 0x248;
    for (const auto& [kind, stage] : {std::make_pair(1u, 0u), {1u, 0xffffffffu}, {1u, 1u}, {0u, 0u}, {0xffffffffu, 0u}, {2u, 1u}})
        for (const std::uint32_t form : {0u, 1u})
            emit.add(entry(Role::describe_fixture), {.registers = {{1, stack}, {3, object}, {4, index}, {5, kind}, {6, stage}, {8, form ? out_base + 0xc00 : 0}, {9, 0x77}},
                                                     .memory = [&] {
                                                         std::vector<ce::Write> m{w8(stack + 0x3b, 0x55), w8(stack + 0x3f, form), w32(stack + 0x40, text_out),
                                                                                  w32(text_out, 0), w32(text_out + 4, 0)};
                                                         for (std::uint32_t at = 0; at < 0x40; at += 4) m.push_back(w32(out_base + 0xc00 + at, club));
                                                         return m;
                                                     }()},
                     name + "describe kind " + num(kind) + " stage " + num(stage) + " form " + num(form));
    // rank_teams: as the career has it; no statistics; the list failing; the winners' rating either way; one round.
    emit.add(entry(Role::rank_teams), {.registers = self}, name + "rank");
    emit.add(entry(Role::rank_teams), {.registers = self, .memory = {w32(object + 8, 0)}}, name + "rank, no statistics");
    emit.add(entry(Role::rank_teams), {.registers = self, .answers = {{new_block, 0}}}, name + "rank, list fails");
    emit.add(entry(Role::rank_teams), {.registers = self, .memory = {w16(object + 0x3c, 1)}}, name + "rank, one round");
    // result_points: the kinds, places around the doubling's byte; the statistics row answered with a scratch record.
    const auto stats_record = out_base + 0xb00;
    for (const std::uint32_t kind : {0xffffffffu, 0u, 1u, 2u})
        for (const std::uint32_t a : {0u, 1u, 2u, 0x7fu, 0x80u, 0xffu, 0x1234u})
            emit.add(entry(Role::result_points), {.registers = {{3, object}, {4, index}, {5, kind}, {6, a}, {7, a + 1}, {8, 0x81}}, .answers = {{0x10459b50, stats_record}}},
                     name + "result kind " + num(kind) + " places " + num(a));
}

void cases(State& s, std::vector<Case>& out) {
    Emit emit{out};
    using cup_engine::Role;
    const auto year = world.year;
    const auto today = toc(s, -0x7b80);
    const auto game_year = std::uint16_t(s.memory.read<2>(r32(s, toc(s, -0x7a48)) + 0x4b2));
    for (unsigned n = 0; n < std::size(world.cups); ++n) {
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
            // (A cup with sections allocates four blocks: its stages, the pool, the rows, the calendar.)
            for (const unsigned nth : {1u, 2u, 3u, 4u})
                if (nth <= 2 || p.binding.sections)
                    emit.add(entry(Role::construct), {.registers = make(year), .nth_answers = {{new_block, nth, 0}}}, name + "block " + num(nth) + " fails");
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
        // A cup with sections: its own cases (below) for its entrants, which need its pool.
        if (cup.profile == &cup_engine::england::auto_cup) {
            auto_cup_cases(s, emit, object, outs);
            continue;
        }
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
        // The FA Cup: its daily on its dates (3 September's set-up, the 1999 notice), its entrants' groups (finalists, held clubs,
        // the 1999 withdrawal, short lists), its calendar's counts, its extras, Random(n) and the withdrawal dialog.
        if (cup.profile == &cup_engine::england::fa_cup) {
            const auto daily = entry(Role::daily_update), select = entry(Role::select_entrants);
            const auto given = out_base + 0x200;
            const auto date = [&](std::uint32_t d, std::uint32_t m, std::uint32_t y) {
                const auto made = call_guest(s, 0x107156f0, {out_base + 0x300, d, m, y, 0xffffffffu}, false);
                return std::vector<ce::Write>{w16(given, s.memory.read<2>(made)), w16(given + 2, s.memory.read<2>(made + 2))};
            };
            const auto with = [](std::vector<ce::Write> a, std::initializer_list<ce::Write> b) { a.insert(a.end(), b); return a; };
            const std::uint32_t y = std::uint16_t(s.memory.read<2>(object + 0x40));
            for (const std::uint32_t phase : {0u, 1u})
                emit.add(daily, {.registers = {{3, object}, {4, today}, {5, phase}}}, name + "daily live phase " + num(phase));
            const auto setup = with(date(3, 9, y), {w8(object + 0x45, 0)});
            const auto regs = std::vector<std::pair<unsigned, std::uint32_t>>{{3, object}, {4, given}, {5, 1}};
            emit.add(daily, {.registers = regs, .memory = setup}, name + "daily 3 Sep set-up");
            emit.add(daily, {.registers = {{3, object}, {4, given}, {5, 0}}, .memory = setup}, name + "daily 3 Sep phase 0");
            emit.add(daily, {.registers = regs, .memory = with(date(3, 9, y), {w8(object + 0x45, 1)})}, name + "daily 3 Sep set up already");
            emit.add(daily, {.registers = regs, .memory = setup, .nth_answers = {{new_block, 1, 0}}}, name + "daily 3 Sep rows fail");
            emit.add(daily, {.registers = regs, .memory = setup, .answers = {{entry(Role::configure), 0xffffffffu}}, .answered_checked = {entry(Role::configure)}},
                     name + "daily 3 Sep configure fails");
            emit.add(daily, {.registers = regs, .memory = setup, .answers = {{fixture_tree, 0xffffffffu}}}, name + "daily 3 Sep fixture tree fails");
            emit.add(daily, {.registers = regs, .memory = with(date(2, 9, y), {w8(object + 0x45, 0)})}, name + "daily 2 Sep");
            // The next club archive can reuse both 8-byte date copies.
            // Seed the bytes the DATE constructor leaves untouched and
            // require the copies after the FA Cup frame has unwound.
            const auto frame = std::uint32_t(s.r<4>(4)) - 0x1e0;
            const auto copies = with(date(2, 9, y), {w8(object + 0x45, 0), w32(frame + 0x4c, 0x00ab0bcd),
                                                      w32(frame + 0x54, 0x00345678), w32(frame + 0x3c, 0),
                                                      w32(frame + 0x44, 0)});
            emit.add(daily, {.registers = regs, .memory = copies, .answers = {{0x10482ca0, 1}},
                             .verify = [frame](State& st) {
                                 for (auto at : {0x38u, 0x40u}) {
                                     if (st.memory.read<4>(frame + at) != st.memory.read<4>(frame + at + 16) ||
                                         st.memory.read<4>(frame + at + 4) != st.memory.read<4>(frame + at + 20)) return false;
                                 }
                                 return st.memory.read<1>(frame + 0x3e) == 11 && st.memory.read<1>(frame + 0x46) == 0x56;
                             }}, name + "daily archived date padding");
            emit.add(daily, {.registers = regs, .memory = with(date(3, 9, 1999), {w8(object + 0x45, 0), w16(object + 0x40, 1999)})}, name + "daily 3 Sep 1999 set-up");
            for (const std::uint32_t flag : {0u, 1u, 2u})
                for (const std::uint32_t human : {0u, 1u})
                    emit.add(daily, {.registers = regs, .memory = with(date(1, 9, 1999), {w8(object + 0x45, 0), w8(object + 0xb4, flag)}),
                                     .answers = {{0x1014c2e0, human}}},
                             name + "daily 1 Sep 1999 flag " + num(flag) + " human " + num(human));
            // select_entrants: the seasons the rules date, the nation's flag, the finalists' groups, the held clubs.
            const auto nation = r32(s, r32(s, object + 4) + 8);
            const auto flagged = std::uint32_t(s.memory.read<1>(nation + 0x120)) | 4u;
            const auto clubs = r32(s, toc(s, -0x7be8)), total = r32(s, toc(s, -0x7b50));
            std::uint32_t conference = 0, premier = 0, outside = 0, third = 0;
            for (std::uint32_t k = 0; k < total && k < 20000; ++k) {
                const auto club = clubs + k * 0x248, at = r32(s, club + 0x30);
                if (!at) continue;
                const auto id = r32(s, at);
                if (!conference && id == r32(s, toc(s, -0x6874))) conference = club;
                if (!premier && id == r32(s, toc(s, -0x67a0))) premier = club;
                if (!third && id == r32(s, toc(s, -0x67ac))) third = club;
                bool listed = false;
                for (const std::int32_t cell : {-0x67a0, -0x67a4, -0x67a8, -0x67ac, -0x6874, -0x7a0c}) listed = listed || id == r32(s, toc(s, cell));
                if (!outside && !listed && r32(s, club + 0x2c) == r32(s, toc(s, -0x7b98)) + r32(s, toc(s, -0x7a10)) * 0x128) outside = club;
            }
            std::fprintf(stderr, "world: fa_cup clubs conference %08x premier %08x third %08x outside %08x\n", conference, premier, third, outside);
            emit.add(select, {.registers = {{3, object}}, .memory = {w16(object + 0x40, 1999)}}, name + "entrants 1999");
            emit.add(select, {.registers = {{3, object}}, .memory = {w16(object + 0x40, 1999), w8(object + 0xb4, 2)}}, name + "entrants 1999 kept in");
            emit.add(select, {.registers = {{3, object}}, .memory = {w16(object + 0x40, 2001)}}, name + "entrants 2001");
            emit.add(select, {.registers = {{3, object}}, .memory = {w8(nation + 0x120, flagged)}}, name + "entrants nation flag");
            for (const auto& [label, a, b] : std::initializer_list<std::tuple<const char*, std::uint32_t, std::uint32_t>>{
                     {"Conference and outside", conference, outside}, {"outside and Conference", outside, conference},
                     {"both outside", outside, outside}, {"both Conference", conference, conference},
                     {"league clubs", premier, third}, {"none", 0, 0}, {"winner only", outside, 0}})
                emit.add(select, {.registers = {{3, object}}, .memory = {w8(nation + 0x120, flagged)}, .answers = {{placed_club, a}, {placed_club, b}}},
                         name + "finalists " + label);
            emit.add(select, {.registers = {{3, object}}, .memory = {w32(clubs + 0x30, r32(s, conference + 0x30))}}, name + "first club in the Conference");
            // The held clubs: the defaults the TOC names (a Premier League and a Third Division club), and the held competition this season.
            const auto defaults = toc(s, -0x4654);
            emit.add(select, {.registers = {{3, object}}, .memory = {w32(defaults, premier), w32(defaults + 4, third)}}, name + "held defaults");
            emit.add(select, {.registers = {{3, object}}, .memory = {w32(toc(s, -0x7a10), 0xffffffffu)}}, name + "no nation (no pool)");
            {
                const auto table = toc(s, -0x7b44);
                const auto id = r32(s, toc(s, -0x6960));
                std::uint32_t held = 0;
                for (std::uint32_t k = 0; k < r32(s, table + 0xa4) && k < 4096; ++k)
                    if (const auto e = r32(s, r32(s, table + 0xa8) + k * 4); e && r32(s, r32(s, e + 4)) == id) { held = e; break; }
                std::fprintf(stderr, "world: fa_cup held competition %08x\n", held);
                // The held competition's English clubs: its own vt +0x60 (COMP 0x10451d10) runs for real on the held object made a
                // one-stage cup (+0x30 last stage -1, +0x43 not 2) whose entrant rows (+0xa4, eight bytes, +0x3e of them) are a scratch
                // list of clubs; it lists the distinct clubs, select_entrants keeps the English ones (at most two).
                if (held) {
                    const auto list = out_base + 0x600;
                    std::uint32_t foreign = 0;
                    for (std::uint32_t k = 0; k < total && k < 20000 && !foreign; ++k)
                        if (const auto club = clubs + k * 0x248, its = r32(s, club + 0x2c); its && r32(s, its + 0x68) != r32(s, toc(s, -0x7a10))) foreign = club;
                    std::fprintf(stderr, "world: fa_cup held foreign club %08x\n", foreign);
                    const auto held_case = [&](const std::string& label, std::uint32_t entry_at, std::vector<std::uint32_t> listed, std::uint32_t,
                                               std::vector<ce::Write> memory, std::vector<std::pair<unsigned, std::uint32_t>> registers,
                                               std::vector<std::pair<std::uint32_t, std::uint32_t>> answers) {
                        for (std::size_t n = 0; n < listed.size(); ++n) memory.push_back(w32(list + 8 * n, listed[n]));
                        std::uint32_t season = s.memory.read<2>(object + 0x40);
                        for (const auto& w : memory) if (w.address == object + 0x40 && w.size == 2) season = w.value;
                        for (const auto& w : {w16(held + 0x40, season), w32(held + 0x30, 0xffffffffu), w8(held + 0x43, 1), w32(held + 0xa4, list),
                                              w16(held + 0x3e, std::uint32_t(listed.size()))})
                            memory.push_back(w);
                        // The held count and withdrawn byte the rules give (checked by --verify-rewrite): English clubs listed, at most two,
                        // or the 1999 withdrawal of a single one unless kept in.
                        std::uint32_t english = 0;
                        for (const auto club : listed) english += club != foreign;
                        english = std::min(english, 2u);
                        bool kept = false;
                        for (const auto& w : memory) kept = kept || (w.address == object + 0xb4 && w.value == 2);
                        const bool withdrawn = season == 1999 && english == 1 && !kept;
                        const auto fa = object;
                        Case item{.registers = std::move(registers), .memory = std::move(memory), .answers = std::move(answers)};
                        item.verify = [fa, english, withdrawn](State& st) {
                            guest::Cpu c(st);
                            return c.u8(fa + 0xb5) == (withdrawn ? 0 : english) && c.u8(fa + 0xb6) == (withdrawn ? 1 : 0);
                        };
                        emit.add(entry_at, std::move(item), name + label);
                    };
                    const auto sp = 0u;
                    const auto direct = std::vector<std::pair<unsigned, std::uint32_t>>{{3, object}};
                    held_case("held 1 English", select, {premier}, sp, {}, direct, {});
                    held_case("held 2 English", select, {premier, conference}, sp, {}, direct, {});
                    held_case("held 3 English", select, {premier, third, outside}, sp, {}, direct, {});
                    held_case("held 1 English, 1 foreign", select, {foreign, premier}, sp, {}, direct, {});
                    held_case("held English finalist", select, {conference, premier}, sp, {w8(nation + 0x120, flagged)}, direct,
                              {{placed_club, conference}, {placed_club, outside}});
                    for (const std::uint32_t flag : {0u, 2u}) {
                        held_case("held 1 English 1999 flag " + num(flag), select, {premier}, sp, {w16(object + 0x40, 1999), w8(object + 0xb4, flag)}, direct, {});
                        held_case("held 2 English 1999 flag " + num(flag), select, {premier, third}, sp, {w16(object + 0x40, 1999), w8(object + 0xb4, flag)}, direct, {});
                    }
                    held_case("daily 3 Sep set-up, held 2 English", daily, {premier, third}, sp - 0x1e0, setup, regs, {});
                    held_case("daily 3 Sep 1999 set-up, held 1 English", daily, {premier}, sp - 0x1e0,
                              with(date(3, 9, 1999), {w8(object + 0x45, 0), w16(object + 0x40, 1999)}), regs, {});
                }
                if (held)
                    for (const std::uint32_t hy : {y, 1999u})
                        emit.add(select, {.registers = {{3, object}}, .memory = {w16(held + 0x40, hy), w16(object + 0x40, hy)}}, name + "held competition this season " + num(hy));
            }
            for (const std::uint32_t count : {0u, 1u, 2u})
                for (const std::uint32_t out : {0u, 1u})
                    emit.add(entry(Role::stage_calendar), {.registers = outs, .memory = {w8(object + 0xb5, count), w8(object + 0xb6, out)}},
                             name + "stage -1, held " + num(count) + " withdrawn " + num(out));
            emit.add(entry(Role::stage_calendar), {.registers = outs, .memory = {w16(object + 0x3e, 151)}}, name + "stage -1, 151 clubs");
            for (const std::uint32_t answer : {1u, 0u})
                for (const std::uint32_t version : {0x3e001u, 0x3e002u, 0xfffc1fffu})  // the save version word (abs() is taken)
                    emit.add(entry(Role::load_extra), {.registers = {{3, object}, {4, out_base + 0x100}}, .memory = {w32(toc(s, -0x7b74), version)},
                                                       .answers = {{read_block, answer}, {read_block, answer}, {read_block, answer}}},
                             name + "load reads " + num(answer) + " version " + num(version));
            for (const std::uint32_t answer : {1u, 0u})
                emit.add(entry(Role::save_extra), {.registers = {{3, object}, {4, out_base + 0x100}}, .answers = {{write_block, answer}, {write_block, answer}, {write_block, answer}}}, name + "save writes " + num(answer));
            for (const std::uint32_t bound : {0u, 1u, 24u, 0xfffffffbu, 0xffffffffu, 0x7fffu, 0x10000u, 0x12345u, 0xffff0000u, 0x7fffffffu})
                emit.add(entry(Role::random), {.registers = {{3, bound}}}, name + "random " + num(bound));
            // The pool's cursor at its end: the next draw refills the salt through the generator.
            const auto at_end = w32(toc(s, -0x7b84), r32(s, toc(s, -0x7b88)));
            for (const std::uint32_t bound : {24u, 0x12345u})
                emit.add(entry(Role::random), {.registers = {{3, bound}}, .memory = {at_end}}, name + "random refill " + num(bound));
            emit.add(select, {.registers = {{3, object}}, .memory = {at_end}}, name + "entrants, the pool refilled");
            for (const std::uint32_t opened : {0u, 1u})
                emit.add(entry(Role::news_action), {.registers = {{3, out_base + 0x400}, {4, out_base + 0x500}}, .answers = {{0x1073e4b0, opened}, {0x1073f1e0, 0}}},
                         name + "news action opened " + num(opened));
            emit.add(entry(Role::dialog_draw), {.registers = {{3, 0}}}, name + "dialog draw");
            // The same with the screen manager's calls answered (the headless world has no screen: the first one faults).
            emit.add(entry(Role::dialog_draw), {.registers = {{3, 0}}, .answers = {{0x10713260, 0}, {0x102a1070, 0}, {0x100c7bc0, 0}, {0x10744250, 0},
                                                {0x10727890, 0}, {0x107442f0, 0}, {0x1074a350, 0}, {0x107198c0, 0x1234}, {0x107444e0, 0}}},
                     name + "dialog draw, screen answered");
            const auto screens = toc(s, -0x7bb0);
            for (const std::uint32_t chosen : {0u, 1u, 2u})
                for (const std::uint32_t handled : {0u, 5u})
                    emit.add(entry(Role::dialog_answer), {.registers = {{3, 0xffffffffu}}, .memory = {w16(screens + 0x260000 - 0x7e62, chosen)},
                                                          .answers = {{0x102cd0c0, 0}, {0x102a54b0, handled}, {0x102a83a0, 3}}},
                             name + "dialog answer " + num(chosen) + " handled " + num(handled));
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
    return address >= 0x104bfd60 && address < 0x104c7730;
}
void print_case_counts(const std::vector<Case>& all) {
    std::map<std::uint32_t, unsigned> per_entry;
    for (const auto& item : all) ++per_entry[item.entry];
    std::map<std::string, unsigned> per_role;
    unsigned without = 0;
    for (const auto entry : cup_engine_entries()) {
        const auto count = per_entry.count(entry) ? per_entry[entry] : 0;
        for (const auto* p : {&cup_engine::england::charity, &cup_engine::england::fa_trophy, &cup_engine::england::league_cup,
                              &cup_engine::england::fa_cup, &cup_engine::england::auto_cup})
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
    // The FA Cup's construct (its only caller, SETUP's 0x103513c0, reads none: --after 0x104c3d20), its select_entrants (as the
    // League Cup's: its only caller, the daily's 0x104c626c, reads r3-r10 only through the glue to vt +0x94, this class's
    // configure 0x104c6020, e1, whose glue to vt +0x44 reaches 0x104c4100, 1f, r3-r7, which configure sets; and the assertion
    // chain) and its Random(n) (its three callers, 0x104c50f4, 0x104c5254 and itself at 0x104c5c2c, read only r3).
    0x104c3d20, 0x104c4930, 0x104c5850,
    // The FA Cup's load_extra (r4 the version test's `lis r4,4`): no direct caller (register_contract.py --after 0x104c6400), and
    // of the glue sites that load slot 0x28 none reads r4-r10 after the call (virtual_after.py 0x28: 4 sites).
    0x104c6400,
    // The Auto Windscreens Shield. construct: its only caller, SETUP's 0x10351440, reads none (--after 0x104bfd60). select_entrants
    // 0x104c0930: its only caller, construct's 0x104bfef8, reads r3-r10 only through the glue to vt +0x94, this class's configure
    // 0x104c0e60 (e1: r3 and r8-r10 only through its own glue to vt +0x44, the class's stage_calendar 0x104c0280: 1f, r3-r7, which
    // configure sets), and the assertion chain, whose arguments the caller sets. select_pool 0x104c0f00: both callers (0x104bfe90,
    // 0x104c0b98) read only r3. create_sections 0x104c1380: its callers (0x104c0058, 0x104c0e1c) read r4-r10 only through delete[]
    // 0x10775170 (01) and the glue to vt +0x9c (construct: the base CUP's 0x10479100, 01) or vt +0x64 (new_season: this class's
    // rank_teams 0x104c19d0, 01). club_event and describe_fixture: no direct caller, and none of the glue sites loading slot 0x4c (3)
    // or 0x50 (2) reads r4-r10 after the call (virtual_after.py).
    0x104bfd60, 0x104c0930, 0x104c0f00, 0x104c1380, 0x104c1870, 0x104c0800,
};
// stage_calendar: of the 358 glue sites loading slot 0x44, one (0x10450fb0) reads r8-r10 after the call, none r4-r7
// (.local/rewrites/ita_series/engine/virtual_after.py 0x44); it has no direct caller.
constexpr ce::VolatileRead volatile_read[] = {{0x104c3650, 0x70}, {0x104c6cf0, 0x70}, {0x104c20d0, 0x70}, {0x104c4100, 0x70},
                                               {0x104c0280, 0x70}};
int main(int argc, char** argv) {
    static const ce::Family family{
        .binary = "cm-cup-engine-checks",
        .description = "English cup",
        .env_prefix = "CM_CUP_ENGINE",
        .routines_file = "cup_engine_routines.inc",
        .family_code = family_code,
        .routine_count = 49,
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
