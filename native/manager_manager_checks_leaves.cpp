// MANAGER_MANAGER.CPP checker cases for the leaves block (manager_manager_leaves.hpp): 0x101a9e00, 0x101b2a30,
// 0x101b1720, 0x101b7830, 0x101b8e80, 0x101b0020, 0x101b0f30, 0x101bb900, 0x101bdf00 and the three stubs.
//
// Most cases build their records in the scratch area (the object, its row table, the clubs, a manager, a
// league, the results record, a deal) and point the game's cells at them, so every value a test reads is
// chosen; the module's draw table is redirected to a scratch array the case fills (a draw is the halfword
// after the cursor plus the base cell, so a case picks each draw's residues, and the sign through the base).
// Routines of other units are answered where a case needs to choose their result (the club and manager flags,
// the deals, the results record, the league's virtual test, the employer's record, the staff level, the news
// reach, the days between two dates) and run for real in the "real" families (the news record's own
// routines 0x102bdf90 / 0x102cb4b0 always run). The stack bytes a callee would write for the original (the
// league bytes at sp+0x3a, the people list of 0x103fc710) are poked at the call, from the frame address the
// original's prologue gives (the checker's stack pointer less the frame size).
#include "manager_manager_checks.hpp"
#include "guest_abi.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace cm::aot::manager_manager_checks {
namespace {
using u32 = std::uint32_t;
constexpr u32 reason_entry = 0x101a9e00, outcome_entry = 0x101b2a30, reach_entry = 0x101b1720, tenure_entry = 0x101b7830,
              names_entry = 0x101b8e80, red_entry = 0x101b0020, ratings_entry = 0x101b0f30, request_text_entry = 0x101bb900,
              pair_text_entry = 0x101bdf00;
namespace routine {
constexpr u32 club_flag = 0x100c7d00, manager_flag = 0x100d3c40, signed_flag = 0x100d9440, deal = 0x10082f90,
              results = 0x10459b50, league_bytes = 0x10462870, glue = 0x10781320, days = 0x10718130,
              employer_record = 0x10103510, staff_level = 0x100d2f50, news_for_person = 0x103fc710,
              file_news = 0x102cc140, file_news_more = 0x102cc030, desk_big = 0x102cc8e0, desk_club = 0x102cc400,
              desk_league = 0x102cc280, redraw = 0x1077b770;
}

// ---- the scratch layout of the block ----
namespace at {
constexpr u32 base = scratch_base + 0x40000;
constexpr u32 object = base + 0x000, table = base + 0x100,       // rows of 0x4c bytes, club ids 0..7
    clubs = base + 0x1000,                                       // 0x248 bytes each, three clubs
    persons = base + 0x2000,                                     // 50 persons of 0x70 bytes
    manager = base + 0x4000, owner = base + 0x4100, staff = base + 0x4200,
    names = base + 0x4300,                                       // six name records of 0x40 bytes
    region = base + 0x5000, league_cell = base + 0x5200, league = base + 0x5300, vtable = base + 0x5400,
    league_table = base + 0x5500, results = base + 0x5700, deal = base + 0x5900, employer = base + 0x6000,
    people_list = base + 0x6100, person = base + 0x6200, text = base + 0x6400,
    draws = base + 0x8000;
constexpr u32 name(unsigned n) { return names + 0x40 * n; }
constexpr u32 club(unsigned n) { return clubs + 0x248 * n; }
constexpr u32 row(unsigned id) { return table + 0x4c * id; }
}

struct Rng {
    std::uint64_t state;
    u32 next() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return u32(state >> 33);
    }
    u32 below(u32 n) { return next() % n; }
    template <class T> T pick(std::initializer_list<T> values) { return *(values.begin() + below(unsigned(values.size()))); }
};

// A case under construction.
struct Fx {
    const Scenario& sc;
    Case item;
    Fx(const Scenario& scenario, u32 entry, std::string label) : sc(scenario) {
        item.entry = entry;
        item.label = std::move(label);
    }
    void w1(u32 where, u32 v) { item.memory.push_back({1, where, v & 0xff}); }
    void w2(u32 where, u32 v) { item.memory.push_back({2, where, v & 0xffff}); }
    void w4(u32 where, u32 v) { item.memory.push_back({4, where, v}); }
    void d(u32 where, std::uint64_t bits) { w4(where, u32(bits >> 32)); w4(where + 4, u32(bits)); }
    void regs(std::initializer_list<std::pair<unsigned, u32>> r) { item.registers.insert(item.registers.end(), r.begin(), r.end()); }
    void answer(u32 entry, u32 value) { item.answers.push_back({entry, value}); }
    u32 cell(int slot) const { return sc.toc(slot); }
    u32 value_of(int slot) const { return sc.global(slot); }
    // The stack pointer the original's prologue leaves: the checker's, less the frame.
    u32 frame(u32 size) const { return u32(sc.s.r<4>(guest::reg::gpr(1))) - size; }
    // The game's date cell (+0 int16, +2 u16, +4 byte) and the event date (TOC -0x7a9c).
    void today(u32 year, u32 day, u32 extra = 0) {
        w2(cell(-0x7b80), day);
        w2(cell(-0x7b80) + 2, year);
        w1(cell(-0x7b80) + 4, extra);
    }
    void event(u32 year, u32 day) {
        w2(cell(-0x7a9c), day);
        w2(cell(-0x7a9c) + 2, year);
    }
    // The module's draw table: the cursor at the scratch array, each draw's halfword after it, `base` in the base
    // cell; `available` draws before the table wraps (the redraw answers `redraw_value`, and the first entry of the
    // real table, which a wrap reads, takes `first_value`).
    void draws(const std::vector<u32>& values, u32 base = 0, unsigned available = 200, u32 redraw_value = 7,
               u32 first_value = 0x1234) {
        w4(cell(-0x7b84), at::draws);
        w4(cell(-0x7b90), base);
        w4(sc.toc(-0x7b88), at::draws + 2 * available);
        w2(sc.toc(-0x7b8c), first_value);
        unsigned k = 0;
        for (const auto v : values) w2(at::draws + 2 + 2 * k++, v);
        answer(routine::redraw, redraw_value);
    }
    Case&& done() { return std::move(item); }
};

// The row table for the scratch object (the club ids' rows).
void object_table(Fx& f) {
    f.w4(at::object, at::table);
    f.regs({{3, at::object}});
}

constexpr std::uint64_t one = 0x3ff0000000000000ULL, two = 0x4000000000000000ULL, minus_zero = 0x8000000000000000ULL,
                        nan = 0x7ff8000000000000ULL, minus_one = 0xbff0000000000000ULL;


// ======================================================================================================
// 0x101a9e00: the board's reason to part with the manager
// ======================================================================================================
struct Reason {
    std::string label;
    unsigned club = 1;
    u32 flag_answer = 0, signed_answer = 0;
    std::uint64_t slots = 0, half_slots = 0;  // bit n: person slot n with a person whose +0x14 is set / not set
    u32 deal_mode = 1;                        // 0 no deal, 1 flagged 0x10000000, 2 the other bits, 3 all bits
    bool league = true, region = true, entry = true, results_null = false;
    u32 region_byte = 1;
    u32 results_4 = 0x20, results_58 = 5, glue_answer = 1;
    u32 league_3e = 20, league_c3 = 0, byte_3a = 0, results_76 = 10;
    bool kind_one = false;  // 0x10197f00 finds a first entry within ten days: kind 1
    u32 flags = 0, f10 = 0, f12 = 0, f14 = 0, f16 = 0;
    std::uint64_t limit = 0, budget = 0;
    u32 second = 0, first = 0;
    bool manager = false;
    std::vector<u32> draws;
    u32 draw_base = 0;
    unsigned available = 200;
    u32 manager_a = 0, manager_b = 0;  // 0: the date 10 / (today's year less one), and today's second word
    bool answer_days = false;
    u32 days_answer = 0;
};

Case reason_case(const Scenario& sc, const Reason& r) {
    Fx f(sc, reason_entry, "leaves reason " + r.label);
    object_table(f);
    f.regs({{4, r.club}});
    const u32 club = at::club(r.club);
    f.w4(f.cell(-0x7be8), at::clubs);
    f.w4(f.cell(-0x7b5c), at::league_table);
    f.w4(at::league_table + 5 * 4, r.entry ? at::league : 0);
    f.w4(club + 0x2c, r.region ? at::region : 0);
    f.w4(club + 0x30, r.league ? at::league_cell : 0);
    f.w4(at::league_cell, 5);
    f.w4(club + 0x90, r.manager ? at::manager : 0);
    f.w4(at::manager + 0x4c, r.manager_a ? r.manager_a : (10u << 16) | ((sc.r32(f.cell(-0x7b80)) & 0xffff) - 1));
    f.w4(at::manager + 0x50, r.manager_b ? r.manager_b : sc.r32(f.cell(-0x7b80) + 4));
    for (unsigned n = 0; n < 50; ++n) {
        const bool full = r.slots >> n & 1, half = r.half_slots >> n & 1;
        if (!full && !half) continue;
        f.w4(club + 0x98 + 4 * n, at::persons + 0x70 * n);
        f.w4(at::persons + 0x70 * n + 0x14, full ? 1 : 0);
    }
    f.answer(routine::deal, r.deal_mode == 0 ? 0 : at::deal);
    f.w4(at::deal + 0x50, r.deal_mode == 1 ? 0x10000000u : r.deal_mode == 2 ? 0xefffffffu : 0xffffffffu);
    f.w1(at::region + 0x120, r.region_byte);
    f.w1(at::results + 4, r.results_4);
    f.w4(at::results + 0x58, r.results_58);
    f.w1(at::results + 0x76, r.results_76);
    if (r.kind_one) {
        const auto today = f.cell(-0x7b80);
        f.w4(at::results + 0x1c, 2);
        f.w4(at::results + 0x28, sc.r32(today));
        f.w4(at::results + 0x2c, sc.r32(today + 4));
    }
    f.answer(routine::results, r.results_null ? 0 : at::results);
    f.w4(at::league, at::vtable);
    f.w4(at::league + 8, at::people_list);
    f.w2(at::league + 0x3e, r.league_3e);
    f.w1(at::league + 0xc3, r.league_c3);
    f.w4(at::vtable + 0xa4, 0x101a9e00);
    f.answer(routine::club_flag, r.flag_answer);
    f.answer(routine::signed_flag, r.signed_answer);
    f.answer(routine::glue, r.glue_answer);
    f.answer(routine::league_bytes, 0);
    const u32 frame = f.frame(0xa0);
    f.item.pokes.push_back({routine::league_bytes, {{1, frame + 0x3a, r.byte_3a}, {1, frame + 0x39, 0x5a}, {1, frame + 0x38, 0xa5}}});
    // The glue saves the caller's TOC in the frame (+0x14) and the caller reloads it; an answered glue saves nothing.
    f.item.pokes.push_back({routine::glue, {{4, frame + 0x14, 0x108bba90}}});
    const u32 row = at::row(r.club);
    f.w1(row + 2, r.flags);
    f.w2(row + 6, r.first);
    f.w2(row + 0xa, r.second);
    f.w2(row + 0x10, r.f10);
    f.w2(row + 0x12, r.f12);
    f.w2(row + 0x14, r.f14);
    f.w2(row + 0x16, r.f16);
    f.d(row + 0x30, r.budget);
    f.d(row + 0x38, r.limit);
    f.draws(r.draws, r.draw_base, r.available);
    if (r.answer_days) f.answer(routine::days, r.days_answer);
    return f.done();
}

void reason_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](Reason r) {
        r.label += " #" + std::to_string(n++);
        cases.push_back(reason_case(sc, r));
    };
    const auto label = [](const char* what, std::int64_t a = 0, std::int64_t b = 0) {
        return std::string(what) + " " + std::to_string(a) + "/" + std::to_string(b);
    };
    // the club's flag (0x100c7d00): a byte, tested sign-extended
    for (const u32 answer : {0u, 1u, 0x100u, 0x80u, 0xffu, 0xffffff00u, 0x101u})
        add({.label = label("flag", answer), .flag_answer = answer, .signed_answer = 1, .manager = true});
    // the deals: which slots count and how (50 slots, the count is a signed byte, tested above 2)
    const std::uint64_t slot_masks[] = {0, 1, 3, 7, 0xf, (1ULL << 50) - 1, 1ULL << 49, 7ULL << 47, 3ULL << 48, 0x5555555555555ULL, 0x8000000000ULL};
    for (const auto mode : {0u, 1u, 2u, 3u})
        for (const auto mask : slot_masks)
            for (const auto half : {0ULL, 0x2aaaaaaaaaaaaULL})
                add({.label = label("deals", mode, std::int64_t(mask % 1000)), .signed_answer = 1, .slots = mask & ~half,
                     .half_slots = half & ~mask, .deal_mode = mode});
    // people without the +0x14 word only, never counted
    add({.label = "half slots only", .signed_answer = 1, .half_slots = (1ULL << 50) - 1});
    // the manager flag: a byte again
    for (const u32 answer : {0u, 1u, 0x100u, 0x80u, 0xffu, 0xffffff00u})
        add({.label = label("signed", answer), .signed_answer = answer, .f12 = u32(-0x12d) & 0xffff, .limit = two, .budget = one});
    // the league chain: each link missing in turn, then the results and the virtual test
    add({.label = "no league", .signed_answer = 1, .league = false});
    add({.label = "no region", .signed_answer = 1, .region = false});
    for (const u32 b : {0u, 1u, 0x100u, 0x80u, 0xffu, 0x101u}) add({.label = label("region byte", b), .signed_answer = 1, .region_byte = b});
    add({.label = "no table entry", .signed_answer = 1, .entry = false});
    add({.label = "no results", .signed_answer = 1, .results_null = true});
    for (const u32 r4 : {0u, 0x19u, 0x1au, 0x80u, 0xffu, 0x1ffu})
        for (const u32 r58 : {0u, 1u, 2u, 0x7fffffffu, 0x80000000u, 0xffffffffu})
            add({.label = label("results", r4, r58), .signed_answer = 1, .results_4 = r4, .results_58 = r58});
    for (const u32 g : {0u, 1u, 0x100u, 0x80u, 0xffffff00u, 0x7fu})
        add({.label = label("glue", g), .signed_answer = 1, .glue_answer = g, .byte_3a = 0, .results_76 = 40});
    // the 0xb rule: the results' byte +0x76 against the limit, the league byte under it
    const std::pair<u32, u32> limits[] = {{20, 0}, {20, 5}, {0x8000, 0}, {5, 0x80}, {0x7fff, 0xff}, {0x7fff, 0x80}, {0xfffb, 0xfb}, {0, 0}, {300, 0}};
    for (const auto& [e3, c3] : limits) {
        const std::int32_t limit = std::int32_t(std::int16_t(e3)) - std::int32_t(std::int8_t(c3));
        for (const std::int32_t delta : {-1, 0, 1}) {
            const auto r76 = std::clamp<std::int32_t>(limit + delta, 0, 255);
            for (const std::int32_t other : {-1, 0, 1, 300, -300}) {
                const auto b3a = std::clamp<std::int32_t>(limit + other, 0, 255);
                add({.label = label("limit", limit, delta * 10 + other), .signed_answer = 1, .league_3e = e3, .league_c3 = c3,
                     .byte_3a = u32(b3a), .results_76 = u32(r76)});
            }
        }
    }
    // the 0xa rule: the budget under the limit (doubles) with the row's +0x12 under -300
    const std::uint64_t doubles[][2] = {{one, two}, {two, one}, {one, one}, {nan, one}, {one, nan}, {minus_zero, 0}, {0, minus_zero},
                                        {minus_one, 0}, {0, 0}, {nan, nan}};
    for (const auto signed_answer : {0u, 1u, 0x80u})
        for (const auto& pair : doubles)
            for (const u32 units : {0xfed4u /* -300 */, 0xfed3u, 0xfed5u, 0u, 0x8000u, 0x7fffu})
                add({.label = label("budget", std::int64_t(pair[0] >> 32), units), .signed_answer = signed_answer, .f12 = units,
                     .limit = pair[1], .budget = pair[0]});
    // the units rule with the draw: +0x12 under -750 and the kind byte of 0x10197f00 not 1, a draw that is a multiple of 3
    for (const bool kind_one : {false, true})
        for (const u32 units : {0xfd12u /* -750 */, 0xfd11u, 0xfd13u, 0x8000u, 0u})
            for (const u32 draw : {0u, 3u, 4u, 5u, 6u, 0xffffu})
                for (const u32 draw_base : {0u, 0xffff0000u, 0x80000000u})
                    add({.label = label("units draw", units, draw), .kind_one = kind_one, .f12 = units, .draws = {draw}, .draw_base = draw_base});
    // the row's flag 0x10 (with the manager flag)
    for (const u32 flags : {0u, 0x10u, 0xefu, 0xffu, 0x08u, 0x18u, 0x100u})
        for (const u32 signed_answer : {0u, 1u})
            add({.label = label("row flags", flags, signed_answer), .signed_answer = signed_answer, .flags = flags});
    for (const u32 v : {0xfea2u /* -0x15e */, 0xfea1u, 0xfea3u, 0x8000u, 0x7fffu, 0u}) add({.label = label("f10", v), .f10 = v});
    for (const u32 v : {0xfd12u, 0xfd11u, 0xfd13u, 0x8000u, 0x7fffu, 0u}) add({.label = label("f14", v), .f14 = v});
    // the order of the rules: several firing at once
    add({.label = "0xb before the rest", .signed_answer = 1, .byte_3a = 3, .results_76 = 40, .f10 = 0xf000, .f12 = 0xf000, .limit = two, .budget = one});
    add({.label = "0xa before the 2", .signed_answer = 1, .f12 = 0xfd00, .limit = two, .budget = one, .draws = {3}});
    add({.label = "2 before 7", .signed_answer = 1, .flags = 0x10, .f12 = 0xfd00, .draws = {3}});
    add({.label = "7 before 3", .signed_answer = 1, .flags = 0x10, .f10 = 0xf000});
    add({.label = "3 before 5", .f10 = 0xf000, .f14 = 0xf000});
    add({.label = "5 before 8", .f14 = 0xf000, .second = 3, .first = 9, .draws = {1, 5}});
    // the two counters: draws modulo each, 0 skips the draw; the first (+0xa) is the lower one
    const std::int16_t counters[] = {0, 1, -1, 2, 3, -3, 7, 0x7fff, -0x8000};
    const std::pair<u32, u32> draw_pairs[] = {{0, 0}, {1, 0}, {2, 5}, {5, 2}, {7, 7}, {10, 3}, {0xffff, 1}, {4, 0xfffe}};
    for (const auto second : counters)
        for (const auto first : counters)
            for (const auto& [x, y] : draw_pairs) {
                add({.label = label("counters", second, first), .second = u32(std::uint16_t(second)), .first = u32(std::uint16_t(first)),
                     .draws = {x, y}});
            }
    for (const auto second : {3, -3, 1000})
        for (const u32 base : {0xffff0000u, 0x80000000u, 0x7fff0000u})
            for (const auto& [x, y] : {draw_pairs[2], draw_pairs[4], draw_pairs[6]})
                add({.label = label("counters base", second, base), .second = u32(std::uint16_t(second)), .first = 10, .draws = {x, y}, .draw_base = base});
    // the +0x16 rule
    for (const u32 v : {0xfd12u, 0xfd11u, 0xfd13u, 0x8000u, 0u})
        for (const u32 draw : {0u, 3u, 4u, 5u, 6u})
            for (const u32 base : {0u, 0xffff0000u})
                add({.label = label("f16", v, draw), .f16 = v, .draws = {draw}, .draw_base = base});
    // the manager rule: a draw modulo 2000 and the days since the manager's dates (answered, then for real)
    for (const u32 draw : {0u, 1u, 1999u, 2000u, 2001u, 12345u, 0xffffu})
        for (const u32 base : {0u, 0xffff0000u, 0x80000000u, 0xfffff000u, 0x7fff0000u}) {
            const std::int32_t x = std::int32_t(draw + base), rest = x % 2000;
            for (const std::int32_t delta : {-1, 0, 1, 1000, -100000})
                add({.label = label("manager", draw, delta), .manager = true, .draws = {draw}, .draw_base = base, .answer_days = true,
                     .days_answer = u32(rest + 0x3e8 + delta)});
        }
    for (const std::int32_t days : {0, 1, -1, 0x7fffffff, std::int32_t(0x80000000)})
        add({.label = label("manager days", days), .manager = true, .draws = {5}, .answer_days = true, .days_answer = u32(days)});
    add({.label = "manager real days", .manager = true, .draws = {1500}});
    add({.label = "manager real days far", .manager = true, .draws = {5}, .manager_a = 0x00010002, .manager_b = 0x00030004});
    // wraps of the table at each of the five draw sites
    for (const unsigned available : {0u, 1u, 2u, 3u})
        for (const u32 redraw : {7u, 0u, 0x1ffffu}) {
            Reason a{.label = label("wrap units", available, redraw), .f12 = 0xfd00, .draws = {3, 3, 3, 3}, .available = available};
            add(a);
            Reason b{.label = label("wrap counters", available, redraw), .second = 3, .first = 9, .draws = {1, 5, 3}, .available = available};
            add(b);
            Reason d{.label = label("wrap f16", available, redraw), .f16 = 0xfd00, .draws = {4}, .available = available};
            add(d);
            Reason e{.label = label("wrap manager", available, redraw), .manager = true, .draws = {1, 2}, .available = available,
                     .answer_days = true, .days_answer = 3000};
            add(e);
        }
    // a first draw that wraps while the rest of the row holds every rule
    add({.label = "all rules", .signed_answer = 1, .f12 = 0xfd00, .f16 = 0xfd00, .second = 3, .first = 9, .manager = true, .draws = {1, 5, 1, 1, 3},
         .answer_days = true, .days_answer = 5000});
}

// Real clubs: nothing answered but the draws; the object of the career.
void reason_real(const Scenario& sc, std::vector<Case>& cases) {
    for (unsigned k = 0; k < 80; k += 1) {
        Case item{.entry = reason_entry, .registers = {{3, sc.global(-0x79f0)}, {4, k}}, .label = "leaves reason real club " + std::to_string(k)};
        cases.push_back(std::move(item));
    }
}

// ======================================================================================================
// the news posts: 0x101b2a30, 0x101b1720, 0x101b7830, 0x101b8e80
// ======================================================================================================
// The event date (not after today unless a case says so) and today's date.
struct Dates {
    u32 today_year = 2001, today_day = 100, today_extra = 0x42, event_year = 2000, event_day = 50;
};
void put_dates(Fx& f, const Dates& d) {
    f.today(d.today_year, d.today_day, d.today_extra);
    f.event(d.event_year, d.event_day);
}
// Every date pair the test separates: the year (unsigned halfword) first, the day (signed halfword) when equal.
std::vector<Dates> date_grid() {
    std::vector<Dates> grid;
    const std::pair<u32, u32> years[] = {{2001, 2001}, {2002, 2001}, {2000, 2001}, {0x8000, 0x7fff}, {0x7fff, 0x8000}, {0xffff, 0}, {0, 0xffff}};
    for (const auto& [event_year, today_year] : years) {
        if (event_year != today_year) grid.push_back({today_year, 100, 0x42, event_year, 100});
    }
    const std::pair<u32, u32> days[] = {{100, 100}, {101, 100}, {99, 100}, {0x8000, 0x7fff}, {0x7fff, 0x8000}, {0xffff, 0}, {0, 0xffff},
                                        {0xfffa, 0xfffb}, {0xfffb, 0xfffa}, {0x8000, 0x8000}};
    for (const auto& [event_day, today_day] : days) grid.push_back({2001, today_day, 0x42, 2001, event_day});
    return grid;
}
// One person's name records: field +0x20 of each of the three.
void person_names(Fx& f, u32 person, unsigned first_name, u32 id) {
    f.w4(person, id);
    for (unsigned k = 0; k < 3; ++k) {
        f.w4(person + 0x28 + 4 * k, at::name(first_name + k));
        f.w4(at::name(first_name + k) + 0x20, 0x1000 * (first_name + k + 1) + id);
    }
}

// ---- 0x101b2a30 ----
struct Outcome {
    std::string label;
    bool club = true, manager = true, owner = true, staff = true;
    u32 flag = 1;
    std::int16_t rating = 1000;
    unsigned under_a = 0, under_b = 0, under_c = 0;
    u32 reputation = 0x1000;
    bool region = true, league = true;
    u32 league_index = 3, home = 3;
    u32 manager_id = 100, people_count = 1000;
    u32 staff_level = 5;
    std::vector<u32> draws;
    u32 draw_base = 0;
    unsigned available = 200;
    Dates dates;
    bool real_desk = false;
};

Case outcome_case(const Scenario& sc, const Outcome& o) {
    Fx f(sc, outcome_entry, "leaves outcome " + o.label);
    object_table(f);
    f.regs({{4, o.club ? at::club(1) : 0}, {5, o.flag}});
    const u32 club = at::club(1);
    f.w4(club, 1);
    f.w4(club + 0x90, o.manager ? at::manager : 0);
    f.w4(club + 0x80, o.owner ? at::owner : 0);
    f.w2(club + 0x1ec, o.reputation);
    f.w4(club + 0x2c, o.region ? 0x60001234u : 0);
    f.w4(club + 0x30, o.league ? at::league_cell : 0);
    f.w4(at::league_cell, o.league_index);
    f.w4(f.cell(-0x7a0c), o.home);
    f.w4(f.cell(-0x7be4), o.people_count);
    person_names(f, at::manager, 0, o.manager_id);
    person_names(f, at::owner, 3, 0x77);
    f.w4(at::manager + 0x1c, o.staff ? at::staff : 0);
    f.w1(at::staff + 0x3b, 0x41);
    const u32 row = at::row(1);
    f.w2(row + 6, std::uint16_t(o.rating));
    const auto counter = [&](bool under) { return std::uint16_t(std::int32_t(o.rating) - (under ? 0x1f5 : 0x1f4)); };
    f.w2(row + 8, counter(o.under_a));
    f.w2(row + 0xa, counter(o.under_b));
    f.w2(row + 0xc, counter(o.under_c));
    f.draws(o.draws, o.draw_base, o.available);
    f.answer(routine::staff_level, o.staff_level);
    put_dates(f, o.dates);
    if (!o.real_desk) {
        f.answer(routine::desk_big, 0);
        f.answer(routine::desk_club, 0);
        f.answer(routine::desk_league, 0);
    }
    return f.done();
}

void outcome_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](Outcome o) {
        o.label += " #" + std::to_string(n++);
        cases.push_back(outcome_case(sc, o));
    };
    const auto label = [](const char* what, std::int64_t a = 0, std::int64_t b = 0) {
        return std::string(what) + " " + std::to_string(a) + "/" + std::to_string(b);
    };
    add({.label = "no club", .club = false});
    add({.label = "no manager", .manager = false});
    for (const auto& d : date_grid()) add({.label = label("date", d.event_year * 65536 + d.event_day, d.today_year * 65536 + d.today_day), .dates = d});
    add({.label = "no owner", .owner = false});
    add({.label = "no owner, no staff", .owner = false, .staff = false});
    // the three counters, each under its cut or not, with every residue the draws can give
    Rng rng{0x1e5f00d5ULL};
    for (unsigned mask = 0; mask < 8; ++mask)
        for (unsigned k = 0; k < 10; ++k) {
            std::vector<u32> draws;
            for (unsigned j = 0; j < 6; ++j) draws.push_back(rng.pick({0u, 3u, 6u, 1u, 2u, 4u, 5u, 15u, 10u, 25u}));
            add({.label = label("counters", mask, k), .under_a = mask & 1, .under_b = mask >> 1 & 1, .under_c = mask >> 2 & 1, .draws = draws});
        }
    // exact paths: A with a multiple of 3, then B, then C with a multiple of 3 and each residue of the fifth
    for (const bool a : {false, true})
        for (const bool b : {false, true})
            for (const bool c : {false, true})
                for (const u32 d1 : {3u, 4u})
                    for (const u32 d2 : {3u, 4u})
                        for (const u32 d3 : {3u, 4u})
                            for (const u32 d4 : {5u, 6u})
                                add({.label = label("paths", a * 4 + b * 2 + c, d1 * 1000 + d2 * 100 + d3 * 10 + d4), .under_a = a,
                                     .under_b = b, .under_c = c, .draws = {d1, d2, d3, d4, 7, 8}});
    // the cuts of each counter: rating less 500 is not under, 501 is (halfwords, with the wrap of the extremes)
    for (const std::int16_t rating : {std::int16_t(1000), std::int16_t(0x7fff), std::int16_t(-0x8000), std::int16_t(-1), std::int16_t(0), std::int16_t(499), std::int16_t(500), std::int16_t(501)})
        for (unsigned mask = 0; mask < 8; ++mask)
            add({.label = label("rating", rating, mask), .rating = rating, .under_a = mask & 1, .under_b = mask >> 1 & 1, .under_c = mask >> 2 & 1,
                 .draws = {3, 3, 3, 0, 0, 0}});
    // the flag byte
    for (const u32 flag : {0u, 1u, 0x7fu, 0x80u, 0xffu, 0x100u, 0x1ffu, 0xffffff80u})
        add({.label = label("flag", flag), .flag = flag});
    // the digit: a draw modulo 10, and the staff level above 10 making it 1
    for (const u32 draw : {0u, 7u, 10u, 19u, 0xffffu})
        for (const u32 base : {0u, 0xffff0000u, 0x80000000u})
            for (const u32 level : {0u, 5u, 10u, 11u, 0x80u, 0xffu, 0x10bu, 0x7fu, 0x100u})
                add({.label = label("digit", draw, level), .staff_level = level, .draws = {1, 1, 1, 1, draw}, .draw_base = base});
    // the desk by the manager's id against the people count less 16, then by the reputation, then by the league
    for (const u32 count : {1000u, 16u, 15u, 0u, 0x80000000u, 0x7fffffffu})
        for (const u32 id : {1000u - 17, 1000u - 16, 1000u - 15, 0u, 0x7fffffffu, 0x80000000u, 0xfffffff0u}) {
            Outcome o{.label = label("desk id", id, count), .manager_id = id, .people_count = count};
            add(o);
        }
    for (const u32 reputation : {0x1388u, 0x1389u, 0x1387u, 0x8000u, 0x7fffu, 0u, 0xffffu, 0x11389u})
        add({.label = label("reputation", reputation), .reputation = reputation});
    for (const bool league : {false, true})
        for (const u32 index : {3u, 4u, 0u, 0x80000000u})
            for (const u32 home : {3u, 0u, 0x80000000u, 0xffffffffu})
                add({.label = label("league", index, home), .league = league, .league_index = index, .home = home});
    add({.label = "no region", .region = false});
    // the stamp: today's date at the end
    for (const u32 year : {2001u, 0u, 0xffffu})
        for (const u32 day : {100u, 0xfff0u, 0x7fffu})
            for (const u32 extra : {0u, 0x42u, 0xffu})
                add({.label = label("stamp", year, day), .dates = {year, day, extra, year == 0xffff ? 0xfffeu : year - 1, 5}});
    // the table wraps at each of the draw sites (A, B, C, the fifth, the digit)
    for (const unsigned available : {0u, 1u, 2u, 3u, 4u})
        for (const unsigned mask : {7u, 6u, 4u, 0u})
            add({.label = label("wrap", available, mask), .under_a = mask & 1, .under_b = mask >> 1 & 1, .under_c = mask >> 2 & 1,
                 .draws = {1, 3, 3, 5, 5, 5}, .available = available});
    // the news desk for real (the three desks), with posted news
    for (const u32 id : {50u, 995u})
        for (const u32 reputation : {0x1000u, 0x2000u})
            add({.label = label("real desk", id, reputation), .reputation = reputation, .manager_id = id, .draws = {1, 1, 1, 1, 1, 1}, .real_desk = true});
}

// ---- 0x101b1720 ----
struct Reach {
    std::string label;
    bool person = true, club_of_person = true;
    std::vector<u32> draws;
    u32 draw_base = 0;
    unsigned available = 200;
    Dates dates;
    u32 status = 0x04, count_word = 77, shortlist = 1, found = 3;
    std::vector<u32> list = {11, 22, 33, 44};
    bool real_desk = false;
};

Case reach_case(const Scenario& sc, const Reach& r) {
    Fx f(sc, reach_entry, "leaves reach " + r.label);
    const u32 count_at = at::base + 0x6500;
    f.regs({{4, r.person ? at::person : 0}, {5, count_at}});
    f.w4(count_at, r.count_word);
    person_names(f, at::person, 0, 0x55);
    f.w4(at::person + 0x24, r.club_of_person ? at::club(1) : 0);
    f.w4(at::club(1), 1);
    f.w1(at::person + 0x62, r.status);
    f.w4(f.cell(-0x7b40), r.shortlist ? at::people_list + 0x800 : 0);
    f.draws(r.draws, r.draw_base, r.available);
    put_dates(f, r.dates);
    f.answer(routine::news_for_person, r.found);
    std::vector<Write> words;
    const u32 frame = f.frame(0x1c0);
    for (unsigned k = 0; k < r.list.size(); ++k) words.push_back({4, frame + 0x40 + 4 * k, r.list[k]});
    f.item.pokes.push_back({routine::news_for_person, words});
    if (!r.real_desk) f.answer(routine::file_news, 0);
    return f.done();
}

void reach_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](Reach r) {
        r.label += " #" + std::to_string(n++);
        cases.push_back(reach_case(sc, r));
    };
    const auto label = [](const char* what, std::int64_t a = 0, std::int64_t b = 0) {
        return std::string(what) + " " + std::to_string(a) + "/" + std::to_string(b);
    };
    add({.label = "no person", .person = false});
    add({.label = "person without a club", .club_of_person = false});
    // the first draw modulo 4 (zero ends it), also negative through the base
    for (const u32 draw : {0u, 1u, 2u, 3u, 4u, 5u, 7u, 8u, 0xffffu})
        for (const u32 base : {0u, 0xffff0000u, 0x80000000u, 0xfffffffcu, 0xfffffffdu, 0xfffffffeu, 0xffffffffu})
            add({.label = label("first draw", draw, base), .draws = {draw, 1}, .draw_base = base});
    for (const auto& d : date_grid()) add({.label = label("date", d.event_year * 65536 + d.event_day, d.today_year * 65536 + d.today_day), .draws = {1, 2}, .dates = d});
    // the second draw modulo 4 as a halfword, the status byte (sign-extended), the count word
    for (const u32 draw : {0u, 1u, 2u, 3u, 5u, 6u, 7u, 0xffffu})
        for (const u32 base : {0u, 0xffff0000u, 0x80000000u})
            add({.label = label("second draw", draw, base), .draws = {1, draw}, .draw_base = base});
    for (const u32 status : {0u, 4u, 0x7fu, 0x80u, 0xffu, 0x1ffu})
        add({.label = label("status", status), .draws = {1, 1}, .status = status});
    for (const u32 word : {0u, 1u, 0x7fffffffu, 0x80000000u, 0xffffffffu})
        add({.label = label("count word", word), .draws = {1, 1}, .count_word = word});
    // the people the news reaches: none (no shortlist), the count as a signed byte, 0..30 words
    add({.label = "no shortlist", .draws = {1, 1}, .shortlist = 0});
    for (const u32 found : {0u, 1u, 2u, 3u, 4u, 30u, 0x7fu, 0x80u, 0xffu, 0x100u, 0x101u, 0xffffff00u})
        add({.label = label("found", found), .draws = {1, 1}, .found = found, .list = {11, 22, 33, 44, 55, 66, 77, 88, 99, 100, 111, 122, 133, 144, 155, 166, 177, 188, 199, 200, 211, 222, 233, 244, 255, 266, 277, 288, 299, 300}});
    for (const unsigned available : {0u, 1u})
        for (const u32 draw : {1u, 5u})
            add({.label = label("wrap", available, draw), .draws = {draw, draw}, .available = available});
    // the news desk for real, over real people: the club of a person, the desk's list
    const auto people = sc.people();
    unsigned done = 0;
    for (unsigned k = 0; k < people && done < 24; ++k) {
        const auto person = sc.person(k);
        if (!sc.r32(person + 0x24) || !sc.r32(person + 0x28) || !sc.r32(person + 0x2c) || !sc.r32(person + 0x30)) continue;
        Case item{.entry = reach_entry, .registers = {{4, person}, {5, at::base + 0x6500}}, .label = "leaves reach real person " + std::to_string(k)};
        item.memory.push_back({4, at::base + 0x6500, 5 + done});
        item.memory.push_back({2, sc.toc(-0x7a9c) + 2, 1999});
        item.memory.push_back({4, sc.toc(-0x7b84), sc.toc(-0x7b8c) + 2 * (done % 3 == 0 ? 0 : 1)});
        cases.push_back(std::move(item));
        ++done;
    }
}

// ---- 0x101b7830 and 0x101b8e80 ----
struct Tenure {
    std::string label;
    bool manager = true;
    u32 day = 50, year = 2000;
    Dates dates;
    bool real_desk = false;
};

Case tenure_case(const Scenario& sc, const Tenure& t, bool names) {
    Fx f(sc, names ? names_entry : tenure_entry, std::string(names ? "leaves names " : "leaves tenure ") + t.label);
    const u32 club = at::club(1);
    f.regs({{4, club}});
    f.w4(club, 1);
    f.w4(club + 0x90, t.manager ? at::manager : 0);
    person_names(f, at::manager, 0, 0x66);
    f.w2(at::manager + 0x4c, t.day);
    f.w2(at::manager + 0x4e, t.year);
    put_dates(f, t.dates);
    if (!t.real_desk) f.answer(routine::file_news_more, 0);
    return f.done();
}

void tenure_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](Tenure t, bool names) {
        t.label += " #" + std::to_string(n++);
        cases.push_back(tenure_case(sc, t, names));
    };
    const auto label = [](const char* what, std::int64_t a = 0, std::int64_t b = 0) {
        return std::string(what) + " " + std::to_string(a) + "/" + std::to_string(b);
    };
    for (const bool names : {false, true}) {
        for (const auto& d : date_grid()) add({.label = label("date", d.event_year * 65536 + d.event_day, d.today_year * 65536 + d.today_day), .dates = d}, names);
        add({.label = "real desk", .real_desk = true}, names);
        add({.label = "real desk, event date", .dates = {2001, 100, 0x42, 2001, 99}, .real_desk = true}, names);
    }
    // the days since the manager's date: 365 to the year, halfwords with their signs
    for (const u32 today_year : {2001u, 0u, 0xffffu, 0x8000u})
        for (const u32 today_day : {100u, 0xfffbu, 0x7fffu, 0x8000u, 0u})
            for (const u32 year : {2000u, 2001u, 0xffffu, 0u, 0x8000u, 0x7fffu})
                for (const u32 day : {50u, 100u, 0xffffu, 0x8000u, 0x7fffu, 0u})
                    add({.label = label("days", year * 65536 + day, today_year * 65536 + today_day), .day = day, .year = year,
                         .dates = {today_year, today_day, 0x42, 1999, 5}}, false);
    add({.label = "no manager", .manager = false}, false);
    add({.label = "no manager (the original reads through the null pointer)", .manager = false}, true);
    add({.label = "no manager, other date", .manager = false, .dates = {2002, 200, 0, 2001, 3}}, false);
}

// ======================================================================================================
// 0x101b0020: a club with a manager, no flag, a low count and a negative employer counter
// ======================================================================================================
struct Red {
    std::string label;
    bool club = true;
    u32 manager_flag = 1, club_flag = 0;
    std::int16_t count = 100;
    bool employer = true;
    u32 high = 0xffffffff, low = 5;
    unsigned club_id = 2;
};

Case red_case(const Scenario& sc, const Red& r) {
    Fx f(sc, red_entry, "leaves red " + r.label);
    object_table(f);
    f.regs({{4, r.club ? at::club(1) : 0}});
    f.w4(at::club(1), r.club_id);
    f.w2(at::row(r.club_id) + 8, std::uint16_t(r.count));
    f.w4(at::employer, r.high);
    f.w4(at::employer + 4, r.low);
    f.answer(routine::manager_flag, r.manager_flag);
    f.answer(routine::club_flag, r.club_flag);
    f.answer(routine::employer_record, r.employer ? at::employer : 0);
    return f.done();
}

void red_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](Red r) {
        r.label += " #" + std::to_string(n++);
        cases.push_back(red_case(sc, r));
    };
    const auto label = [](const char* what, std::int64_t a = 0, std::int64_t b = 0) {
        return std::string(what) + " " + std::to_string(a) + "/" + std::to_string(b);
    };
    add({.label = "plain"});
    add({.label = "no club", .club = false});
    for (const u32 answer : {0u, 1u, 0x100u, 0x80u, 0xffu, 0xffffff00u, 0x101u}) {
        add({.label = label("manager flag", answer), .manager_flag = answer});
        add({.label = label("club flag", answer), .club_flag = answer});
    }
    for (const std::int16_t count : {std::int16_t(2999), std::int16_t(3000), std::int16_t(3001), std::int16_t(-1), std::int16_t(0), std::int16_t(-0x8000), std::int16_t(0x7fff), std::int16_t(0xbb8 - 0x10000 + 0x10000)})
        add({.label = label("count", count), .count = count});
    add({.label = "no employer", .employer = false});
    constexpr u32 words[][2] = {{0xffffffff, 5}, {0, 0}, {0, 0xffffffff}, {0x80000000, 0}, {0x7fffffff, 0xffffffff}, {1, 0}, {0xffffffff, 0},
                                {0xffffffff, 0xffffffff}, {0x80000000, 0x80000000}, {0xfffffffe, 7}, {0, 1}, {0, 0x80000000}};
    for (const auto& w : words) add({.label = label("counter", w[0], w[1]), .high = w[0], .low = w[1]});
    for (const unsigned id : {0u, 1u, 5u, 7u}) add({.label = label("club id", id), .club_id = id});
    // the career's own clubs and employers, nothing answered
    for (unsigned k = 0; k < 60; ++k)
        cases.push_back({.entry = red_entry, .registers = {{3, sc.global(-0x79f0)}, {4, sc.club(k)}}, .label = "leaves red real club " + std::to_string(k)});
}

// ======================================================================================================
// 0x101b0f30, the text pickers 0x101bb900 / 0x101bdf00 and the stubs
// ======================================================================================================
void small_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    // the row setter: the low halfword of r5 into four fields of the club's row, the club id from a word
    for (const u32 value : {0u, 1u, 0x1234u, 0x8000u, 0xffffu, 0x12345678u, 0xffff8000u, 0x7fffffffu})
        for (const u32 id : {0u, 1u, 5u, 7u}) {
            Fx f(sc, ratings_entry, "leaves ratings " + std::to_string(n++));
            object_table(f);
            f.regs({{4, at::club(1)}, {5, value}});
            f.w4(at::club(1), id);
            f.w2(at::row(id) + 6, 0x1111);
            f.w2(at::row(id) + 8, 0x2222);
            f.w2(at::row(id) + 0xa, 0x3333);
            f.w2(at::row(id) + 0xc, 0x4444);
            f.w2(at::row(id) + 4, 0x5555);
            f.w2(at::row(id) + 0xe, 0x6666);
            cases.push_back(f.done());
        }
    for (const unsigned k : {0u, 3u, 40u}) {
        Case item{.entry = ratings_entry, .registers = {{3, sc.global(-0x79f0)}, {4, sc.club(k)}, {5, 0xbeef}}, .label = "leaves ratings real club " + std::to_string(k)};
        cases.push_back(std::move(item));
    }
    // the texts: the kind byte (sign-extended), the buffer pointer, the halfword limit
    const auto texts = [&](u32 entry, const char* what) {
        for (const u32 kind : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 0x7fu, 0x80u, 0xffu, 0x101u, 0x181u, 0x106u, 0xffffff04u, 0x1000002u, 0x8u, 0xeu})
            for (const u32 out : {at::text, 0u})
                for (const u32 limit : {0xfu, 0x10u, 0x7fffu, 0xeu, 0u, 0x8000u, 0xffffu, 0x1000eu, 0x1000fu, 0xffff800fu}) {
                    if (!out && limit != 0xf && kind != 3) continue;
                    if (limit != 0xf && kind > 7 && kind != 0x101) continue;
                    Case item{.entry = entry, .registers = {{4, kind}, {5, out}, {6, limit}, {7, 0x55}, {8, 0x66}, {9, 0x77}, {10, 0x88}},
                              .label = std::string("leaves ") + what + " " + std::to_string(n++)};
                    cases.push_back(std::move(item));
                }
    };
    texts(request_text_entry, "request text");
    texts(pair_text_entry, "pair text");
    // the stubs: whatever r3 held, they answer 0
    for (const u32 entry : {0x101b6ff0u, 0x101b75c0u, 0x101b8af0u})
        for (const u32 r3 : {0u, 1u, 0xdeadbeefu})
            cases.push_back({.entry = entry, .registers = {{3, r3}, {4, 5}}, .label = "leaves stub " + std::to_string(n++)});
}
}  // namespace

MANAGER_MANAGER_CASES("leaves") {
    if (scenario.match) return;
    reason_cases(scenario, cases);
    reason_real(scenario, cases);
    outcome_cases(scenario, cases);
    reach_cases(scenario, cases);
    tenure_cases(scenario, cases);
    red_cases(scenario, cases);
    small_cases(scenario, cases);
}
}  // namespace cm::aot::manager_manager_checks
