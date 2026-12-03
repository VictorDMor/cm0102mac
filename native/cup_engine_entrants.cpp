// The cup engine's select_entrants: the entrant rows (+0xa4, eight bytes each: the club, two cleared bytes) built by the season's
// entry rules (cup_engine_detail.hpp's EntryRule), in order.
#include "cup_engine_detail.hpp"
#include "cm0001_cup_order.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>
#include <vector>

namespace cm::aot::cup_engine {
namespace {
namespace competition = comp::competition;
constexpr std::uint32_t entrants_field = 0xa4;
constexpr std::uint32_t division = 0x30, previous_division = 0x34, nation = 0x2c, european = 0x14, rank_1ec = 0x1ec, rank_23c = 0x23c;

struct Selection {
    Cpu& c;
    const Profile& p;
    const Rules& rules;
    const Calls& k;
    const StackFrame& frame;
    std::uint32_t object;
    bool rollover;
    std::uint32_t rows = 0;  // rows written
    std::int16_t club_count_limit() const { return c.i16(object + competition::club_count); }
    std::uint32_t entries() const { return c.u32(object + entrants_field); }
    std::uint32_t level_id(unsigned level) const { return c.u32(c.toc(p.binding.level_cells[level - 1])); }
    std::uint32_t cup_nation() const { return c.u32(c.u32(object + competition::record) + 8); }
    std::uint32_t record_of(Competition which) const {
        const auto cell = which == Competition::fa_cup ? p.binding.fa_cup_cell : p.binding.level_cells[0];
        return c.u32(c.toc(toc::records)) + c.u32(c.toc(cell)) * 0x6c;
    }
    void put(std::uint32_t row, std::uint32_t club) {
        c.put32(entries() + row * entry_size, club);
        c.put8(entries() + row * entry_size + 4, 0);
        c.put8(entries() + row * entry_size + 5, 0);
    }
    std::uint32_t back(std::uint32_t target, std::size_t nth = 0) const {
        return rules.sites == RuleSites::exit ? p.binding.exit : k.at(target, nth);
    }
    // The 00/01 rules' failure: the rows released, -1 on a new season.
    std::uint32_t release() {
        competition_engine::call(c, callee::free_block, p.binding.exit, {entries()});
        c.put32(object + entrants_field, 0);
        return rollover ? 0xffffffffu : 0u;
    }
};

std::uint32_t club_at(const Cpu& c, std::uint32_t index) { return c.u32(c.toc(toc::clubs)) + index * club_size; }
bool in_level(const Cpu& c, std::uint32_t club, std::uint32_t id) {
    const auto at = c.u32(club + division);
    return at && c.u32(at) == id;
}

// placed: COMP_UTIL's club at a place of a competition record; the nth placed call of the routine.
std::optional<std::uint32_t> placed(Selection& s, const EntryRule& rule, std::size_t& calls, std::size_t check) {
    auto& c = s.c;
    auto club = s.k(callee::placed_club, calls++, {s.record_of(rule.competition), std::uint32_t(std::int32_t(rule.place))});
    c.put32(s.entries() + s.rows * entry_size, club);
    if (!c.u32(s.entries() + s.rows * entry_size)) {
        report(c, s.p, s.frame, Role::select_entrants, check);
        return std::nullopt;
    }
    if (rule.same_place >= 0 && s.rows > 0 && c.u32(s.entries() + (s.rows - 1) * entry_size) == club) {
        club = s.k(callee::placed_club, calls++, {s.record_of(rule.same_competition), std::uint32_t(std::int32_t(rule.same_place))});
        c.put32(s.entries() + s.rows * entry_size, club);
        if (!c.u32(s.entries() + s.rows * entry_size)) {
            report(c, s.p, s.frame, Role::select_entrants, check + 1);
            return std::nullopt;
        }
    }
    return club;
}

void random_outside(Selection& s, const EntryRule& rule) {
    auto& c = s.c;
    // The pool where the original keeps it (r1+0x60), which COMP_UTIL 0x104635b0 reorders through its pointer.
    const auto pool = s.frame.at(0x60);
    std::int8_t count = 0;
    auto club = c.u32(c.toc(toc::clubs));
    const auto clubs = c.i32(c.toc(toc::club_count));
    for (std::int16_t n = 0; n < clubs; ++n, club += club_size) {
        const auto at = c.u32(club + division);
        if (!at || c.u32(club + nation) != s.cup_nation()) continue;
        const auto id = c.u32(at);
        bool listed = false;
        for (unsigned level = 1; level <= rule.level; ++level) listed = listed || id == s.level_id(level);
        if (!listed && count < std::int8_t(rule.pool)) c.put32(pool + std::uint32_t(count++) * 4, club);
    }
    s.k(callee::pick_clubs, 0, {pool, std::uint32_t(std::int32_t(count)), rule.take});
    for (unsigned n = 0; n < rule.take; ++n) s.put(s.rows++, c.u32(pool + n * 4));
}

// division: database order until the rows are complete (the object's club count, read at each row). A club with no division is
// skipped (the FA Trophy's 0x104c73ec, the League Cup's loops). The League Cup's loops (defer_european) also take no club once
// the list is complete (its first test); the FA Trophy's tests only after appending (0x104c7434), and enters it with 10 of 32
// rows (0x104c7194, 0x104c73d0), so the test is the League Cup's alone.
void division_rows(Selection& s, const EntryRule& rule) {
    auto& c = s.c;
    auto club = c.u32(c.toc(toc::clubs));
    for (std::int16_t n = 0; std::int32_t(n) < c.i32(c.toc(toc::club_count)); ++n, club += club_size) {
        if (!c.u32(club + division) || (rule.defer_european && std::int32_t(s.rows) == s.club_count_limit()) ||
            !in_level(c, club, s.level_id(rule.level)))
            continue;
        if (rule.defer_european && c.i32(club + european) != -1) continue;
        s.put(s.rows, club);
        // The seed by the previous division: the first seeded level it was in.
        const auto previous = c.u32(club + previous_division);
        for (unsigned level = 1; level <= level_count; ++level) {
            if (const auto base = rule.seed_by_previous[level - 1]; base && previous && c.u32(previous) == s.level_id(level)) {
                c.put8(s.entries() + s.rows * entry_size + 4, std::uint8_t(base - c.u8(club + rank_23c)));
                break;
            }
        }
        if (std::int32_t(++s.rows) == s.club_count_limit()) break;
    }
}
// deferred_european: the European clubs of levels 1..level, seeded `seed`, counted in the extra byte.
void deferred_european(Selection& s, const EntryRule& rule) {
    auto& c = s.c;
    auto club = c.u32(c.toc(toc::clubs));
    for (std::int16_t n = 0; std::int32_t(n) < c.i32(c.toc(toc::club_count)); ++n, club += club_size) {
        const auto at = c.u32(club + division);
        if (!at || std::int32_t(s.rows) == s.club_count_limit()) continue;
        bool listed = false;
        for (unsigned level = 1; level <= rule.level; ++level) listed = listed || c.u32(at) == s.level_id(level);
        if (!listed || c.i32(club + european) == -1) continue;
        c.put8(s.object + s.p.binding.extra, c.u8(s.object + s.p.binding.extra) + 1);
        s.put(s.rows, club);
        c.put8(s.entries() + s.rows * entry_size + 4, rule.seed);
        if (std::int32_t(++s.rows) == s.club_count_limit()) break;
    }
}
// EntrantSort::by_seed_then_tier: the rows sorted by the game's comparator, then each row's byte its club's tier.
void seed_then_tier(Selection& s, const EntrantOrder& order) {
    auto& c = s.c;
    competition_engine::call(c, callee::sort, s.k.at(callee::sort),
                             {s.entries(), s.rows, entry_size, c.toc(s.p.binding.entrant_order_cell)});
    for (std::uint32_t row = 0; row < s.rows; ++row) {
        const auto at = s.entries() + row * entry_size;
        const auto club = c.u32(at);
        std::uint8_t tier = order.other_tier;
        for (unsigned level = 1; level <= level_count; ++level) {
            if (order.tier[level - 1] && club && c.u32(club + division) && c.u32(c.u32(club + division)) == s.level_id(level)) {
                tier = order.tier[level - 1];
                break;
            }
        }
        c.put8(at + 4, tier);
    }
}

bool ranked_draw(Selection& s, const EntryRule& rule) {
    auto& c = s.c;
    std::vector<cm0001_cups::Candidate> candidates;
    const auto total = c.u32(c.toc(toc::club_count));
    const auto id = std::int32_t(s.level_id(rule.level));
    for (std::uint32_t n = 0; n < total && candidates.size() < rule.pool; ++n) {
        const auto club = club_at(c, n);
        const auto at = c.u32(club + division);
        if (at && c.i32(at) == id && c.u32(club + nation) == s.cup_nation()) candidates.push_back({club, c.i16(club + rank_1ec)});
    }
    if (candidates.size() < rule.take) {
        // CM00/01 copies its stack array whatever the pool held; no faithful port: fail before drawing.
        std::fprintf(stderr, "CM 00/01 FA Trophy requires %u lower-division clubs; found %zu\n", unsigned(rule.take), candidates.size());
        return false;
    }
    if (rule.need) {
        unsigned held = 0;
        for (std::uint32_t n = 0; n < total; ++n)
            if (const auto at = c.u32(club_at(c, n) + division); at && c.i32(at) == std::int32_t(s.level_id(rule.need_level))) ++held;
        if (held < rule.need) {
            std::fprintf(stderr, "CM 00/01 FA Trophy: the Conference holds %u clubs, %u needed%s\n", held, unsigned(rule.need),
                         s.rollover ? "" : "; entrants stay incomplete");
            // On a new season the port fails before drawing (Victor, 2026-11-18); the constructor keeps CM00/01's order.
            if (s.rollover) return false;
        }
    }
    cm0001_cups::sort_by_rank(candidates);
    const auto tenth = std::uint32_t(candidates.size() / 10);
    const auto draw = [&] { return competition_engine::call(c, callee::draw_index, s.k.at(callee::pick_clubs), {tenth}); };
    for (std::uint32_t n = 0; n < tenth; ++n) {
        const auto first = draw();
        const auto second = draw();
        std::swap(candidates[first], candidates[second]);
    }
    for (unsigned n = 0; n < rule.take; ++n) {
        c.put32(s.entries() + s.rows * entry_size, candidates[n].club);
        c.put16(s.entries() + s.rows * entry_size + 4, 0);
        ++s.rows;
    }
    return true;
}

bool moved_order(Selection& s, const EntryRule& rule) {
    auto& c = s.c;
    const auto total = c.u32(c.toc(toc::club_count));
    const auto level = s.level_id(rule.level);
    std::vector<cm0001_cups::Candidate> entrants;
    for (std::uint32_t n = 0; n < total && entrants.size() < s.rules.entrants; ++n)
        if (const auto club = club_at(c, n); in_level(c, club, level)) entrants.push_back({club, c.i8(club + rank_23c)});
    if (entrants.size() != s.rules.entrants) {
        std::fprintf(stderr, "English Conference Cup requires %u clubs; found %zu\n", unsigned(s.rules.entrants), entrants.size());
        return false;
    }
    // CM00/01 walks the mutable array once: promoted clubs to the front, each club down from above swapped with the last slot;
    // the rest sorted by rank between them.
    const auto above = s.level_id(rule.from_above), below = s.level_id(rule.from_below);
    std::size_t promoted = 0, came_down = 0;
    for (auto& entrant : entrants) {
        const auto previous = c.u32(entrant.club + previous_division);
        if (previous && c.u32(previous) == above) {
            std::swap(entrant, entrants.back());
            ++came_down;
        } else if (!previous || c.u32(previous) == below) {
            std::swap(entrant, entrants[promoted++]);
        }
    }
    cm0001_cups::sort_by_rank(std::span(entrants).subspan(promoted, entrants.size() - promoted - came_down));
    for (const auto& entrant : entrants) {
        c.put32(s.entries() + s.rows * entry_size, entrant.club);
        c.put16(s.entries() + s.rows * entry_size + 4, 0);
        ++s.rows;
    }
    return true;
}
}

std::uint32_t select_entrants(Cpu& c, const Profile& p, std::uint32_t object, bool rollover) {
    const auto frame = role_frame(c, p, Role::select_entrants);
    const Calls k{c, p, Role::select_entrants};
    const auto& rules = season_rules(c, p, object);
    c.put16(object + competition::club_count, rules.entrants);
    // The European count starts again with the rows.
    const bool counts_european = std::ranges::any_of(rules.entry, [](const EntryRule& r) { return r.kind == EntryRule::Kind::deferred_european; });
    if (counts_european) c.put8(object + p.binding.extra, 0);
    const auto block = k(callee::allocate_block, 0, {std::uint32_t(c.i16(object + competition::club_count)) << 3});
    c.put32(object + entrants_field, block);
    if (!block) {
        report(c, p, frame, Role::select_entrants, 0);
        c.set(4, c.toc(toc::success));  // the original's `lwz r4,-0x7bac(r2)` to clear the flag
        return 0xffffffffu;
    }
    Selection s{c, p, rules, k, frame, object, rollover};
    std::size_t placed_calls = 0, check = 1;
    bool placed_rows = false;
    for (const auto& rule : rules.entry) {
        switch (rule.kind) {
        case EntryRule::Kind::placed:
            if (!placed(s, rule, placed_calls, check)) return 0;
            check += rule.same_place >= 0 ? 2 : 1;
            ++s.rows;
            placed_rows = true;
            break;
        case EntryRule::Kind::random_outside: random_outside(s, rule); break;
        case EntryRule::Kind::division: division_rows(s, rule); break;
        case EntryRule::Kind::deferred_european: deferred_european(s, rule); break;
        case EntryRule::Kind::ranked_draw:
            if (!ranked_draw(s, rule)) return s.release();
            break;
        case EntryRule::Kind::moved_order:
            if (!moved_order(s, rule)) return s.release();
            break;
        }
    }
    if (placed_rows) {
        // The placed rows' two bytes, cleared once every club is found (the original's order).
        for (std::uint32_t row = 0; row < s.rows; ++row) {
            c.put8(s.entries() + row * entry_size + 4, 0);
            c.put8(s.entries() + row * entry_size + 5, 0);
        }
        return 1;
    }
    if (rules.order.sort == EntrantSort::by_seed_then_tier) seed_then_tier(s, rules.order);
    if (std::int32_t(s.rows) != c.i16(object + competition::club_count)) return 0;
    for (const auto& rule : rules.entry)
        if (rule.kind == EntryRule::Kind::deferred_european && c.i8(object + p.binding.extra) > std::int8_t(rule.cap))
            c.put8(object + p.binding.extra, rule.cap);
    return 1;
}
}
