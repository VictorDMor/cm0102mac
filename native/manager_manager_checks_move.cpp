// MANAGER_MANAGER.CPP checker cases for the move block (manager_manager_move.hpp): 0x101b5b20, 0x101b7000,
// 0x101b75d0, 0x1019dd00, 0x101b0100, 0x101bde70, 0x101b7bc0, 0x101b83f0 and 0x101b8b00.
//
// The big routines run on scratch worlds: an object with a row table, three clubs, a list of people, a league with
// its link and rules records, all in the scratch area, so every value a test reads is chosen. The module's draw
// table is redirected to a scratch array the case fills (a draw is the halfword after the cursor plus the base
// cell, so a case picks each draw's residues). The routines of other units are answered where a case needs to
// choose their result (the club's flag, the days between two dates, the rules records, the league's virtual
// methods through the glue, the deals) and run for real in the "real" families on the career's own object, clubs
// and people (the news desk and the news record's routines always run). The glue saves the caller's TOC in the
// frame (+0x14) and the caller reloads it; an answered glue saves nothing, so the case pokes it.
#include "manager_manager_checks.hpp"
#include "guest_abi.hpp"
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace cm::aot::manager_manager_checks {
namespace {
using u32 = std::uint32_t;
constexpr u32 retire = 0x101b5b20, row_news = 0x101b7000, flags_news = 0x101b75d0, renew = 0x1019dd00, hire = 0x101b0100,
              claimed = 0x101bde70, vacancy = 0x101b7bc0, category = 0x101b83f0, category_news = 0x101b8b00;
namespace routine {
constexpr u32 flag = 0x100c7d00, days = 0x10718130, club_test = 0x100ce250, region_table = 0x102b7450, rule_set = 0x104b7e30,
              results = 0x10459b50, employer = 0x10103510, relation = 0x100f55b0, figure = 0x100f5770, glue = 0x10781320,
              append = 0x10738d10, watch = 0x1010a000, redraw = 0x1077b770, desk = 0x102cc030, desk_flags = 0x102cc140,
              clash = 0x1014c2e0, review = 0x101a8ad0, deals = 0x10382890, deal = 0x10082f20, release = 0x1037f7d0,
              hire_a = 0x1030f950, hire_b = 0x103d2860, plan = 0x101aaa90, notice = 0x10084a80, desk_person = 0x102cda60,
              side_news = 0x10308350, club_news = 0x10365590, message_send = 0x102cc8e0, message_post = 0x102cc400, bad_run = 0x100d3c40,
              tactics_a = 0x103e9ac0, tactics_b = 0x1036ec30, vacancy_desk = 0x102cbc10;
}

// ---- the scratch layout of the block ----
namespace at {
constexpr u32 base = scratch_base + 0x80000;
constexpr u32 object = base + 0x000, table = base + 0x100,   // rows of 0x4c bytes, club ids 0..7
    clubs = base + 0x1000,                                   // 0x248 bytes each, four clubs
    persons = base + 0x2000,                                 // 24 persons of 0x70 bytes
    staffs = base + 0x3800,                                  // 24 staff records of 0x80 bytes
    regions = base + 0x4800,                                 // four regions of 0x180 bytes
    links = base + 0x5400,                                   // four league links of 0x40 bytes
    leagues = base + 0x5600,                                 // two league objects of 0x100 bytes
    vtable = base + 0x5900, league_table = base + 0x5a00,   // 16 league slots
    rules = base + 0x5c00, rules_b = base + 0x5d00, deal = base + 0x5e00, posts = base + 0x6000,
    competitions = base + 0x6200,                            // 0x6c each
    list = base + 0x6800,
    draws = base + 0x8000;
constexpr u32 club(unsigned n) { return clubs + 0x248 * n; }
constexpr u32 row(unsigned id) { return table + 0x4c * id; }
constexpr u32 person(unsigned n) { return persons + 0x70 * n; }
constexpr u32 staff(unsigned n) { return staffs + 0x80 * n; }
constexpr u32 region(unsigned n) { return regions + 0x180 * n; }
constexpr u32 link(unsigned n) { return links + 0x40 * n; }
constexpr u32 league(unsigned n) { return leagues + 0x100 * n; }
}

struct Rng {
    std::uint64_t state;
    u32 next() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return u32(state >> 33);
    }
    u32 below(u32 n) { return next() % n; }
    bool chance(unsigned percent) { return below(100) < percent; }
    template <class T> T pick(std::initializer_list<T> values) { return *(values.begin() + below(unsigned(values.size()))); }
};

constexpr std::uint64_t one = 0x3ff0000000000000ULL;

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

std::string label(const char* what, std::int64_t a = 0, std::int64_t b = 0) {
    return std::string(what) + " " + std::to_string(a) + "/" + std::to_string(b);
}

// ======================================================================================================
// The three news writers and the region test
// ======================================================================================================
void news_cases(const Scenario& sc, std::vector<Case>& cases) {
    const auto object = sc.global(-0x79f0);
    unsigned n = 0;
    const auto name = [&](const char* what) { return std::string("move ") + what + " " + std::to_string(n++); };
    // 0x101b7000: the flags as a signed halfword, the level as it comes
    for (const u32 flags : {0u, 1u, 0x7fffu, 0x8000u, 0xffffu, 0x18000u, 0xffff8000u, 0x12345u})
        for (const u32 level : {0u, 1u, 0xffffffffu, 8u, 0x80000000u})
            for (const unsigned k : {5u, 9u}) {
                Fx f(sc, row_news, name("row news"));
                f.regs({{3, object}, {4, sc.club(k)}, {5, flags}, {6, level}});
                cases.push_back(f.done());
            }
    // the event date against today's, for 0x101b75d0 and 0x101b8b00
    const u32 years[] = {2000, 2001, 2002, 0, 0xffff, 0x8000};
    const u32 days[] = {99, 100, 101, 0, 0x7fff, 0x8000, 0x8001, 0xffff, 0x16c, 365};
    for (const auto entry : {flags_news, category_news})
        for (const auto year : years)
            for (const auto day : days) {
                Fx f(sc, entry, name("event date"));
                f.today(2001, 100);
                f.event(year, day);
                if (entry == flags_news) f.regs({{3, object}, {4, sc.club(6)}, {5, 0x8010}});
                else f.regs({{3, object}, {4, sc.competition(2)}, {5, sc.club(6)}, {6, 0xfe}});
                cases.push_back(f.done());
            }
    // the flags and steps as halfwords and signed bytes
    for (const u32 flags : {0u, 0x10u, 0x7fffu, 0x8000u, 0xffffu, 0x1ffffu, 0xffff8010u})
        for (const unsigned k : {2u, 8u}) {
            Fx f(sc, flags_news, name("flags news"));
            f.today(2001, 100);
            f.event(2000, 1);
            f.regs({{3, object}, {4, sc.club(k)}, {5, flags}});
            cases.push_back(f.done());
        }
    for (const u32 step : {0u, 1u, 0x7fu, 0x80u, 0xffu, 0x100u, 0x1ffu, 0xfffffffdu, 3u, 0xfffffffeu})
        for (const unsigned k : {2u, 8u}) {
            Fx f(sc, category_news, name("category news"));
            f.today(2001, 100);
            f.event(2000, 1);
            f.regs({{3, object}, {4, sc.competition(k)}, {5, sc.club(k + 1)}, {6, step}});
            cases.push_back(f.done());
        }
}

// 0x101bde70: the last 16 people against a region.
void claimed_cases(const Scenario& sc, std::vector<Case>& cases) {
    const u32 count = sc.people();
    const u32 table = sc.global(-0x7be0);
    unsigned n = 0;
    const auto person = [&](int k) { return table + u32(int(count) + k) * 0x70; };
    struct Scene {
        int slot = -1;            // which of the last 16 (0..15 from count-16) holds the match, -1 none
        bool flag = true, excluded = false, club = true, link = true, same_region = true;
        u32 region = 0x61000, other = 0x61100;
        int decoy_slot = -1;      // a person before the 16 that would match
    };
    const auto make = [&](const Scene& s, u32 region_arg) {
        Fx f(sc, claimed, "move claimed " + std::to_string(n++));
        const u32 club = at::club(0), link = at::link(0);
        f.w4(club + 0x30, s.link ? link : 0);
        f.w4(link + 8, s.same_region ? s.region : s.other);
        for (int k = -16; k < 0; ++k) {
            f.w1(person(k) + 0x6b, 0);
            f.w4(person(k) + 0x24, 0);
        }
        u32 exclude = 0;
        if (s.slot >= 0) {
            const auto p = person(s.slot - 16);
            f.w1(p + 0x6b, s.flag ? 1 : 0);
            f.w4(p + 0x24, s.club ? club : 0);
            if (s.excluded) exclude = p;
        }
        if (s.decoy_slot >= 0) {
            const auto p = person(s.decoy_slot - 17);
            f.w1(p + 0x6b, 1);
            f.w4(p + 0x24, club);
        }
        f.regs({{3, sc.global(-0x79f0)}, {4, region_arg}, {5, exclude}});
        return f;
    };
    cases.push_back(make({}, 0).done());
    cases.push_back(make({.slot = 3}, 0).done());
    cases.push_back(make({}, 0x61000).done());
    for (int slot = 0; slot < 16; ++slot) cases.push_back(make({.slot = slot}, 0x61000).done());
    for (const int slot : {0, 7, 15}) {
        cases.push_back(make({.slot = slot, .flag = false}, 0x61000).done());
        cases.push_back(make({.slot = slot, .excluded = true}, 0x61000).done());
        cases.push_back(make({.slot = slot, .club = false}, 0x61000).done());
        cases.push_back(make({.slot = slot, .link = false}, 0x61000).done());
        cases.push_back(make({.slot = slot, .same_region = false}, 0x61000).done());
        cases.push_back(make({.slot = slot, .decoy_slot = 0}, 0x61000).done());
    }
    cases.push_back(make({.decoy_slot = 0}, 0x61000).done());
    // the flag byte tested signed: 0x80 counts, 0x100 (low byte 0) does not
    for (const u32 v : {0x80u, 0xffu, 0x7fu, 2u}) {
        auto f = make({.slot = 5}, 0x61000);
        f.w1(person(5 - 16) + 0x6b, v);
        cases.push_back(f.done());
    }
    // the exclusion is by address: a different person is still counted
    {
        auto f = make({.slot = 5}, 0x61000);
        f.item.registers.back() = {5, person(6 - 16)};
        cases.push_back(f.done());
    }
    // the region is compared as a word
    for (const u32 other : {0x61001u, 0x161000u, 0x61000u + 0x80000000u}) {
        auto f = make({.slot = 5, .same_region = false, .other = other}, 0x61000);
        cases.push_back(f.done());
    }
}
}


// ======================================================================================================
// The scratch world: object, row table, clubs, people, a league with its link, region and rules records
// ======================================================================================================
void world(Fx& f) {
    f.w4(f.cell(-0x7be8), at::clubs);
    f.w4(f.cell(-0x7b5c), at::league_table);
    f.w4(f.cell(-0x7be0), at::persons);
    f.w4(f.cell(-0x7be4), 24);
    f.w4(f.cell(-0x7bbc), at::competitions);
    f.w4(f.cell(-0x7650), 4);
    f.w4(f.cell(-0x7a2c), 0);
    f.w4(at::object, at::table);
    f.w4(at::object + 4, at::list);
    for (unsigned k = 0; k < 4; ++k) f.w4(at::club(k), k);
    for (unsigned p = 0; p < 24; ++p) f.w4(at::person(p), p);
    f.w4(at::league_table + 4, at::league(0));
    f.w4(at::league_table + 8, at::league(1));
    f.w4(at::league(0), at::vtable);
    f.w4(at::league(1), at::vtable);
    f.w4(at::link(0), 1);
    f.w4(at::link(1), 2);
    f.w4(at::link(2), 5);
    f.answer(routine::append, 0);
    f.answer(routine::desk, 0);
    f.answer(routine::desk_flags, 0);
}
// The glue saves the caller's TOC in the frame (+0x14); an answered glue saves nothing.
void glue_answer(Fx& f, u32 frame_size, u32 value) {  // frame_size: from the checker's stack pointer to the caller of the glue
    f.answer(routine::glue, value);
    f.item.pokes.push_back({routine::glue, {{4, f.frame(frame_size) + 0x14, 0x108bba90}}});
}

struct Retire {
    std::string label;
    unsigned club = 1;
    u32 announce = 1, flag = 0, b2 = 0, ce250 = 0, glue = 0, standing = 0x60007000, relation = 0x7f, figure = 0;
    u32 days = 0x200;
    int manager = 1;       // 0 none, 1 with a staff record, 2 without
    int helper = 0;        // club+0x80: 0 none, 1 without a staff record, 2 with
    u32 skill = 5;
    std::int16_t rating6 = 0x2000, reputation = 0x1000;
    std::vector<u32> draws;
    u32 draw_base = 0;
    unsigned available = 200;
    u32 redraw = 7;
    int entry = 0;         // the region table's answer: 0 none, 1 league present, 2 empty slot
    int rules = 1;         // 0 none
    u32 base = 10, step = 2, low = 0, high = 0;
    std::int32_t round = -1, round_cell = 0;
    int link = 1;          // club+0x30: 0 none, 1 league present, 2 empty slot
    int rival = 0;         // club+0x34: 0 none, 1 differs, 2 same
    std::int16_t rating_a = 5, rating_b = 5;
    int region = 1;
    u32 region_flags = 1, tier = 3, tier_cell = 4;
    std::int16_t size = 100;
    u32 league_low = 0, league_high = 0, margin = 0;
    u32 b38 = 0, b39 = 0;
    int watch = 0;
    u32 mgr_b = 0x1000, mgr_c = 0x1000, mgr_level = 5, mgr_id = 20, count = 24;
    std::uint64_t row38 = one;
    u32 mgr_a = 0x1000;
    int home = 0;          // the manager's home region: 0 the club's, 1 another
    std::uint64_t slots = 0;  // the club's applicant slots set: bit n
};

void retire_scene(Fx& f, const Retire& s, u32 depth = 0) {
    world(f);
    const u32 club = at::club(s.club), row = at::row(s.club), manager = at::person(5), helper = at::person(6);
    f.regs({{3, at::object}, {4, club}, {5, s.announce}});
    f.w4(f.cell(-0x7be4), s.count);
    f.w1(row + 2, s.b2);
    f.w2(row + 6, s.rating6);
    f.w2(row + 0xe, 0x5555);
    f.w4(row + 0x2c, 0x1234);
    f.d(row + 0x38, s.row38);
    f.w2(club + 0x1ec, s.reputation);
    f.w4(club + 0x90, s.manager ? manager : 0);
    f.w4(manager + 0x1c, s.manager == 1 ? at::staff(5) : 0);
    f.w4(manager, s.mgr_id);
    f.w1(manager + 0x65, s.mgr_level);
    f.w2(at::staff(5) + 0x2a, s.mgr_b);
    f.w2(at::staff(5) + 0x2c, s.mgr_c);
    f.w4(club + 0x80, s.helper ? helper : 0);
    f.w4(helper + 0x1c, s.helper == 2 ? at::staff(6) : 0);
    f.w1(at::staff(6) + 0x3d, s.skill);
    f.w4(club + 0x2c, s.region ? at::region(0) : 0);
    f.w1(at::region(0) + 0x120, s.region_flags);
    f.w4(at::region(0) + 0x68, s.tier);
    f.w4(f.cell(-0x7650), s.tier_cell);
    f.w4(club + 0x30, s.link == 1 ? at::link(0) : s.link == 2 ? at::link(2) : 0);
    f.w4(club + 0x34, s.rival == 1 ? at::link(1) : s.rival == 2 ? (s.link == 1 ? at::link(0) : at::link(2)) : 0);
    f.w2(at::link(0) + 0x18, s.rating_a);
    f.w2(at::link(1) + 0x18, s.rating_b);
    f.w2(at::link(2) + 0x18, s.rating_a);
    f.w4(club + 0x14, u32(s.round));
    f.w4(f.cell(-0x7a2c), u32(s.round_cell));
    f.w4(at::competitions + 0x6c * 1, 2);
    f.w4(at::competitions + 0x6c * 0, 1);
    f.w2(at::league(0) + 0x3e, u32(s.size));
    f.w1(at::league(0) + 0xc0, s.league_low);
    f.w1(at::league(0) + 0xc1, s.league_high);
    f.w1(at::league(0) + 0xc3, s.margin);
    f.w4(at::rules_b, s.entry == 2 ? 5 : 1);
    f.w1(at::rules + 0x75, s.base);
    f.w1(at::rules + 0x76, s.step);
    f.w1(at::rules + 0x77, s.low);
    f.w1(at::rules + 0x78, s.high);
    f.w4(f.cell(-0x7ba4), s.watch ? 0x60009000 : 0);
    f.answer(routine::flag, s.flag);
    f.answer(routine::days, s.days);
    f.answer(routine::club_test, s.ce250);
    f.answer(routine::region_table, s.entry ? at::rules_b : 0);
    f.answer(routine::results, s.rules ? at::rules : 0);
    f.answer(routine::employer, s.standing);
    f.answer(routine::relation, s.relation);
    f.answer(routine::figure, s.figure);
    f.answer(routine::watch, 0);
    f.answer(routine::rule_set, 0);
    f.item.pokes.push_back({routine::rule_set, {{1, f.frame(depth + 0xc0) + 0x38, s.b38}, {1, f.frame(depth + 0xc0) + 0x39, s.b39}}});
    glue_answer(f, depth + 0xc0, s.glue);
    f.w4(manager + 0xc, s.home == 0 ? (s.region ? at::region(0) : 0) : at::region(1));
    f.w2(at::staff(5) + 0x28, s.mgr_a);
    for (unsigned n = 0; n < 50; ++n) f.w4(club + 0x98 + 4 * n, (s.slots >> n & 1) ? at::person(8 + n % 10) : 0);
    f.draws(s.draws, s.draw_base, s.available, s.redraw);
}

void retire_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](Retire s) {
        Fx f(sc, retire, "move retire " + s.label + " #" + std::to_string(n++));
        retire_scene(f, s);
        cases.push_back(f.done());
    };
    // the human club: the club test, the announcement, the region's entry and the glue's answer
    for (const u32 announce : {0u, 1u, 0x100u, 0xffu, 0x80u})
        for (const u32 ce250 : {0u, 1u, 0x100u, 0x80u})
            for (const int entry : {0, 1, 2})
                for (const u32 glue : {0u, 0x8000u, 0x12345u})
                    add({.label = label("human", announce * 10 + ce250, entry * 100 + glue), .announce = announce, .flag = 1, .b2 = 0x80,
                         .ce250 = ce250, .glue = glue, .entry = entry});
    for (const u32 flag : {1u, 0x80u, 0xffu, 0x100u, 0x101u})
        add({.label = label("flag answer", flag), .flag = flag, .days = 0x1000, .manager = 1, .rating6 = 0x100, .draws = {29, 29}});
    // the leave check: the days and the first rating at each cut, with and without the helper's staff record
    const std::int32_t day_cuts[] = {0, 1, 0x720, 0x721, 0x722, 0xe41, 0xe42, 0xe43, -1, 0x7fffffff, std::int32_t(0x80000000)};
    const std::int32_t rating_cuts[] = {0, 0xbb7, 0xbb8, 0xbb9, 0xdab, 0xdac, 0xdad, 0x1963, 0x1964, 0x7fff, -1, -0x8000};
    for (const auto days : day_cuts)
        for (const auto rating : rating_cuts)
            for (const int helper : {0, 1, 2})
                for (const u32 skill : {0u, 5u, 0xfbu})
                    add({.label = label("leave", days, rating), .days = u32(days), .helper = helper, .skill = skill, .rating6 = std::int16_t(rating),
                         .draws = {13}});
    // the draw against the skill (or 10) at both moduli
    for (const int helper : {1, 2})
        for (const u32 skill : {0u, 9u, 10u, 11u, 0x7fu, 0x80u, 0xffu, 0xfeu, 4u})
            for (const u32 draw : {0u, 1u, 9u, 10u, 11u, 19u, 20u, 29u, 30u, 31u, 0xffffu})
                for (const u32 base : {0u, 0xffff0000u, 0x80000000u})
                    for (const std::int32_t days : {0x1000, 0x800})
                        add({.label = label("leave draw", skill, draw), .days = u32(days), .helper = helper, .skill = skill, .rating6 = 0x100,
                             .draws = {draw}, .draw_base = base});
    for (const int helper : {0, 1, 2})
        for (const std::int32_t days : {0x1000, 0x800})
            for (const unsigned available : {0u, 1u}) {
                add({.label = label("leave wrap", helper, days), .days = u32(days), .helper = helper, .rating6 = 0x100, .draws = {29, 29},
                     .available = available, .redraw = available ? 7u : 0x1ffffu});
            }
    for (const int manager : {0, 2})
        add({.label = label("leave no manager", manager), .days = 0x1000, .manager = manager, .rating6 = 0x100, .draws = {29}});
    add({.label = "leave human row", .b2 = 0x80, .days = 0x1000, .rating6 = 0x100, .draws = {29}});
    // the chain of tests before the rules: the link, the region and its byte, the table's slot
    for (const int link : {0, 1, 2})
        for (const int region : {0, 1})
            for (const u32 flags : {0u, 1u, 0x80u, 0x100u, 0xffu})
                for (const int rules : {0, 1})
                    add({.label = label("chain", link, region * 1000 + flags), .rules = rules, .base = 5, .link = link, .region = region,
                         .region_flags = flags});
    // the rules: absent or without a base level (the early end), then the round branch
    for (const int rules : {0, 1})
        for (const u32 base : {0u, 1u, 2u, 99u, 100u, 101u, 0xffu})
            for (const std::int32_t round : {-2, -1, 0, 1})
                for (const std::int32_t cell : {0, 1})
                    for (const u32 announce : {0u, 1u})
                        add({.label = label("rules", base, round * 10 + cell), .announce = announce, .rules = rules, .base = base,
                             .round = round, .round_cell = cell});
    // the standing's relation and the 64-bit figure against 250 times the reputation
    for (const u32 relation : {0u, 1u, 2u, 3u, 0x7fu, 0xffu, 0xfeu, 0xfdu, 0x80u, 0x100u, 0x101u, 0x102u})
        for (const u32 base : {4u, 5u, 6u})
            for (const u32 figure : {0u, 1u, 0xffffffffu, 0x7fffffffu, 0x80000000u})
                for (const std::int16_t reputation : {std::int16_t(-1), std::int16_t(0), std::int16_t(1), std::int16_t(0x1000), std::int16_t(-0x8000), std::int16_t(0x7fff)})
                    add({.label = label("relation", relation, figure), .relation = relation, .figure = figure, .reputation = reputation, .base = base});
    // the rivals' league ratings and the days of the manager's stay move the level
    for (const int rival : {0, 1, 2})
        for (const std::int16_t a : {std::int16_t(4), std::int16_t(5), std::int16_t(6), std::int16_t(-1), std::int16_t(-0x8000), std::int16_t(0x7fff)})
            for (const std::int16_t b : {std::int16_t(5), std::int16_t(-0x8000), std::int16_t(0x7fff)})
                for (const u32 base : {1u, 2u, 3u, 5u, 6u, 10u, 11u, 12u, 40u})
                    for (const std::int32_t days : {0, 0x16c, 0x16d, 0x447, 0x448, 0x721, 0x722, 0x2000})
                        add({.label = label("rivals", rival, days), .days = u32(days), .base = base, .rival = rival, .rating_a = a, .rating_b = b});
    for (const int link : {1, 0})
        for (const std::int32_t days : {0, 0x16c, 0x16d, 0x447, 0x448, 0x721, 0x722})
            for (const u32 base : {5u, 6u, 10u, 11u})
                add({.label = label("same league", link, days), .days = u32(days), .base = base, .link = link, .rival = 0});
    // the bounds of the level: the league's size less one
    for (const std::int16_t size : {std::int16_t(-1), std::int16_t(0), std::int16_t(1), std::int16_t(2), std::int16_t(5), std::int16_t(6), std::int16_t(11), std::int16_t(12), std::int16_t(100), std::int16_t(0x7fff), std::int16_t(-0x8000)})
        for (const u32 base : {0u, 1u, 2u, 5u, 6u, 10u, 11u, 12u, 20u, 100u, 0x7fu, 0x80u, 0xffu})
            for (const u32 relation : {0x7fu, 0xffu, 1u})
                add({.label = label("size", size, base), .relation = relation, .base = base, .size = size});
    // the human row: low and high bounds of the rules and the scaled level
    for (const u32 low : {0u, 1u, 3u, 9u, 10u, 20u, 0x7fu, 0xffu})
        for (const u32 high : {0u, 1u, 4u, 12u, 15u, 0xffu})
            for (const u32 step : {0u, 1u, 3u, 0xffu})
                for (const u32 base : {2u, 10u, 40u})
                    add({.label = label("human row bounds", low, high), .b2 = 0x80, .base = base, .step = step, .low = low, .high = high});
    // the chain of the level against the league's bounds, each threshold at its cut, with the glue's answer
    for (const u32 glue : {0u, 1u, 0x100u, 0xffu})
        for (const int shape : {0, 1, 2, 3, 4, 5, 6}) {
            const std::int32_t level = 10;
            for (const std::int32_t d : {-1, 0, 1}) {
                for (const std::int32_t d2 : {-1, 0, 1}) {
                    Retire s{.label = label("flag chain", glue, shape * 10 + d), .glue = glue, .base = u32(level), .b38 = 0, .b39 = 0};
                    s.relation = 0x7f;
                    s.rival = 2;
                    s.days = 0x200;
                    s.size = 100;
                    switch (shape) {
                    case 0: s.b39 = u32(level + d); break;                                                   // the first test
                    case 1: s.b39 = u32(level - 4); s.b38 = u32(4 + d); s.tier = 3; s.tier_cell = 4; break;  // the second
                    case 2: s.b39 = u32(level - 4); s.b38 = u32(4 + d); s.tier = 3; s.tier_cell = 3; break;  // the tier equal
                    case 3: s.b39 = u32(level - 4); s.league_low = u32(level + d); break;                    // the league's low
                    case 4: s.b39 = u32(level - 4); s.league_high = u32(level + d); break;                   // the league's high
                    case 5: s.b39 = u32(level - 4); s.size = std::int16_t(2 * level + d); s.margin = u32(d2 + 3); break;
                    default: s.b39 = u32(level - 4); s.size = std::int16_t(level + 3); s.margin = u32(3 + d); break;
                    }
                    if (shape == 4) s.size = std::int16_t(2 * level - 4);
                    if (shape == 3) s.league_high = 0;
                    add(s);
                }
            }
        }
    // the helper's draws against the skill and the level
    for (const int helper : {0, 1, 2})
        for (const u32 skill : {0u, 5u, 0x7fu, 0x80u, 0xfbu})
            for (const u32 d1 : {0u, 7u, 49u, 50u, 0xffffu})
                for (const u32 d2 : {0u, 20u, 74u, 75u})
                    for (const u32 d3 : {0u, 33u, 99u, 100u}) {
                        add({.label = label("helper draws", skill, d1), .helper = helper, .skill = skill, .draws = {d1, d2, d3}, .base = 3});
                    }
    for (const u32 base : {1u, 3u, 5u, 6u, 10u})
        for (const u32 low : {0u, 1u, 2u})
            for (const u32 skill : {0u, 4u, 5u, 9u, 10u, 14u, 15u, 29u, 30u, 0x7fu, 0x80u, 0xffu})
                for (const int helper : {2})
                    add({.label = label("other rules", base, skill), .helper = helper, .skill = skill, .draws = {49, 74, 99}, .base = base, .low = low,
                         .round = 1});
    // the draws wrapping the table at the helper's sites
    for (const unsigned available : {0u, 1u, 2u, 3u})
        for (const u32 redraw : {7u, 0u, 0x1ffffu})
            add({.label = label("helper wrap", available, redraw), .helper = 2, .skill = 5, .draws = {49, 74, 99}, .available = available, .redraw = redraw, .base = 3});
    // the tail: the ratings under 0x1964, the relation byte and the manager's own ratings
    for (const std::int16_t rating : {std::int16_t(0), std::int16_t(0x1963), std::int16_t(0x1964), std::int16_t(-1), std::int16_t(0x7fff), std::int16_t(-0x8000), std::int16_t(0x100)})
        for (const u32 flag : {0u, 1u})
            for (const u32 standing : {0u, 0x60007000u})
                for (const u32 relation : {0u, 5u, 0xffu, 0x180u})
                    add({.label = label("tail", rating, flag * 100 + relation), .flag = flag, .standing = standing, .relation = relation,
                         .manager = 0, .rating6 = rating});
    const std::int16_t ratings[] = {0, 1, 0x1000, 0x2000, 0x270f, 0x2710, 0x2711, -1, 0x7fff, -0x8000, 0x1388, 0x0fff};
    for (const auto reputation : ratings)
        for (const auto b : ratings)
            for (const auto c : {std::int16_t(0), std::int16_t(0x2710), std::int16_t(0x1000), std::int16_t(-0x8000), std::int16_t(0x7fff)})
                add({.label = label("manager ratings", reputation, b), .manager = 1, .reputation = reputation, .base = 3, .mgr_b = u32(std::uint16_t(b)),
                     .mgr_c = u32(std::uint16_t(c))});
    for (const u32 level : {0u, 5u, 0x13u, 0x14u, 0x15u, 0x7fu, 0x80u, 0xffu})
        for (const u32 count : {24u, 16u, 17u, 0x7fffffffu, 0x80000000u})
            for (const u32 id : {0u, 7u, 8u, 9u, 20u, 0x7fffffffu, 0x80000000u, 0xffffffffu})
                add({.label = label("manager level", level, id), .manager = 1, .base = 3, .mgr_level = level, .mgr_id = id, .count = count});
    for (const u32 watch : {0u, 1u})
        for (const u32 flag : {0u, 1u})
            add({.label = label("watch", watch, flag), .flag = flag, .base = 3, .watch = int(watch)});
}

// A random scene: every field from its own boundary values, so most rules fire in many combinations.
Retire random_retire(Rng& r, unsigned n) {
    Retire s;
    s.label = "random";
    s.club = r.below(3);
    s.announce = r.pick<u32>({0, 1, 1, 1, 0x100, 0x80});
    s.flag = r.pick<u32>({0, 0, 0, 1, 0x100});
    s.b2 = r.pick<u32>({0, 0, 0x80, 0x7f, 0xff});
    s.ce250 = r.pick<u32>({0, 1, 0x100});
    s.glue = r.pick<u32>({0, 1, 0, 1, 0x100, 0x8000, 0x7f});
    s.standing = r.pick<u32>({0, 0x60007000, 0x60007000});
    s.relation = r.pick<u32>({0, 1, 2, 3, 0x7f, 0xff, 0xfe, 0xfd, 0x80, 0, 1, 0xff, 0xfe});
    s.figure = r.pick<u32>({0, 1, 0xffffffff, 0x7fffffff, 0x80000000});
    s.days = u32(r.pick<std::int32_t>({0, 1, 0x16c, 0x16d, 0x447, 0x448, 0x721, 0x722, 0xe41, 0xe42, 0xe43, 0x1000, -5, 0x200, 0x300}));
    s.manager = r.pick<int>({1, 1, 1, 2, 0});
    s.helper = r.pick<int>({0, 1, 2, 2, 2});
    s.skill = r.pick<u32>({0, 3, 5, 9, 10, 11, 0x7f, 0x80, 0xfb, 0xff});
    s.rating6 = std::int16_t(r.pick<std::int32_t>({0x100, 0xbb7, 0xbb8, 0xdab, 0xdac, 0x1963, 0x1964, 0x2000, -1, 0x7fff}));
    s.reputation = std::int16_t(r.pick<std::int32_t>({0, 1, -1, 0x100, 0x1000, 0x2000, 0x2710, -0x8000, 0x7fff}));
    for (unsigned k = 0; k < 4; ++k) s.draws.push_back(r.pick<u32>({0, 1, 4, 9, 10, 11, 19, 29, 30, 49, 50, 74, 75, 99, 100, 0xffff, 13, 27}));
    s.draw_base = r.pick<u32>({0, 0, 0, 0xffff0000u, 0x80000000u});
    s.available = r.pick<unsigned>({200, 200, 200, 0, 1, 2, 3});
    s.redraw = r.pick<u32>({7, 0, 0x1ffff});
    s.entry = r.pick<int>({0, 1, 1, 2});
    s.rules = r.pick<int>({1, 1, 1, 1, 0});
    s.base = r.pick<u32>({0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 12, 20, 40, 99, 100, 101, 0x80, 0xff});
    s.step = r.pick<u32>({0, 1, 3, 0xff});
    s.low = r.pick<u32>({0, 1, 2, 3, 9, 10, 20, 0xff});
    s.high = r.pick<u32>({0, 1, 4, 12, 15, 0xff});
    s.round = r.pick<std::int32_t>({-2, -1, 0, 1, 1, 1});
    s.round_cell = r.pick<std::int32_t>({0, 1});
    s.link = r.pick<int>({1, 1, 1, 2, 0});
    s.rival = r.pick<int>({0, 1, 2});
    s.rating_a = std::int16_t(r.pick<std::int32_t>({4, 5, 6, -1, 0x7fff}));
    s.rating_b = std::int16_t(r.pick<std::int32_t>({4, 5, 6, -0x8000, 0x7fff}));
    s.region = r.pick<int>({1, 1, 1, 0});
    s.region_flags = r.pick<u32>({0, 1, 1, 1, 0x80, 0x100});
    s.tier = r.pick<u32>({3, 4, 4});
    s.tier_cell = r.pick<u32>({4, 3});
    s.size = std::int16_t(r.pick<std::int32_t>({-1, 0, 1, 2, 5, 6, 11, 12, 20, 21, 22, 23, 100, 0x7fff, -0x8000}));
    s.league_low = r.pick<u32>({0, 1, 2, 5, 9, 10, 11, 0x7f, 0x80, 0xff});
    s.league_high = r.pick<u32>({0, 0, 1, 9, 10, 11, 0x80, 0xff});
    s.margin = r.pick<u32>({0, 1, 2, 3, 5, 10, 11, 0x7f, 0x80, 0xff});
    s.b38 = r.pick<u32>({0, 1, 2, 3, 4, 5, 9, 10, 0x7f, 0x80, 0xff});
    s.b39 = r.pick<u32>({0, 1, 2, 3, 4, 5, 9, 10, 0x7f, 0x80, 0xff});
    s.watch = r.below(2);
    s.mgr_b = r.pick<u32>({0, 0x1000, 0x2000, 0x2710, 0x2711, 0xffff, 0x8000});
    s.mgr_c = r.pick<u32>({0, 0x1000, 0x2000, 0x2710, 0x2711, 0xffff, 0x8000});
    s.mgr_level = r.pick<u32>({0, 5, 0x13, 0x14, 0x7f, 0x80});
    s.mgr_id = r.pick<u32>({0, 7, 8, 9, 20, 0xffffffff});
    s.count = r.pick<u32>({24, 24, 16, 0x7fffffff});
    s.row38 = r.pick<std::uint64_t>({one, 0, 0x7ff8000000000000ULL, 0x4000000000000000ULL, 0xbff0000000000000ULL, 0x8000000000000000ULL});
    s.mgr_a = r.pick<u32>({0, 0x1000, 0x2710, 0xffff, 0x8000});
    s.home = r.below(2);
    s.slots = (std::uint64_t(r.next()) << 32 | r.next()) & r.pick<std::uint64_t>({0ULL, ~0ULL, 0x5555555555555ULL, 1ULL << 49});
    s.label += " " + std::to_string(n);
    return s;
}

void retire_random(const Scenario& sc, std::vector<Case>& cases) {
    Rng r{0x7e51};
    for (unsigned n = 0; n < 6000; ++n) {
        Fx f(sc, retire, "move retire random #" + std::to_string(n));
        retire_scene(f, random_retire(r, n));
        cases.push_back(f.done());
    }
}

// ======================================================================================================
// 0x1019dd00: the club's row renewed after its manager changes
// ======================================================================================================
void renew_scene(Fx& f, Retire s, u32 extra = 0) {
    s.manager = 1;
    s.announce = 1;
    retire_scene(f, s, 0xb0 + extra);
    f.regs({{3, at::object}, {4, at::club(s.club)}});
    f.item.registers.erase(f.item.registers.begin() + 2, f.item.registers.end());
    f.item.entry = renew;
    // the tactics object's chain: +0x988 -> +0xdc -> a table of 12-byte entries by club id
    const u32 tactics = at::base + 0x9000, mid = at::base + 0xa000, table = at::base + 0xb000;
    f.w4(f.cell(-0x7b40), tactics);
    f.w4(tactics + 0x988, mid);
    f.w4(mid + 0xdc, table);
    f.w4(f.cell(-0x7b48), at::base + 0xc000);
    f.answer(routine::deals, 0);
    f.answer(routine::tactics_a, 0);
    f.answer(routine::tactics_b, 0);
}

void renew_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](const Retire& s) {
        Fx f(sc, renew, "move renew " + s.label + " #" + std::to_string(n++));
        renew_scene(f, s);
        cases.push_back(f.done());
    };
    const std::int16_t values[] = {0, 1, 5, 9, 10, 100, 499, 500, 501, 1000, 0x2710, 0x7fff, -1, -0x8000, 0x1000, 20000};
    for (const int home : {0, 1})
        for (const auto a : values)
            for (const auto rep : values) {
                std::vector<u32> draws = {250, 500, 100, 200, 300, 400, 50, 10, 123, 456, 17, 99, 321, 7, 88, 11};
                add({.label = label("ratings", a, rep), .reputation = rep, .draws = draws, .base = 3, .mgr_b = u32(std::uint16_t(a)),
                     .mgr_c = u32(std::uint16_t(a / 2)), .mgr_a = u32(std::uint16_t(a)), .home = home});
            }
    // the manager's third rating and the draws' residues at each site
    for (const int home : {0, 1})
        for (const auto c : values)
            for (const std::int16_t rep : {std::int16_t(0), std::int16_t(500), std::int16_t(5000), std::int16_t(-1)})
                add({.label = label("staff c", c, rep), .reputation = rep, .draws = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, .base = 3,
                     .mgr_b = 100, .mgr_c = u32(std::uint16_t(c)), .home = home});
    // the ratio of the two clamps and the draws around it
    for (const std::int16_t b : {std::int16_t(500), std::int16_t(6000), std::int16_t(6500), std::int16_t(7000), std::int16_t(8000), std::int16_t(10000), std::int16_t(14000), std::int16_t(20000)})
        for (const std::int16_t rep : {std::int16_t(7000), std::int16_t(10000), std::int16_t(5000), std::int16_t(1000), std::int16_t(499), std::int16_t(500), std::int16_t(501)})
            for (const u32 draw : {0u, 1u, 249u, 250u, 499u, 500u, 0xffffu})
                for (const u32 base : {0u, 0xffff0000u}) {
                    std::vector<u32> draws(20, draw);
                    add({.label = label("ratio", b, rep), .reputation = rep, .draws = draws, .draw_base = base, .base = 3, .mgr_b = u32(std::uint16_t(b)),
                         .mgr_c = u32(std::uint16_t(b)), .mgr_a = u32(std::uint16_t(b))});
                }
    // the draws' sites wrapping, one by one
    for (unsigned available = 0; available < 18; ++available)
        for (const u32 redraw : {7u, 0u, 0x1ffffu})
            add({.label = label("wrap", available, redraw), .reputation = 250, .draws = std::vector<u32>(20, 77), .available = available, .redraw = redraw, .base = 3,
                 .mgr_b = 100, .mgr_c = 100, .mgr_a = 100});
    // the manager among the last 16, the applicants' slots, the flag and the relation
    for (const u32 id : {7u, 8u, 9u})
        for (const std::uint64_t slots : {0ULL, 1ULL, (1ULL << 50) - 1, 1ULL << 49, 0x155555555555ULL})
            for (const u32 flag : {0u, 1u})
                for (const u32 standing : {0u, 0x60007000u})
                    add({.label = label("manager slots", id, flag), .flag = flag, .standing = standing, .relation = 3, .base = 3, .mgr_id = id, .count = 24,
                         .slots = slots});
    Rng r{0x7e52};
    for (unsigned k = 0; k < 2500; ++k) {
        auto s = random_retire(r, k);
        s.manager = 1;
        s.reputation = std::int16_t(r.pick<std::int32_t>({0, 1, 9, 10, 100, 499, 500, 501, 0x1000, 0x2710, -1, -0x8000, 0x7fff}));
        s.mgr_b = r.pick<u32>({0, 1, 100, 499, 500, 501, 0x1000, 0x2710, 0xffff, 0x8000, 0x7fff});
        s.mgr_c = r.pick<u32>({0, 100, 0x1000, 0x2710, 0xffff, 0x8000});
        s.mgr_a = r.pick<u32>({0, 100, 0x1000, 0x2710, 0xffff, 0x8000});
        s.draws.clear();
        for (unsigned j = 0; j < 20; ++j) s.draws.push_back(r.pick<u32>({0, 1, 100, 249, 250, 499, 500, 749, 750, 999, 0xffff, 123}));
        s.label = "random " + std::to_string(k);
        add(s);
    }
    unsigned found = 0;
    for (unsigned k = 0; k < 400 && found < 40; ++k) {
        const auto club = sc.club(k);
        const auto manager = sc.r32(club + 0x90);
        if (!manager || !sc.r32(manager + 0x1c)) continue;
        Fx f(sc, renew, "move renew real #" + std::to_string(found++));
        f.regs({{3, sc.global(-0x79f0)}, {4, club}});
        f.answer(routine::deals, 0);  // the real one asserts for a manager already in place
        cases.push_back(f.done());
    }
}

// ======================================================================================================
// 0x101b0100: a person takes the club's post
// ======================================================================================================
struct Hire {
    std::string label;
    Retire base;                       // the club's row, rules and ratings (the renewal runs under it)
    int human = 0;                     // the answer for every is-human test of the club
    int side = 0, job = 0;             // the person's clubs: 0 none, 1 the employer, 2 another
    u32 side_status = 5, status = 5;
    int post = 1;                      // the person's post record (0 none)
    std::int16_t post_value = 0;       // the post's halfword at +0xa
    int staff = 1;
    int employer_region = 1;           // the employer's region record
    u32 employer_flags = 1;
    int employer_link = 1;
    std::int16_t employer_rep = 0x1000;
    u32 region_word = 0;               // the employer's region record +0x74
    u32 count = 24;
    u32 id = 20;
    int claimed = 0;                   // another of the last sixteen holds the employer's region
    u32 mine_flags = 1;                // the club's region flags
    u32 holder_post = 0;               // the applicants' post records (0 none)
    u32 deal = 0;                      // the deal the application answers (0 none)
    u32 deal_bits = 0;
    std::uint64_t slots = 0;
    int plan = 0;
};

void hire_scene(Fx& f, Hire h) {
    h.base.manager = 1;
    h.base.flag = u32(h.human);
    h.base.count = h.count;
    h.base.mgr_id = h.id;
    h.base.slots = h.slots;
    h.base.region_flags = h.mine_flags;
    h.base.region = 1;
    renew_scene(f, h.base, 0x2c0);
    f.item.entry = hire;
    f.item.registers.clear();
    const u32 club = at::club(h.base.club), person = at::person(5), employer = at::club(3);
    // Only the full 24-person scene can run the vacancy planner. With a
    // synthetic count, club 0 as both destination and previous job can pass
    // its league to that job and start the nonterminating walk below 17.
    // Keep the same-club cases on the full table and a distinct, unpopulated
    // club for the boundary counts. The old job can still have a claim.
    const u32 other = at::club(h.count != 24 && h.base.club == 0 ? 1 : 0);
    f.regs({{3, at::object}, {4, club}, {5, person}});
    const auto pick = [&](int k) { return k == 0 ? 0u : k == 1 ? employer : other; };
    f.w4(person + 0x20, pick(h.side));
    f.w4(person + 0x24, pick(h.job));
    f.w1(person + 0x60, h.side_status);
    f.w1(person + 0x62, h.status);
    f.w4(person + 0x14, h.post ? at::posts : 0);
    f.w2(at::posts + 0xa, u32(std::uint16_t(h.post_value)));
    f.w4(person + 0x1c, h.staff ? at::staff(5) : 0);
    for (const u32 place : {0x28u, 0x2cu, 0x30u}) f.w4(person + place, at::club(0));  // the places the news names
    f.w4(employer + 0x2c, h.employer_region ? at::region(1) : 0);
    f.w1(at::region(1) + 0x120, h.employer_flags);
    f.w4(at::region(1) + 0x74, h.region_word);
    f.w4(employer + 0x30, h.employer_link ? at::link(0) : 0);
    f.w2(employer + 0x1ec, u32(std::uint16_t(h.employer_rep)));
    // another of the last sixteen with a post at a club of the employer's region (the claim test)
    f.w4(at::link(1) + 8, at::region(1));
    if (h.claimed) {
        const u32 holder = at::person(12);
        f.w1(holder + 0x6b, 1);
        f.w4(holder + 0x24, other);
        f.w4(other + 0x30, at::link(1));
    }
    for (unsigned k = 0; k < 10; ++k) f.w4(at::person(8 + k) + 0x14, h.holder_post ? at::posts : 0);
    for (const u32 callee : {routine::side_news, routine::club_news, routine::message_send, routine::message_post, routine::bad_run}) f.answer(callee, 0);
    f.answer(routine::plan, 0);
    f.answer(routine::notice, 0);
    f.answer(routine::desk_person, 0);
    f.answer(routine::hire_a, 0);
    f.answer(routine::hire_b, 0);
    f.answer(routine::deal, h.deal ? at::deal : 0);
    f.answer(routine::release, 0);
    f.w4(at::deal + 0x50, h.deal_bits);
}

void hire_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](const Hire& h) {
        Fx f(sc, hire, "move hire " + h.label + " #" + std::to_string(n++));
        hire_scene(f, h);
        cases.push_back(f.done());
    };
    const u32 statuses[] = {0, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 0x80, 0xff, 0x105};
    // the employer test and the first block (the person's current post), both answers of the club's flag
    for (const int human : {0, 1})
        for (const int side : {0, 1, 2})
            for (const int job : {0, 1, 2})
                for (const u32 side_status : {0u, 5u, 0xcu, 6u, 0xfu})
                    for (const u32 status : {0u, 5u, 0xcu, 6u, 0xfu})
                        for (const int post : {0, 1})
                            add({.label = label("employer", human * 100 + side * 10 + job, side_status * 100 + status), .human = human, .side = side,
                                 .job = job, .side_status = side_status, .status = status, .post = post});
    // the twelve cases of the post switch: the status and the post's records
    for (const int human : {0, 1})
        for (const u32 status : statuses)
            for (const int post : {0, 1})
                for (const int staff : {0, 1}) {
                    Hire h{.label = label("switch", human * 1000 + status, post * 10 + staff), .human = human, .side = 1, .job = 1,
                           .side_status = status, .status = status, .post = post, .staff = staff};
                    add(h);
                    // After the planner reports an empty search, the notice
                    // and hiring date must precede the missing-staff fault.
                    if (!human && status == 0xc && !post && !staff)
                        cases.back().fault_control = Case::FaultControl{0, at::row(h.base.club) + 0x20};
                }
    // the plan's conditions
    for (const int human : {0, 1})
        for (const u32 flags : {0u, 1u, 0x80u, 2u})
            for (const int link : {0, 1})
                for (const int region : {0, 1})
                    for (const std::int16_t rep : {std::int16_t(0xdac), std::int16_t(0xdad), std::int16_t(0xdab), std::int16_t(-1), std::int16_t(0x7fff)})
                        for (const u32 word : {0u, 1u, 0x60007000u})
                            add({.label = label("plan", human * 100 + flags, link * 10 + region), .human = human, .side = 1, .job = 1,
                                 .side_status = 5, .status = 5, .employer_region = region, .employer_flags = flags, .employer_link = link,
                                 .employer_rep = rep, .region_word = word});
    // the new post: the sixteen newest, the regions, the applicants and the deals
    for (const int human : {0, 1})
        for (const u32 id : {0u, 7u, 8u, 9u, 23u, 24u, 0x7fffffffu, 0x80000000u, 0xffffffffu})
            for (const u32 count : {24u, 16u, 15u, 0u, 0x7fffffffu})
                for (const u32 mine : {0u, 1u, 2u, 3u, 0x80u})
                    for (const int claimed : {0, 1})
                        add({.label = label("sixteen", human * 100 + id, count + mine), .human = human, .side = 1, .job = 1, .employer_link = 0,
                             .employer_rep = 0, .count = count, .id = id, .claimed = claimed, .mine_flags = mine});
    for (const std::int16_t value : {std::int16_t(0), std::int16_t(0x1000), std::int16_t(0x1d12), std::int16_t(0x1d13), std::int16_t(-0x8000), std::int16_t(0x7fff), std::int16_t(-1)})
        for (const std::int16_t rep : {std::int16_t(0x1000), std::int16_t(0x2000), std::int16_t(0x4000), std::int16_t(-0x8000)}) {
            Hire h{.label = label("post", value, rep), .human = 0, .post = 1, .post_value = value};
            h.base.reputation = rep;
            for (const std::uint64_t slots : {0ULL, 1ULL, (1ULL << 50) - 1, (1ULL << 49) - 1, 0x155555555555ULL, 1ULL << 49}) {
                h.slots = slots;
                add(h);
            }
        }
    for (const int human : {0, 1})
        for (const u32 holder_post : {0u, 1u})
            for (const int deal : {0, 1})
                for (const u32 bits : {0u, 0x8u, 0x200u, 0x400u, 0x2000u, 0x10000u, 0x80000u, 0x800000u, 0x10208u, 0xffffffffu, 0x1u, 0x4u})
                    for (const std::uint64_t slots : {0ULL, 1ULL, 0x3ULL, 0x2aaULL, (1ULL << 50) - 1})
                        add({.label = label("deals", human * 10 + holder_post, bits), .human = human, .holder_post = holder_post, .deal = u32(deal),
                             .deal_bits = bits, .slots = slots});
    // the career's own clubs and people: a club's own manager "hired" again, then another club's manager moving
    unsigned found = 0;
    for (unsigned k = 0; k < 400 && found < 40; ++k) {
        const auto club = sc.club(k);
        const auto manager = sc.r32(club + 0x90);
        if (!manager || !sc.r32(manager + 0x1c)) continue;
        const auto other = sc.r32(sc.club(k + 1) + 0x90);
        Fx f(sc, hire, "move hire real #" + std::to_string(found));
        f.regs({{3, sc.global(-0x79f0)}, {4, club}, {5, found % 2 && other && sc.r32(other + 0x1c) ? other : manager}});
        for (const u32 callee : {routine::plan, routine::deals, routine::desk_person, routine::hire_a, routine::hire_b, routine::release})
            f.answer(callee, 0);
        ++found;
        cases.push_back(f.done());
    }
    Rng r{0x7e55};
    for (unsigned k = 0; k < 3000; ++k) {
        Hire h;
        h.label = "random " + std::to_string(k);
        h.base = random_retire(r, k);
        h.base.draws.clear();
        for (unsigned j = 0; j < 24; ++j) h.base.draws.push_back(r.pick<u32>({0, 1, 100, 249, 250, 499, 500, 749, 750, 999, 0xffff, 123, 29, 7}));
        h.base.reputation = std::int16_t(r.pick<std::int32_t>({0, 1, 9, 10, 100, 499, 500, 501, 0x1000, 0x2710, -1, -0x8000, 0x7fff}));
        h.base.mgr_b = r.pick<u32>({0, 100, 0x1000, 0x2710, 0xffff, 0x8000});
        h.base.mgr_c = r.pick<u32>({0, 100, 0x1000, 0x2710, 0xffff, 0x8000});
        h.base.mgr_a = r.pick<u32>({0, 100, 0x1000, 0x2710, 0xffff, 0x8000});
        h.human = r.below(2);
        h.side = r.below(3);
        h.job = r.below(3);
        h.side_status = r.pick<u32>({5, 5, 0xc, 6, 7, 8, 9, 0xb, 0xf, 0, 0x10, 0xff});
        h.status = r.pick<u32>({5, 5, 0xc, 6, 7, 8, 9, 0xb, 0xf, 0, 0x10, 0xff});
        h.post = r.below(4) != 0;
        h.post_value = std::int16_t(r.pick<std::int32_t>({0, 0x1000, 0x1d12, 0x1d13, -0x8000, 0x7fff}));
        h.staff = r.below(12) != 0;
        h.employer_region = r.below(5) != 0;
        h.employer_flags = r.pick<u32>({0, 1, 1, 2, 0x80});
        h.employer_link = r.below(5) != 0;
        h.employer_rep = std::int16_t(r.pick<std::int32_t>({0xdac, 0xdad, 0x1000, -1, 0x7fff, 0}));
        h.region_word = r.pick<u32>({0, 0, 1});
        h.count = r.pick<u32>({24, 24, 16, 15, 0x7fffffff});
        h.id = r.pick<u32>({0, 7, 8, 9, 20, 23, 0x80000000, 0xffffffff});
        if (h.count != 24) {  // the plan routine (0x101aaa90) scans the people by this count: keep it from being called
            h.employer_link = 0;
            h.employer_rep = 0;
        }
        h.claimed = r.below(3) == 0;
        h.mine_flags = r.pick<u32>({0, 1, 1, 2, 3});
        h.holder_post = r.below(2);
        h.deal = r.below(2);
        h.deal_bits = r.pick<u32>({0, 0x8, 0x200, 0x400, 0x2000, 0x10000, 0x80000, 0x800000, 0xffffffff, 0x10208});
        h.slots = (std::uint64_t(r.next()) << 32 | r.next()) & r.pick<std::uint64_t>({0ULL, ~0ULL, 0x5555555555555ULL, 3ULL, 1ULL << 49});
        add(h);
    }
    // The first deal changes both the entry in the TOC and the contents
    // of the original cell. The second must follow r24 and read that cell
    // again. An early capture of its value gets the wrong r3 argument.
    Fx f(sc, hire, "move hire live deal object");
    hire_scene(f, {.label = {}, .post_value = -32768, .holder_post = 1, .slots = 3});
    f.item.pokes.push_back({routine::deal, {{4, 0x108bba90 - 0x7b7c, 0}, {4, f.cell(-0x7b7c), at::object}}, 2});
    cases.push_back(f.done());
}

// ======================================================================================================
// 0x101b7bc0: the vacancy's news (the manager's post renewed for a day, then restored)
// ======================================================================================================
void vacancy_scene(Fx& f, Retire s, bool present) {
    s.manager = 1;
    s.announce = 0;
    retire_scene(f, s, 0x140);
    f.item.registers.clear();
    f.item.entry = vacancy;
    f.regs({{3, at::object}, {4, at::club(s.club)}, {5, at::person(5)}});
    f.w4(at::club(s.club) + 0x90, present ? at::person(6) : 0);
    f.answer(routine::vacancy_desk, 0);
    f.today(2001, 100);
    f.event(2000, 1);
}

void vacancy_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](const Retire& s, bool present) {
        Fx f(sc, vacancy, "move vacancy " + s.label + " #" + std::to_string(n++));
        vacancy_scene(f, s, present);
        cases.push_back(f.done());
    };
    for (const bool present : {false, true})
        for (const u32 flag : {0u, 1u, 0x100u, 0x80000000u})
            for (const u32 b2 : {0u, 0x80u, 0x7fu, 0xffu})
                for (const u32 standing : {0u, 0x60007000u})
                    for (const u32 draw : {0u, 1u, 2u, 3u, 0xfffeu, 0xffffu}) {
                        const std::uint64_t row38 = 0x4000000000000000ULL;
                        add({.label = label("targeted", flag, b2 + draw), .flag = flag, .b2 = b2, .standing = standing, .draws = {draw, 29, 7, 4},
                             .draw_base = (draw & 1) ? 0xffff0000u : 0, .row38 = row38}, present);
                    }
    for (const unsigned available : {0u, 1u, 2u, 3u})
        for (const u32 redraw : {7u, 0u, 0x1ffffu, 0x10001u})
            add({.label = label("wrap", available, redraw), .draws = {5, 5, 5, 5}, .available = available, .redraw = redraw}, false);
    for (const u32 flags_seen : {0u, 1u, 0x8000u, 0xffffu})
        add({.label = label("flags", flags_seen), .b2 = 0, .rating6 = 0x100, .draws = {2, 3, 4, 5}}, false);
    // the news's date: today and the event's, both posting and skipping
    for (const u32 days_ago : {0u, 1u})
        add({.label = label("dated", days_ago), .draws = {2, 3, 4, 5}}, false);
    Rng r{0x7e53};
    for (unsigned k = 0; k < 3000; ++k) {
        auto s = random_retire(r, k);
        s.label = "random " + std::to_string(k);
        add(s, r.below(8) == 0);
    }
    unsigned found = 0;
    for (unsigned k = 0; k < 400 && found < 40; ++k) {
        const auto club = sc.club(k);
        const auto manager = sc.r32(club + 0x90);
        if (!manager || !sc.r32(manager + 0x1c)) continue;
        Fx f(sc, vacancy, "move vacancy real #" + std::to_string(found++));
        f.regs({{3, sc.global(-0x79f0)}, {4, club}, {5, manager}});
        f.answer(routine::vacancy_desk, 0);
        cases.push_back(f.done());
    }
    // a real vacant club, the post not filled: the manager is lifted for the call
    for (unsigned k = 0; k < 400 && found < 80; ++k) {
        const auto club = sc.club(k);
        if (sc.r32(club + 0x90)) continue;
        Fx f(sc, vacancy, "move vacancy real vacant #" + std::to_string(found++));
        f.regs({{3, sc.global(-0x79f0)}, {4, club}, {5, sc.r32(sc.club(0) + 0x90)}});
        f.answer(routine::vacancy_desk, 0);
        cases.push_back(f.done());
    }
}

// ======================================================================================================
// 0x101b83f0: the row's rating by the league's category for the manager
// ======================================================================================================
struct Category {
    std::string label;
    int manager = 1;                 // 1 present, 0 absent
    u32 link = 1;                    // the link's league index (0 gives a null league)
    u32 category = 0;                // the glue's answer (low byte, signed)
    std::int32_t days = 0;
    std::int16_t rating = 0x1000;
    std::int16_t reputation = 0x1000;
    std::int32_t flags = 0;          // the row's halfword at +0xe
    u32 clash = 0;
    std::vector<u32> draws = {100, 200, 300, 400};
    unsigned available = 200;
    u32 redraw = 7;
    u32 event_year = 2000, event_day = 1;
};

void category_scene(Fx& f, const Category& s) {
    world(f);
    f.item.registers.clear();
    const u32 club = at::club(1), row = at::row(1);
    f.regs({{3, at::object}, {4, at::link(3)}, {5, club}});
    f.w4(at::link(3), s.link);
    f.w4(club + 0x90, s.manager ? at::person(5) : 0);
    f.w2(row + 6, std::uint32_t(s.rating));
    f.w2(row + 0xe, std::uint32_t(s.flags));
    f.w2(club + 0x1ec, std::uint32_t(s.reputation));
    f.answer(routine::days, u32(s.days));
    f.answer(routine::clash, s.clash);
    f.answer(routine::review, 0);
    glue_answer(f, 0x70, s.category);
    f.today(2001, 100);
    f.event(s.event_year, s.event_day);
    f.draws(s.draws, 0, s.available, s.redraw);
}

void category_cases(const Scenario& sc, std::vector<Case>& cases) {
    unsigned n = 0;
    const auto add = [&](const Category& s) {
        Fx f(sc, category, "move category " + s.label + " #" + std::to_string(n++));
        category_scene(f, s);
        cases.push_back(f.done());
    };
    const std::int16_t ratings[] = {-0x8000, -1, 0, 1, 0xfa, 0xfb, 0x2ee, 0x2ef, 0x4e2, 0x4e3, 0x6d6, 0x6d7, 0xbb7, 0xbb8, 0xbb9, 0xdac, 0xdad,
                                   0xea6, 0xea7, 0x1964, 0x1965, 0x1963, 0x1ca4, 0x2134, 0x2135, 0x2133, 0x251c, 0x2710, 0x2711, 0x7fff, 0x1000};
    const std::int32_t days[] = {-1, 0, 0x16c, 0x16d, 0x2da, 0x2db, 0x5b4, 0x5b5, 0xe42, 0xe43, 0x7fffffff, std::int32_t(0x80000000)};
    for (const u32 category : {0xfdu, 0xfeu, 0xffu, 0u, 1u, 2u, 3u, 4u, 0xfcu, 0x80u, 0x7fu, 0x1fdu, 0x100u, 0xfffffffdu})
        for (const auto rating : ratings)
            for (const auto d : days)
                add({.label = label("sweep", std::int8_t(category), rating), .category = category, .days = d, .rating = rating,
                     .flags = category == 0 ? -3 : 0});
    // the draws against the reputation, per category and day band
    for (const u32 category : {0xfeu, 0xffu, 0u, 2u})
        for (const std::int32_t d : {0x2db, 0x5b5, 0xe43, 0x16d, 0x2da, 0x5b4, 0xe42})
            for (const u32 draw : {0u, 1u, 14999u, 15000u, 19999u, 20000u, 0xffffu, 0xea5u, 0xea6u})
                for (const std::int16_t reputation : {std::int16_t(0), std::int16_t(1), std::int16_t(0x1a5e), std::int16_t(0x1a5f), std::int16_t(0x4e2), std::int16_t(0x4e3),
                                                      std::int16_t(0xea6), std::int16_t(0xea7), std::int16_t(0x2710), std::int16_t(0x7fff), std::int16_t(-1), std::int16_t(-0x8000)})
                    for (const u32 clash : {0u, 1u})
                        add({.label = label("draws", draw, reputation), .category = category, .days = d, .rating = 0x1000, .reputation = reputation,
                             .flags = -3, .clash = clash, .draws = {draw, draw, draw}});
    for (const u32 clash : {0u, 1u, 0x100u, 0xffu, 0x80000000u})
        for (const std::int32_t d : {0xe42, 0xe43})
            add({.label = label("clash", clash, d), .category = 2, .days = d, .reputation = 0x2000, .clash = clash, .draws = {0, 0, 0}});
    // the row's flag word against -3, the missing manager and league
    for (const std::int32_t flags : {-3, -4, -2, 0, 0x5555, 0xfffd, 3, -0x8000})
        for (const u32 category : {0u, 0xfeu})
            add({.label = label("flags", flags, category), .category = category, .days = 0xe43, .reputation = 0x2000, .flags = flags, .draws = {0, 0, 0}});
    for (const int manager : {0, 1})
        for (const u32 link : {0u, 1u, 2u, 5u, 7u, 3u})
            add({.label = label("absent", manager, link), .manager = manager, .link = link, .category = 3});
    // the news's date: the event after today skips the news
    for (const u32 year : {2000u, 2001u, 2002u})
        for (const u32 day : {99u, 100u, 101u})
            for (const u32 category : {0xfdu, 3u})
                add({.label = label("date", year, day), .category = category, .days = 0xe43, .event_year = year, .event_day = day});
    // the draws wrapping their table
    for (unsigned available = 0; available < 5; ++available)
        for (const u32 redraw : {7u, 0u, 0x1ffffu})
            for (const u32 category : {0xfeu, 0xffu, 0u, 2u})
                add({.label = label("wrap", available, redraw), .category = category, .days = category == 0xfeu ? 0x2db : category == 0xffu ? 0x2db : 0xe43,
                     .reputation = 0x2000, .flags = -3, .draws = {5, 5, 5}, .available = available, .redraw = redraw});
    // random scenes
    Rng r{0x7e54};
    for (unsigned k = 0; k < 3000; ++k) {
        Category s;
        s.label = "random " + std::to_string(k);
        s.manager = r.below(10) ? 1 : 0;
        s.link = r.pick<u32>({1, 1, 1, 2, 0, 5});
        s.category = r.pick<u32>({0xfd, 0xfe, 0xff, 0, 1, 2, 3, 0xfc, 4, 0x180, 0x1fd});
        s.days = r.pick<std::int32_t>({-1, 0, 0x16c, 0x16d, 0x2da, 0x2db, 0x5b4, 0x5b5, 0xe42, 0xe43, 0x1000, 0x400});
        s.rating = r.pick<std::int16_t>({0, 1, 0x4e2, 0x6d6, 0xbb8, 0xdac, 0x1964, 0x2134, 0x2710, 0x7fff, -1, -0x8000, 0x1000, 0xfa, 0x2ee});
        s.reputation = r.pick<std::int16_t>({0, 1, 0x1a5e, 0x1a5f, 0x4e2, 0xea6, 0x2710, 0x7fff, -1, 0x3000, 0x1000});
        s.flags = r.pick<std::int32_t>({-3, -3, 0, 0x5555, -4});
        s.clash = r.pick<u32>({0, 1, 0x100});
        s.draws = {r.pick<u32>({0, 1, 100, 14999, 15000, 19999, 20000, 0xffff}), r.pick<u32>({0, 1, 100, 14999, 15000, 19999, 20000, 0xffff}), 3};
        s.available = r.pick<unsigned>({200, 200, 200, 0, 1, 2});
        s.event_day = r.pick<u32>({1, 100, 101});
        s.event_year = r.pick<u32>({2000, 2001, 2001});
        add(s);
    }
    unsigned found = 0;
    for (unsigned k = 0; k < 400 && found < 40; ++k) {
        const auto club = sc.club(k);
        const auto manager = sc.r32(club + 0x90);
        if (!manager) continue;
        Fx f(sc, category, "move category real #" + std::to_string(found++));
        f.regs({{3, sc.global(-0x79f0)}, {4, sc.r32(club + 0x30) ? sc.r32(club + 0x30) : sc.r32(sc.club(0) + 0x30)}, {5, club}});
        cases.push_back(f.done());
    }
}

// The career's own clubs, the object and the real callees: nothing answered but the news desk.
void retire_real(const Scenario& sc, std::vector<Case>& cases) {
    const auto object = sc.global(-0x79f0);
    for (unsigned k = 0; k < 80; ++k) {
        Fx f(sc, retire, "move retire real #" + std::to_string(k));
        f.regs({{3, object}, {4, sc.club(k * 7 % 400)}, {5, k % 3 == 0 ? 0u : 1u}});
        cases.push_back(f.done());
    }
}

MANAGER_MANAGER_CASES("move") {
    if (scenario.match) return;
    news_cases(scenario, cases);
    claimed_cases(scenario, cases);
    retire_cases(scenario, cases);
    retire_random(scenario, cases);
    retire_real(scenario, cases);
    renew_cases(scenario, cases);
    hire_cases(scenario, cases);
    vacancy_cases(scenario, cases);
    category_cases(scenario, cases);
}
}
