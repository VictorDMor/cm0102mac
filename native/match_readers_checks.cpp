// cm-match-readers-checks: the match readers' C++ (MATCH_OFFICIAL.CPP here and, for its discipline routines 0x1021bec0, 0x10221e00 and 0x10223100,
// in match_readers_checks_discipline.cpp; MATCH_STATS.CPP in match_readers_checks_stats.cpp; WEATHER.CPP in match_readers_checks_weather*.cpp)
// against their generated bodies, on the common harness (competition_engine_checks.hpp), compared under the native contract.
// The world is a runtime snapshot taken inside a real replay with `cm-world-replay CAPTURE --relax --snapshot-at 0xENTRY#N FILE`
// (the files under .local/benchmarks/world/match-states/): at the referee constructor's first dispatch (`setup`, ref-week) or at a
// call of the foul decision (`play`), or at a call of the offside call (`offside`, 0x10222290#300). Each case list reads the pointers the snapshot's registers hold (a real referee, match,
// competition and actor), so a snapshot yields the cases of the entries whose state it holds; none is fabricated.
// Cases of other families' routines are answered only where the rewrite also dispatches them (the pool's refill 0x1077b770, delete
// 0x107735a0); the typed callees (restart_still_valid, position_value_a, in_goal_area) run for real on both sides, driven by memory.
#include "competition_engine_checks.hpp"
#include "match_official_adapter.hpp"
#include "match_readers_checks.hpp"
#include "match_stats_adapter.hpp"
#include "weather_adapter.hpp"
#include "routine_check.hpp"
#include <algorithm>
#include <cstdio>
#include <functional>
#include <iostream>
#include <map>
#include <string>
#include <sys/mman.h>

using namespace cm::aot;
namespace ce = cm::aot::competition_engine_checks;
using ce::Case;
using ce::w8;
using ce::w16;
using ce::w32;

namespace {
constexpr std::uint32_t program_toc = 0x108bba90, refill = 0x1077b770, delete_object = 0x107735a0, new_object = 0x10773520;
constexpr std::uint32_t player_size = 0x1c4;

std::uint32_t r32(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<4>(at)); }
std::uint32_t toc(State& s, std::int32_t slot) { return r32(s, program_toc + std::uint32_t(slot)); }
std::uint32_t reg(State& s, unsigned n) { guest::Cpu c(s); return c.r(n); }

// A block the game's own operator new allocates (the destructor's delete frees a real one).
struct World { std::uint32_t block = 0; } world;
void prepare_world(State& s) {
    const auto registers = s.registers;
    const auto pc = s.pc;
    guest::Cpu c(s);
    c.set(2, program_toc);
    c.set(3, 0x20);
    c.set_lr(return_sentinel);
    s.pc = new_object;
    s.budget = s.executed + 4'000'000'000ULL;
    try { run_until(s, return_sentinel); world.block = c.r(3); } catch (const std::exception& error) { std::fprintf(stderr, "world: no block (%s)\n", error.what()); }
    s.registers = registers;
    s.pc = pc;
}

// Outcome classes the cases reach, counted in memory the forked runs share (both sides count: a class is reached when its count is
// above 0): the constructor's seven strictness values, and the decision's (result, strictness change, kind) combinations.
unsigned* outcomes = [] {
    void* shared = ::mmap(nullptr, 1024 * sizeof(unsigned), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    if (shared == MAP_FAILED) throw std::runtime_error("mmap");
    return static_cast<unsigned*>(shared);
}();
void count_outcome(unsigned index) { __atomic_fetch_add(&outcomes[index], 1, __ATOMIC_SEQ_CST); }
}
namespace cm::aot::match_readers_checks {
ce::CaseRegistry& registry() { static ce::CaseRegistry instance; return instance; }
void count_outcome(unsigned index) { ::count_outcome(index); }
unsigned outcome_count(unsigned index) { return ::outcomes[index]; }
}
namespace {
// The constructor's outcome 0..6 (5000, 7750, 7250, 6750, 6250, 5750, 5250) by the strictness it stored; 7 for another value.
std::function<bool(State&)> constructor_outcome(std::uint32_t referee) {
    return [referee](State& s) {
        constexpr std::uint16_t values[] = {5000, 0x1e46, 0x1c52, 0x1a5e, 0x186a, 0x1676, 0x1482};
        const auto strictness = std::uint16_t(s.memory.read<2>(referee + 8));
        unsigned index = 7;
        for (unsigned n = 0; n < 7; ++n) if (values[n] == strictness) index = n;
        count_outcome(index);
        return index < 7;
    };
}
// The decision's outcome: 8 + result + 2 * (strictness change class: 0 none, 1 -250, 2 +175) + 6 * (kind 0x25).
std::function<bool(State&)> decision_outcome(std::uint32_t referee, std::uint32_t before, std::uint32_t kind) {
    return [referee, before, kind](State& s) {
        const auto result = guest::Cpu(s).r(3) & 1;
        const auto change = std::uint16_t(std::uint16_t(s.memory.read<2>(referee + 8)) - before);
        const unsigned klass = change == 0 ? 0 : change == std::uint16_t(-250) ? 1 : change == 175 ? 2 : 3;
        count_outcome(8 + result + 2 * klass + (std::int16_t(kind) == 0x25 ? 8 : 0));
        return klass < 3;
    };
}

ce::CaseRegistry& registry = cm::aot::match_readers_checks::registry();
struct Emit {
    std::vector<Case>& cases;
    std::uint32_t referee = 0, strictness = 0;
    void add(std::uint32_t entry, Case item, const std::string& label) {
        item.entry = entry;
        item.label = label;
        // The expectation each case carries only counts the outcome class it reaches (and fails on an impossible one).
        if (entry == 0x1021b020 && item.registers.size() >= 3 && item.registers[2].second) item.verify = constructor_outcome(referee);
        if (entry == 0x1021b860) item.verify = decision_outcome(referee, strictness, item.registers[2].second);
        cases.push_back(std::move(item));
    }
};
std::string num(std::int64_t value) { return std::to_string(value); }

// The pool's cells as a case sets them: the salt, and the cursor placed `before_end` samples before the last one (0: at the last,
// so the next draw refills through the generator, which the case answers).
struct PoolCells {
    std::uint32_t salt, cursor, end_cell;
    explicit PoolCells(State& s) : salt(toc(s, -0x7b90)), cursor(toc(s, -0x7b84)), end_cell(toc(s, -0x7b88)) {}
    std::vector<ce::Write> at(State& s, std::uint32_t before_end, std::uint32_t salt_value) const {
        return {w32(salt, salt_value), w32(cursor, r32(s, end_cell) - 2 * before_end)};
    }
};
const std::vector<std::pair<std::uint32_t, std::uint32_t>> answer_refill = {{refill, 0x1234}, {refill, 0xfedc5678u}};

// The state of an entry that no snapshot reaches yields no case (the other snapshot's run has them).
void setup_cases(State& s, Emit& emit) {
    const auto referee = reg(s, 3), match = reg(s, 4), competition = reg(s, 5);
    const PoolCells pool(s);
    // 0x1021b010: the clear constructor over a used referee.
    emit.add(0x1021b010, {.registers = {{3, referee}}, .memory = {w32(referee, 0x12345678), w32(referee + 4, 0xfedcba98u), w16(referee + 8, 77)}}, "clear a used referee");
    emit.add(0x1021b010, {.registers = {{3, referee}}}, "clear a cleared referee");
    // 0x1021b020: no competition; reputations around each tier with salts; the pool refilled at each draw.
    emit.add(0x1021b020, {.registers = {{3, referee}, {4, match}, {5, 0}}, .memory = {w16(referee + 8, 1)}}, "construct without a competition");
    for (const std::int32_t reputation : {-32768, -1, 0, 1, 20, 60, 100, 120, 140, 149, 150, 151, 200, 249, 250, 251, 299, 300, 301, 349, 350, 351, 600, 32767})
        for (std::uint32_t salt = 0; salt < 420; salt += reputation > 0 && reputation < 400 ? 9 : 97)
            emit.add(0x1021b020, {.registers = {{3, referee}, {4, match}, {5, competition}}, .memory = [&] {
                         auto memory = pool.at(s, 8, salt);
                         memory.push_back(w16(competition + 0x16, std::uint32_t(reputation)));
                         return memory;
                     }()}, "construct reputation " + num(reputation) + " salt " + num(salt));
    for (std::uint32_t before = 0; before < 6; ++before)
        for (const std::int32_t reputation : {-32768, 32767, 175})
            emit.add(0x1021b020, {.registers = {{3, referee}, {4, match}, {5, competition}}, .memory = [&] {
                         auto memory = pool.at(s, before, 33);
                         memory.push_back(w16(competition + 0x16, std::uint32_t(reputation)));
                         return memory;
                     }(), .answers = answer_refill}, "construct, " + num(before) + " samples before the end, reputation " + num(reputation));
    // 0x1021b2a0: the unit's Random(n) over the small arm, the scaled arm and its second level, and the refill at each level.
    for (const std::uint32_t bound : {0u, 1u, 2u, 24u, 349u, 0xffffu, 0xfffffffeu, 0xffffffffu, 0xffff0001u, 0x10000u, 0x10001u, 0x12345u, 0x7fffffffu,
                                      0x80000000u, 0x80000001u, 0xffff0000u, 0xfffeffffu, 0xfffffff0u, 99999u, 655350u})
        for (const std::uint32_t before : {8u, 0u, 1u, 2u})
            emit.add(0x1021b2a0, {.registers = {{3, bound}}, .memory = pool.at(s, before, 0x4321 + before), .answers = answer_refill},
                     "random " + num(std::int32_t(bound)) + ", " + num(before) + " samples before the end");
    // 0x1021b820: the destructor over a null referee, a flag at each side of zero (a halfword: the upper bits are ignored), a real
    // block (deleted by the game's delete) and an interior pointer (delete answered).
    for (const std::uint32_t flag : {0u, 1u, 0xffffu, 0x8000u, 0x7fffu, 0x10000u, 0x10001u, 0xffff0001u, 0x12340000u}) {
        emit.add(0x1021b820, {.registers = {{3, 0}, {4, flag}}, .answers = {{delete_object, 0}}}, "destroy null, flag " + num(flag));
        emit.add(0x1021b820, {.registers = {{3, referee}, {4, flag}}, .answers = {{delete_object, 0}}}, "destroy referee, flag " + num(flag));
        if (world.block) emit.add(0x1021b820, {.registers = {{3, world.block}, {4, flag}}}, "destroy a block, flag " + num(flag));
    }
}

void play_cases(State& s, Emit& emit) {
    const auto referee = reg(s, 3), actor = reg(s, 4), kind_out = reg(s, 6), severity_out = reg(s, 7);
    const auto match = r32(s, referee), competition = r32(s, referee + 4);
    const PoolCells pool(s);
    // The real actor and its neighbours in the match's player rows (those whose side byte is 0 or 1).
    std::vector<std::uint32_t> actors{actor};
    for (int k = -22; k <= 22 && actors.size() < 9; ++k) {
        const auto other = actor + std::uint32_t(k * std::int32_t(player_size));
        if (k && r32(s, other + 0x1a4) == match && (s.memory.read<1>(other + 0x27) <= 1)) actors.push_back(other);
    }
    const auto base = [&](std::uint32_t who, std::uint32_t kind) {
        return Case{.registers = {{3, referee}, {4, who}, {5, kind}, {6, kind_out}, {7, severity_out}},
                    .memory = {w8(kind_out, 0xee), w8(severity_out, 0xdd)}};
    };
    const auto labelled = [](const std::string& what, std::uint32_t who, std::uint32_t kind) {
        return what + " actor " + hex_address(who) + " kind " + ce::hex(kind);
    };
    // A. The real state, over every kind and a sweep of salts (each residue of the draws' moduli).
    for (const auto who : actors)
        for (const std::uint32_t kind : {0x25u, 0x24u, 0u, 0x10025u, 0xffff8025u})
            for (std::uint32_t salt = 0; salt < (who == actor ? 330u : 40u); salt += who == actor ? 1u : 7u) {
                auto item = base(who, kind);
                item.memory.push_back(w32(pool.salt, salt));
                emit.add(0x1021b860, std::move(item), labelled("salt " + num(salt), who, kind));
            }
    // B. The competition's bias (bound = bias + 15: 0, -1, the byte's extremes), no competition, the match's level.
    for (const std::uint32_t bias : {0u, 0xf1u, 0xf0u, 0x80u, 0x7fu, 1u, 0xffu, 0x40u})
        for (const std::uint32_t kind : {0x25u, 0x24u})
            for (std::uint32_t salt = 0; salt < 160; salt += 11) {
                auto item = base(actor, kind);
                item.memory.push_back(w8(competition + 0x28, bias));
                item.memory.push_back(w32(pool.salt, salt));
                emit.add(0x1021b860, std::move(item), labelled("bias " + num(bias) + " salt " + num(salt), actor, kind));
            }
    for (const std::uint32_t kind : {0x25u, 0x24u})
        for (std::uint32_t salt = 0; salt < 160; salt += 5) {
            auto item = base(actor, kind);
            item.memory.push_back(w32(referee + 4, 0));
            item.memory.push_back(w32(pool.salt, salt));
            emit.add(0x1021b860, std::move(item), labelled("no competition salt " + num(salt), actor, kind));
        }
    for (const std::uint32_t level : {0xffu, 0u, 1u, 2u, 3u, 0x7fu, 0x80u})
        for (std::uint32_t salt = 0; salt < 330; salt += 1) {
            auto item = base(actor, 0x24);
            item.memory.push_back(w8(match + 0x791f, level));
            item.memory.push_back(w32(pool.salt, salt));
            emit.add(0x1021b860, std::move(item), labelled("level " + num(level) + " salt " + num(salt), actor, 0x24));
        }
    // C. The actor's rating (the severity's bound: 0 draws nothing, 255 is the largest) over both kinds.
    for (const std::uint32_t rating : {0u, 1u, 2u, 3u, 255u, 128u})
        for (const std::uint32_t kind : {0x25u, 0x24u})
            for (std::uint32_t salt = 0; salt < 330; salt += 3) {
                auto item = base(actor, kind);
                item.memory.push_back(w8(actor + 0x14, rating));
                item.memory.push_back(w32(pool.salt, salt));
                emit.add(0x1021b860, std::move(item), labelled("rating " + num(rating) + " salt " + num(salt), actor, kind));
            }
    // D. The pool refilled before each of the draws (the generator answered), with the competition's bias and the rating zero or not.
    for (std::uint32_t before = 0; before < 6; ++before)
        for (const std::uint32_t kind : {0x25u, 0x24u})
            for (const std::uint32_t salt : {0u, 3u, 100u, 154u}) {
                auto item = base(actor, kind);
                for (const auto& write : pool.at(s, before, salt)) item.memory.push_back(write);
                item.answers = answer_refill;
                emit.add(0x1021b860, std::move(item), labelled("refill after " + num(before) + " samples, salt " + num(salt), actor, kind));
            }
    // E. The restart the callee asks about (MATCH_ENG 0x101d5880, run for real): none pending, a pending player that is the actor's, another's.
    for (const std::uint32_t pending : {0u, actor, actors.back()})
        for (const std::uint32_t holder : {0u, actor})
            for (const std::uint32_t kind : {0x25u, 0x24u}) {
                auto item = base(actor, kind);
                item.memory.push_back(w8(match + 0x30dc, 1));
                item.memory.push_back(w32(match + 0x30e4, pending));
                item.memory.push_back(w32(match + 0xe000, holder));
                emit.add(0x1021b860, std::move(item), labelled("pending " + hex_address(pending) + " holder " + hex_address(holder), actor, kind));
            }
    // F. The goal-area test (MATCH_PL 0x10239d10) with the actor's column and row inside and outside both areas, and the position the
    // table lookup (MATCH_ENG 0x101e3d50) reads at 0 and past 10.
    for (const std::uint32_t row : {0u, 1u, 2u, 10u, 11u, 5u})
        for (const std::uint32_t column : {1u, 2u, 6u, 7u})
            for (const std::uint32_t position : {0xffu, 0u, 5u, 10u, 11u}) {
                auto item = base(actor, 0x25);
                item.memory.push_back(w8(actor + 0x106, row));
                item.memory.push_back(w8(actor + 0x105, column));
                item.memory.push_back(w8(actor + 0x19, position));
                emit.add(0x1021b860, std::move(item), labelled("row " + num(row) + " column " + num(column) + " position " + num(position), actor, 0x25));
            }
}


// ---- 0x10222290, the offside call --------------------------------------------------------------------------------------------
// Outcome classes (indexes into `outcomes`): 24 + 10 * side + 5 * (a player returned) + strictness change class (0 none, 1 -0x4b,
// 2 -0x19, 3 -0xf, 4 +0xf), 44 for another side value; 45..48 the skill's power draw succeeding on the first candidate through the small
// arm (positive, negative bound) and the scaled arm (positive, negative: counted when twenty candidates draw twice each); 52 + the same
// classes for the cases with a passer (20 more). The assertion path ends its runs at the answered exit (the harness ends a run there), so no
// expectation runs on it: its reach is shown by the call trace (the report's five calls and the exit).
constexpr std::uint32_t offside_first = 0x7925, offside_second = 0x7926, rows_base = 0x311c, side_size = 0x2350, row_start = 0x1c4;
constexpr unsigned outcome_offside = 24, outcome_power = 45, outcome_passer = 52;
const std::vector<std::pair<std::uint32_t, std::uint32_t>> answer_assertion = {
    {0x10739890, 0}, {0x10768810, 0x1000}, {0x1077b720, 0}, {0x10769b60, 0}, {0x1076f7d0, 0}};

struct Offside {
    std::uint32_t referee, match, competition;
    std::uint32_t player(unsigned side, unsigned k) const { return match + rows_base + side * side_size + k * row_start; }
};

// The pool as a case sets it: the cursor `before` samples before the last one (the next draws read the samples after it, wrapping to
// the first after a refill) with each sample a value that makes the draw (sample + salt) equal the value listed, in order; a refill
// answers as `answer_refill` does (the salt becomes 0x1234, then 0x5678).
std::vector<ce::Write> draws(State& s, const std::vector<std::uint32_t>& values, std::uint32_t before) {
    const PoolCells pool(s);
    const auto end = r32(s, pool.end_cell), start = toc(s, -0x7b8c);
    std::vector<ce::Write> writes{w32(pool.salt, 0), w32(pool.cursor, end - 2 * before)};
    std::uint32_t cursor = end - 2 * before, salt = 0, refills = 0;
    for (const auto value : values) {
        cursor += 2;
        if (cursor > end) {
            cursor = start;
            salt = refills++ == 0 ? 0x1234u : 0x5678u;
        }
        writes.push_back(w16(cursor, value - salt));
    }
    return writes;
}

std::function<bool(State&)> offside_outcome(const Offside& o, std::uint32_t side_raw, std::uint32_t before_strictness, unsigned base, unsigned power_tag, std::uint32_t cursor_cell = 0, std::uint32_t cursor_before = 0) {
    return [o, side_raw, before_strictness, base, power_tag, cursor_cell, cursor_before](State& s) {
        const auto result = guest::Cpu(s).r(3);
        const auto change = std::int32_t(std::int16_t(std::uint16_t(s.memory.read<2>(o.referee + 8)) - before_strictness));
        const unsigned klass = change == 0 ? 0 : change == -0x4b ? 1 : change == -0x19 ? 2 : change == -0xf ? 3 : change == 0xf ? 4 : 5;
        const auto side = std::int8_t(side_raw);
        const auto rows = o.match + rows_base + std::uint32_t(std::int32_t(side) * std::int32_t(side_size));
        // A player of the side's rows, or none; -0x4b goes with no player, a changed strictness otherwise with one.
        const bool listed = result == 0 || (result >= rows && (result - rows) % row_start == 0 && (result - rows) / row_start < 20);
        const bool consistent = klass == 0 || (klass == 1) == (result == 0);
        count_outcome(klass < 5 && side >= 0 && side <= 1 ? base + 10 * unsigned(side) + (result ? 5 : 0) + klass : base + 20);
        if (power_tag && result && change == -0xf) count_outcome(outcome_power + power_tag - 1);
        // The negative scaled arm never draws 0 (the cap leaves b - 1): it is reached when twenty candidates draw twice each (40 samples).
        if (power_tag == 4 && cursor_cell && !result && (std::uint32_t(s.memory.read<4>(cursor_cell)) - cursor_before) / 2 == 40) count_outcome(outcome_power + 3);
        return klass < 5 && consistent && listed;
    };
}

void offside_cases(State& s, Emit& emit) {
    Offside o{reg(s, 3), 0, 0};
    o.match = r32(s, o.referee);
    o.competition = r32(s, o.referee + 4);
    const auto strictness = std::uint16_t(s.memory.read<2>(o.referee + 8));
    emit.referee = o.referee;
    const std::uint32_t far_before = std::min<std::uint32_t>(200, (r32(s, toc(s, -0x7b88)) - toc(s, -0x7b8c)) / 2 - 4);
    using Memory = std::vector<ce::Write>;
    // The rows of a side: every player on (state byte 0), all at row `row` with skill `skill`.
    const auto rows_of = [&](unsigned side, std::uint32_t row, std::uint32_t skill) {
        Memory memory;
        for (unsigned k = 0; k < 20; ++k) {
            memory.push_back(w8(o.player(side, k) + 0x19, 0));
            memory.push_back(w8(o.player(side, k) + 0x106, row));
            memory.push_back(w8(o.player(side, k) + 0x10a, skill));
        }
        return memory;
    };
    const auto append = [](Memory& to, const Memory& more) { to.insert(to.end(), more.begin(), more.end()); };
    const auto call = [&](std::uint32_t side, std::uint32_t line, std::uint32_t position, std::uint32_t passer) {
        return Case{.registers = {{3, o.referee}, {4, side}, {5, line}, {6, position}, {7, passer}}};
    };
    const auto signed_text = [](std::uint32_t value) { return num(std::int8_t(value)); };
    const auto add = [&](Case item, const std::string& label, unsigned base, unsigned power_tag = 0) {
        const PoolCells cells(s);
        item.verify = offside_outcome(o, item.registers[1].second, strictness, base, power_tag, cells.cursor, r32(s, cells.end_cell) - 2 * far_before);
        emit.add(0x10222290, std::move(item), label);
    };
    const auto no_competition = [&] { return Memory{w32(o.referee + 4, 0)}; };

    // A. The gates: the side, the line the caller names, the position, and the match's two lines (the real rows play; the rows of the
    // side at row 4 and skill 1, so a candidate that passes the gates draws).
    for (const std::uint32_t side : {0u, 1u, 2u, 0xffu, 0x100u, 0x101u})
        for (const std::uint32_t line : {0xfdu, 0u, 3u, 4u, 0x7fu, 0x80u})
            for (const std::uint32_t position : {0xfdu, 0u, 3u, 4u, 5u, 0x7fu, 0x80u})
                for (const std::uint32_t first : {1u, 4u, 5u, 0x7fu})
                    for (const std::uint32_t second : {1u, 4u, 0x80u}) {
                        auto item = call(side, line, position, 0);
                        item.memory = no_competition();
                        item.memory.push_back(w8(o.match + offside_first, first));
                        item.memory.push_back(w8(o.match + offside_second, second));
                        append(item.memory, rows_of(std::uint8_t(side) == 1 ? 1 : 0, 4, 1));
                        append(item.memory, draws(s, {0, 1, 2, 3}, far_before));
                        add(std::move(item), "gate side " + num(side) + " line " + signed_text(line) + " position " + signed_text(position) + " lines " + signed_text(first) + "/" + signed_text(second), outcome_offside);
                    }
    // B. Each arm for each side: the rows at the distance from the side's line (3 beyond: nothing; 2, 1, 0 behind: the draws; below the
    // line: the last), the skill over the bounds' extremes (the power's cube passes 0xffff from 41 and -41), the draws' values and a
    // prefix of draws that fail.
    const std::uint32_t skills[] = {0, 1, 0xff, 5, 40, 41, 64, 127, 0xd8, 0xd7, 0xe6, 0x80, 100, 0x9c};
    const std::vector<std::vector<std::uint32_t>> tuples = {{0, 0}, {0, 1}, {1, 0}, {1, 1}, {2, 17}, {3, 0}, {3, 17}, {5, 3}, {99, 99}, {100, 5}, {65535, 0}, {40000, 4}, {18, 18}, {17, 17}};
    for (const std::uint32_t side : {0u, 1u})
        for (int distance = 3; distance >= -2; --distance)
            for (const auto skill : skills)
                for (const auto& tuple : tuples)
                    for (const unsigned prefix : {0u, 2u}) {
                        // The first side's rows lie below its line (distance = line - row); the second side's above it.
                        const std::uint32_t row = std::uint8_t(side == 0 ? 5 - distance : 5 + distance);
                        auto item = call(side, side == 0 ? 3 : 9, side == 0 ? 7 : 2, 0);
                        item.memory = no_competition();
                        item.memory.push_back(w8(o.match + offside_first, 5));
                        item.memory.push_back(w8(o.match + offside_second, 5));
                        append(item.memory, rows_of(side, row, skill));
                        std::vector<std::uint32_t> values(prefix, 1u);
                        values.insert(values.end(), tuple.begin(), tuple.end());
                        append(item.memory, draws(s, values, far_before));
                        const std::int32_t sk = std::int8_t(skill), cube = 25 + sk * sk * sk;
                        const unsigned tag = distance != 1 ? 0 : cube > 0xffff ? 3 : cube < -0xffff ? 4 : cube >= 0 ? 1 : 2;
                        add(std::move(item), "arm side " + num(side) + " distance " + num(distance) + " skill " + signed_text(skill) + " draws " + num(tuple[0]) + "," + num(tuple[1]) + " prefix " + num(prefix), outcome_offside, prefix == 0 ? tag : 0);
                    }
    // C. The referee's competition: its draw (the rating plus 25: 0 draws nothing, -1 divides everything, the byte's ends) and the
    // strictness change when it comes out 0, over the arms.
    for (const std::uint32_t rating : {0x80u, 0xe7u, 0xe6u, 0u, 1u, 0x7fu, 0xffu})
        for (const std::uint32_t side : {0u, 1u})
            for (const std::uint32_t first : {0u, 1u, 7u, 152u})
                for (const int distance : {2, 1, 0, -1}) {
                    auto item = call(side, side == 0 ? 3 : 9, side == 0 ? 7 : 2, 0);
                    item.memory.push_back(w8(o.competition + 0x29, rating));
                    item.memory.push_back(w8(o.match + offside_first, 5));
                    item.memory.push_back(w8(o.match + offside_second, 5));
                    append(item.memory, rows_of(side, std::uint8_t(side == 0 ? 5 - distance : 5 + distance), 3));
                    append(item.memory, draws(s, {first, 0, 1}, far_before));
                    add(std::move(item), "competition rating " + signed_text(rating) + " side " + num(side) + " distance " + num(distance) + " first draw " + num(first), outcome_offside);
                }
    // D. A passer: the candidate counts only if the passer stands in the goal area (0x10239d10, real), and then a draw and the distance
    // (0x1022e760, real) decide. The passer is a player of the other side, or of this one (skipped as a candidate); his column and row
    // take values in and out of the areas; the lines make the candidates' arms.
    for (const std::uint32_t side : {0u, 1u})
        for (const unsigned passer_side : {0u, 1u})
            for (const std::uint32_t column : {1u, 2u, 6u, 7u, 3u})
                for (const std::uint32_t row : {0u, 1u, 2u, 9u, 10u, 11u, 5u})
                    for (const std::uint32_t draw : {0u, 1u, 2u, 3u})
                        for (const int distance : {2, 1, 0, -1}) {
                            const auto passer = o.player(passer_side, 4);
                            auto item = call(side, side == 0 ? 3 : 9, side == 0 ? 7 : 2, passer);
                            item.memory = no_competition();
                            item.memory.push_back(w8(o.match + offside_first, 5));
                            item.memory.push_back(w8(o.match + offside_second, 5));
                            append(item.memory, rows_of(side, std::uint8_t(side == 0 ? 5 - distance : 5 + distance), 3));
                            item.memory.push_back(w8(passer + 0x105, column));
                            item.memory.push_back(w8(passer + 0x106, row));
                            item.memory.push_back(w8(passer + 0x19, 0));
                            append(item.memory, draws(s, {draw, 0, 0, 1, 0, 0, 1, 0}, far_before));
                            add(std::move(item), "passer of side " + num(passer_side) + " column " + num(column) + " row " + num(row) + " draw " + num(draw) + " side " + num(side) + " distance " + num(distance), outcome_passer);
                        }
    // E. Candidates that are off (a negative state byte) or the passer, and the lines' bytes at their extremes, over mixed rows: a
    // deterministic spread of rows, skills, draws and passers.
    std::uint32_t seed = 12345;
    const auto next = [&] { seed = seed * 1103515245u + 12345u; return seed >> 8; };
    for (unsigned n = 0; n < 700; ++n) {
        const std::uint32_t side = next() % 5 == 0 ? next() % 4 : next() % 2;
        const unsigned rows_side = std::uint8_t(side) == 1 ? 1 : 0;
        const std::uint32_t line_first = next() % 6, line_second = next() % 6;
        const std::uint32_t passer = next() % 3 == 0 ? o.player(next() % 2, next() % 20) : 0;
        auto item = call(side, next() % 12, next() % 12, passer);
        if (next() % 3) item.memory = no_competition(); else item.memory.push_back(w8(o.competition + 0x29, next() % 256));
        item.memory.push_back(w8(o.match + offside_first, line_first));
        item.memory.push_back(w8(o.match + offside_second, line_second));
        for (unsigned k = 0; k < 20; ++k) {
            const auto who = o.player(rows_side, k);
            item.memory.push_back(w8(who + 0x19, next() % 5 == 0 ? 0x80 + next() % 3 : 0));
            item.memory.push_back(w8(who + 0x106, std::uint8_t(side == 0 ? line_first : line_second) + next() % 7 - 3));
            item.memory.push_back(w8(who + 0x10a, next() % 4 == 0 ? next() % 256 : next() % 60));
        }
        if (passer) { item.memory.push_back(w8(passer + 0x105, next() % 9)); item.memory.push_back(w8(passer + 0x106, next() % 12)); }
        std::vector<std::uint32_t> values;
        for (unsigned k = 0; k < 40; ++k) values.push_back(next() % 3 == 0 ? next() % 4 : next() % 300);
        append(item.memory, draws(s, values, far_before));
        add(std::move(item), "mixed " + num(n), outcome_offside);
    }
    // F. The pool refilled before each draw: the cursor `before` samples from the end, with the arms that draw one, two or three times.
    for (const std::uint32_t side : {0u, 1u})
        for (const int distance : {2, 1, 0, -1})
            for (const std::uint32_t skill : {3u, 100u, 0xffu, 41u, 0x80u})
                for (std::uint32_t before = 0; before < 6; ++before)
                    for (const auto& values : std::vector<std::vector<std::uint32_t>>{{0, 0, 0}, {1, 17, 3}, {3, 0, 0}, {0, 5, 5}}) {
                        auto item = call(side, side == 0 ? 3 : 9, side == 0 ? 7 : 2, 0);
                        item.memory = no_competition();
                        item.memory.push_back(w8(o.match + offside_first, 5));
                        item.memory.push_back(w8(o.match + offside_second, 5));
                        append(item.memory, rows_of(side, std::uint8_t(side == 0 ? 5 - distance : 5 + distance), skill));
                        append(item.memory, draws(s, values, before));
                        item.answers = answer_refill;
                        add(std::move(item), "refill side " + num(side) + " distance " + num(distance) + " skill " + signed_text(skill) + " after " + num(before) + " samples draws " + num(values[0]) + "," + num(values[1]), outcome_offside);
                    }
    // G. The refill before the draws of a passer's candidate (the draw below 4) or of the competition.
    for (const std::uint32_t before : {0u, 1u, 2u, 3u}) {
        auto item = call(0, 3, 7, 0);
        item.memory.push_back(w8(o.competition + 0x29, 10));
        item.memory.push_back(w8(o.match + offside_first, 5));
        item.memory.push_back(w8(o.match + offside_second, 5));
        append(item.memory, rows_of(0, 3, 3));
        append(item.memory, draws(s, {1, 1, 0, 1, 0}, before));
        item.answers = answer_refill;
        add(std::move(item), "refill with a competition after " + num(before) + " samples", outcome_offside);
    }
    for (const std::uint32_t side : {0u, 1u})
        for (const std::uint32_t before : {0u, 1u, 2u})
            for (const std::uint32_t column : {1u, 2u, 6u, 7u, 3u})
                for (const std::uint32_t row : {0u, 1u, 2u, 9u, 10u, 11u, 5u}) {
                    const auto passer = o.player(1 - side, 4);
                    auto item = call(side, side == 0 ? 3 : 9, side == 0 ? 7 : 2, passer);
                    item.memory = no_competition();
                    item.memory.push_back(w8(o.match + offside_first, 5));
                    item.memory.push_back(w8(o.match + offside_second, 5));
                    append(item.memory, rows_of(side, side == 0 ? 3 : 7, 3));
                    item.memory.push_back(w8(passer + 0x105, column));
                    item.memory.push_back(w8(passer + 0x106, row));
                    append(item.memory, draws(s, {1, 1, 0, 1, 0}, before));
                    item.answers = answer_refill;
                    add(std::move(item), "refill with a passer of side " + num(1 - side) + " column " + num(column) + " row " + num(row) + " after " + num(before) + " samples", outcome_passer);
                }
    // H. The assertion path: the match pointer that puts the first side's rows at address 0. Every callee of the report and the exit are
    // answered (the original ends the game there); the rows are then read from the low addresses on both sides alike.
    for (const std::uint32_t side : {0u, 1u})
        for (const std::uint32_t passer : {0u, 0x2000u}) {
            // The lines at match + 0x7925 are read at 0x4809 (zero): a position above the line for the first side, below for the second.
            auto item = call(side, 3, side == 0 ? 7 : 0xff, passer);
            item.memory = no_competition();
            item.memory.push_back(w32(o.referee, 0u - rows_base));
            append(item.memory, draws(s, {0, 1, 0}, far_before));
            item.answers = answer_assertion;
            // The report's callees read the match at the end of the address space (the pending restart at match + 0x30dc is 0xffffffc0), and
            // the rows start at 0: both pages mapped, zero.
            item.setup = [](State& state) { state.memory.map(0, 0x10000); state.memory.map(0xffff0000u, 0x10000); };
            add(std::move(item), "assertion side " + num(side) + (passer ? " with a passer" : ""), outcome_offside);
        }
    // I. The pending restart the first callee (MATCH_ENG 0x101d5880, real) asks about: none pending, a pending player of either side, a holder.
    for (const std::uint32_t pending : {0u, o.player(0, 3), o.player(1, 2)})
        for (const std::uint32_t holder : {0u, o.player(0, 3), o.player(1, 2)})
            for (const std::uint32_t side : {0u, 1u}) {
                auto item = call(side, side == 0 ? 3 : 9, side == 0 ? 7 : 2, 0);
                item.memory = no_competition();
                item.memory.push_back(w8(o.match + 0x30dc, 1));
                item.memory.push_back(w32(o.match + 0x30e4, pending));
                item.memory.push_back(w32(o.match + 0xe000, holder));
                item.memory.push_back(w8(o.match + offside_first, 5));
                item.memory.push_back(w8(o.match + offside_second, 5));
                append(item.memory, rows_of(side, side == 0 ? 4 : 6, 0));
                append(item.memory, draws(s, {0, 0, 0}, far_before));
                add(std::move(item), "pending " + hex_address(pending) + " holder " + hex_address(holder) + " side " + num(side), outcome_offside);
            }
    // J. The unit's table of doubles changed (TOC -0x5264: 65535.0 at +0, the bias at +8, the exponent 3.0 at +0x30, the zero at +0x50, the
    // 25.0 at +0xb0): the power draw's zero test, a NaN or infinite total, a total past the word's range (fctiwz saturates and sets the
    // invalid bits), the scale 0 (fdiv by zero), over the skills and the draws, so FPSCR is compared where it changes.
    const auto constants = toc(s, -0x5264);
    struct Double { const char* name; std::uint32_t high, low; };
    const Double doubles[] = {{"0", 0, 0}, {"1", 0x3ff00000, 0}, {"2", 0x40000000, 0}, {"-1", 0xbff00000, 0}, {"nan", 0x7ff80000, 0}, {"inf", 0x7ff00000, 0},
                              {"-inf", 0xfff00000, 0}, {"1e10", 0x4202a05f, 0x20000000}, {"-1e10", 0xc202a05f, 0x20000000}, {"25", 0x40390000, 0}, {"-25", 0xc0390000, 0}};
    for (const std::uint32_t offset : {0x00u, 0x08u, 0x30u, 0x50u, 0xb0u})
        for (const auto& value : doubles)
            for (const std::uint32_t side : {0u, 1u})
                for (const std::uint32_t skill : {0u, 3u, 0x80u, 0x7fu})
                    for (const auto& pair : std::vector<std::vector<std::uint32_t>>{{0, 0, 1}, {1, 7, 1}, {65535, 3, 4}}) {
                        auto item = call(side, side == 0 ? 3 : 9, side == 0 ? 7 : 2, 0);
                        item.memory = no_competition();
                        item.memory.push_back(w32(constants + offset, value.high));
                        item.memory.push_back(w32(constants + offset + 4, value.low));
                        item.memory.push_back(w8(o.match + offside_first, 5));
                        item.memory.push_back(w8(o.match + offside_second, 5));
                        append(item.memory, rows_of(side, side == 0 ? 4 : 6, skill));
                        append(item.memory, draws(s, pair, far_before));
                        add(std::move(item), "constant +" + ce::hex(offset) + " = " + value.name + " side " + num(side) + " skill " + signed_text(skill) + " draws " + num(pair[0]) + "," + num(pair[1]), outcome_offside);
                    }
    // R. At a snapshot of a real call (pc 0x10222290): the call itself as the game made it, over the draws and the real rows, then with
    // the registers' side and passer swapped for the other values; the match's own lines, rows and skills stand.
    if (s.pc == 0x10222290) {
        const auto side = reg(s, 4), line = reg(s, 5), position = reg(s, 6), passer = reg(s, 7);
        std::uint32_t real_seed = 777;
        const auto draw_next = [&] { real_seed = real_seed * 1103515245u + 12345u; return real_seed >> 8; };
        for (unsigned n = 0; n < 1200; ++n) {
            auto item = call(side, line, position, passer);
            if (n % 4 == 1) item.registers[1].second = side ^ 1;
            if (n % 4 == 2) item.registers[4].second = 0;
            if (n % 4 == 3) { item.registers[2].second = draw_next() % 14; item.registers[3].second = draw_next() % 14; }
            std::vector<std::uint32_t> values;
            for (unsigned k = 0; k < 44; ++k) values.push_back(draw_next() % 3 == 0 ? draw_next() % 4 : draw_next() % 700);
            append(item.memory, draws(s, values, n % 5 == 0 ? 3 : far_before));
            if (n % 5 == 0) item.answers = answer_refill;
            add(std::move(item), "real call " + num(n), outcome_offside);
        }
    }
}


// ---- 0x1021c260, the foul judgement ------------------------------------------------------------------------------------------
// The call's objects: the referee (and its match and competition), the actor and target players, and the three bytes it writes (in
// the harness's scratch area, which both sides map). Outcome classes (indexes into `outcomes`): 100 + 2 * body + (result != 0) for
// the 19 case bodies (`foul_bodies`, 19 = the default), 140 + the strictness change class (-250, +200, +175, +25, none, other), 150 + 0/1/2
// for the answers 0, 1, 7.
constexpr unsigned outcome_foul = 100, outcome_strictness = 140, outcome_answer = 150;
constexpr std::int8_t foul_bodies[] = {42, 43, 44, 45, 46, 47, 95, 96, 97, 48, 49, 50, 35, 12, 36, 21, 41, 1, 19};
unsigned foul_body_index(std::uint32_t contact) {
    const auto kind = std::int8_t(contact);
    const auto at = [&](std::int8_t value) { return unsigned(std::find(std::begin(foul_bodies), std::end(foul_bodies), value) - std::begin(foul_bodies)); };
    if (kind == 56) return at(21);
    if (kind == 33 || kind == 34) return at(19);
    return at(kind);  // 19 for no body (the default)
}
struct Foul {
    std::uint32_t referee, match, competition, actor, target;
    std::uint32_t kind_out = guest_scratch + 0x100, harm_out = guest_scratch + 0x104, hurt_out = guest_scratch + 0x108;
    static constexpr std::uint32_t guest_scratch = ce::scratch_base;
};
std::function<bool(State&)> foul_outcome(const Foul& f, std::uint32_t contact, std::uint32_t before_strictness) {
    return [f, contact, before_strictness](State& s) {
        const auto result = guest::Cpu(s).r(3);
        const auto change = std::int32_t(std::int16_t(std::uint16_t(s.memory.read<2>(f.referee + 8)) - before_strictness));
        const unsigned klass = change == -250 ? 0 : change == 200 ? 1 : change == 175 ? 2 : change == 25 ? 3 : change == 0 ? 4 : 5;
        const unsigned answer = result == 0 ? 0 : result == 1 ? 1 : result == 7 ? 2 : 3;
        count_outcome(outcome_foul + 2 * foul_body_index(contact) + (result != 0));
        count_outcome(outcome_strictness + klass);
        count_outcome(outcome_answer + answer);
        if (klass >= 5 || answer >= 3) std::fprintf(stderr, "foul outcome: result %u change %d (before %x, after %x)\n", result, change, before_strictness, unsigned(std::uint16_t(s.memory.read<2>(f.referee + 8))));
        return klass < 5 && answer < 3;
    };
}

void foul_cases(State& s, Emit& emit, const Foul& f) {
    const auto strictness = std::uint16_t(s.memory.read<2>(f.referee + 8));
    const PoolCells pool(s);
    const std::uint32_t far_before = std::min<std::uint32_t>(200, (r32(s, pool.end_cell) - toc(s, -0x7b8c)) / 2 - 4);
    using Memory = std::vector<ce::Write>;
    const auto append = [](Memory& to, const Memory& more) { to.insert(to.end(), more.begin(), more.end()); };
    const auto call = [&](std::uint32_t contact, std::uint32_t passed) {
        Case item{.registers = {{3, f.referee}, {4, f.actor}, {5, f.target}, {6, contact}, {7, passed}, {8, f.kind_out}, {9, f.harm_out}, {10, f.hurt_out}},
                  .memory = {w8(f.kind_out, 0xee), w8(f.harm_out, 0xdd), w8(f.hurt_out, 0xcc)}};
        return item;
    };
    const auto add = [&](Case item, const std::string& label) {
        auto before = std::uint32_t(strictness);  // the strictness the case starts from
        for (const auto& write : item.memory) if (write.size == 2 && write.address == f.referee + 8) before = write.value;
        item.verify = foul_outcome(f, item.registers[3].second, before);
        emit.add(0x1021c260, std::move(item), label);
    };
    std::uint32_t seed = 4242;
    const auto next = [&] { seed = seed * 1103515245u + 12345u; return seed >> 8; };
    const auto pick = [&](std::initializer_list<std::uint32_t> values) { return *(values.begin() + next() % values.size()); };
    // A byte biased to the values the routine compares with, else any.
    const auto byte_of = [&](std::initializer_list<std::uint32_t> special) { return next() % 3 ? pick(special) : next() % 256; };
    // The draws' values: each draw is (sample + salt) modulo its bound, so 0 passes every zero test and a multiple of a modulus 0 passes it.
    const auto draw_values = [&](unsigned count) {
        std::vector<std::uint32_t> values;
        for (unsigned k = 0; k < count; ++k) values.push_back(next() % 5 < 2 ? 0 : next() % 3 == 0 ? next() % 400 : pick({1, 2, 3, 5, 7, 11, 13, 17}));
        return values;
    };
    // A random world around the call: the competition's fields, the match's level and bands, the actor's and target's bytes. `shape`
    // 0 changes few things (the real values stand), 1 more, 2 everything.
    const auto scenario = [&](unsigned shape) {
        Memory memory;
        const auto put8 = [&](std::uint32_t at, std::uint32_t v) { memory.push_back(w8(at, v)); };
        if (next() % 5 == 0 && shape) memory.push_back(w32(f.referee + 4, 0));
        else if (shape) {
            put8(f.competition + 0x24, byte_of({0, 1, 0x31, 0x32, 0x33, 0x7f, 0x80, 0xff}));
            put8(f.competition + 0x25, byte_of({0, 1, 2, 3, 4, 5, 9, 10, 11, 17, 18, 19, 20, 21, 0x7f, 0x80, 0xff}));
            put8(f.competition + 0x27, byte_of({0, 1, 0xfa, 0xf9, 0xfb, 0x7f, 0x80, 0xff}));
            put8(f.competition + 0x28, byte_of({0, 1, 0xf1, 0xf0, 0xef, 0x80, 0x7f, 0xff}));
        }
        if (shape) {
            memory.push_back(w16(f.match + 0x7948, pick({0, 54, 55, 65, 66, 109, 110, 164, 165, 0xffff, 0xffe9, 0x7fff, 0x8000, next() & 0xffff})));
            for (unsigned band = 0; band < 2; ++band) put8(f.match + 0xe049 + 0x36 * band, byte_of({0, 1, 4, 5, 6, 7, 8, 9, 0xff}));
            for (unsigned idx = 0; idx < 3; ++idx) put8(f.match + 0x1c6 + idx, next() % 256);
            put8(f.actor + 0x14, byte_of({0, 1, 2, 3, 7, 10, 50, 255}));
            put8(f.actor + 0x24, byte_of({0, 1, 0xff}));
            put8(f.actor + 0x27, next() % 8 ? next() % 2 : next() % 4);
            put8(f.actor + 0x105, next() % 9);
            put8(f.actor + 0x106, next() % 13);
            put8(f.target + 0x19, next() % 14);
            memory.push_back(w16(f.actor + 0x32, next() & 0xffff));
            memory.push_back(w16(f.target + 0x32, next() & 0xffff));
            put8(f.target + 0x102, next() % 256);
            memory.push_back(w32(f.target + 0x1ac, pick({f.actor, 0, f.target, f.referee})));
            const auto record = r32(s, f.target + 0x6c);
            if (record) put8(record + 0x68, byte_of({0, 1, 2, 5, 6, 9, 10, 0x80, 0xff, 100, 127}));
        }
        if (shape > 1 && next() % 3 == 0) memory.push_back(w16(f.referee + 8, pick({0, 0x7fff, 0x8000, 0xffff, 0x7f50, 0x8050, 0xff06, next() & 0xffff})));
        return memory;
    };
    // A. Every contact value (a signed byte: 0..127 and the negative ones, which the default takes), over a few worlds and draws.
    for (std::uint32_t contact = 0; contact < 256; ++contact)
        for (unsigned n = 0; n < 6; ++n) {
            auto item = call(contact, n % 2 ? 0x6c : next() % 256);
            if (n) append(item.memory, scenario(n % 3));
            append(item.memory, draws(s, draw_values(12), n == 5 ? 3 : far_before));
            if (n == 5) item.answers = answer_refill;
            add(std::move(item), "contact " + num(contact) + " world " + num(n));
        }
    // B. The wider register values (the routine reads its fourth argument's low byte for the switch and the whole word for the callee).
    for (const std::uint32_t contact : {0x100u, 0x12au, 0x1ffu, 0x80000000u, 0xffffff2au, 0xffffff80u, 0x7fffffffu, 0xffffffffu, 0x00010015u, 0x0201000cu})
        for (unsigned n = 0; n < 8; ++n) {
            auto item = call(contact, 0xffffff6cu);
            append(item.memory, scenario(1 + n % 2));
            append(item.memory, draws(s, draw_values(12), far_before));
            add(std::move(item), "wide contact " + ce::hex(contact) + " world " + num(n));
        }
    // C. The case bodies (and the kinds that share them): many worlds and draws each, with the refill answered in some.
    for (const std::uint32_t contact : {42u, 43u, 44u, 45u, 46u, 47u, 95u, 96u, 97u, 48u, 49u, 50u, 35u, 12u, 36u, 21u, 56u, 41u, 1u, 19u, 33u, 34u})
        for (unsigned n = 0; n < 900; ++n) {
            auto item = call(contact, n % 3 == 0 ? 0x6c : n % 3 == 1 ? 0 : next() % 256);
            append(item.memory, scenario(n % 7 == 0 ? 0 : n % 2 + 1));
            const auto before = n % 9 == 8 ? next() % 6 : far_before;
            append(item.memory, draws(s, draw_values(14), before));
            if (before != far_before) item.answers = answer_refill;
            add(std::move(item), "body " + num(contact) + " world " + num(n));
        }
    // D. The strictness at the extremes (the halfword wraps), with every body, no competition and the real one.
    for (const std::uint32_t value : {0u, 1u, 0x7fffu, 0x8000u, 0x8001u, 0xffffu, 0xff06u, 0x7f51u, 0x8051u})
        for (const std::uint32_t contact : {42u, 21u, 41u, 0x2au, 0xcu, 0x15u, 0x2eu, 19u})
            for (unsigned n = 0; n < 6; ++n) {
                auto item = call(contact, 0x6c);
                append(item.memory, scenario(1));
                item.memory.push_back(w16(f.referee + 8, value));
                append(item.memory, draws(s, draw_values(12), far_before));
                add(std::move(item), "strictness " + ce::hex(value) + " contact " + num(contact) + " world " + num(n));
            }

    // E. The entry's gates: no match (the referee's first word), and the pending restart the first callee (MATCH_ENG 0x101d5880, real) asks about.
    for (const std::uint32_t contact : {42u, 0u}) {
        auto item = call(contact, 0x6c);
        item.memory.push_back(w32(f.referee, 0));
        add(std::move(item), "no match contact " + num(contact));
    }
    for (const std::uint32_t pending : {0u, f.actor, f.target})
        for (const std::uint32_t holder : {0u, f.actor})
            for (const std::uint32_t contact : {42u, 0x15u}) {
                auto item = call(contact, 0x6c);
                item.memory.push_back(w8(f.match + 0x30dc, 1));
                item.memory.push_back(w32(f.match + 0x30e4, pending));
                item.memory.push_back(w32(f.match + 0xe000, holder));
                append(item.memory, draws(s, draw_values(12), far_before));
                add(std::move(item), "pending " + hex_address(pending) + " holder " + hex_address(holder) + " contact " + num(contact));
            }
    // F. The fixture rules (FRIENDLY.CPP, run for real or answered): no fixture, no record, no rules object, and the answer that counts the
    // match as a friendly.
    const auto fixture = r32(s, f.match + 0x3118), rules_cell = toc(s, -0x7b54);
    for (unsigned n = 0; n < 120; ++n) {
        const auto contact = pick({42u, 44u, 45u, 46u, 21u, 41u, 1u, 19u, 96u, 0u});
        auto item = call(contact, 0x6c);
        append(item.memory, scenario(1 + n % 2));
        switch (n % 5) {
        case 0: item.memory.push_back(w32(f.match + 0x3118, 0)); break;
        case 1: if (fixture) item.memory.push_back(w32(fixture + 0x14, 0)); break;
        case 2: item.memory.push_back(w32(rules_cell, 0)); break;
        default: item.answers = {{0x10494d20, n % 5 == 3 ? 1u : 0u}}; break;
        }
        append(item.memory, draws(s, draw_values(14), far_before));
        add(std::move(item), "fixture rules " + num(n % 5) + " contact " + num(contact) + " world " + num(n));
    }
    // G. No target (page 0 mapped and zero on both sides: the target's words read as 0): the detours and the skill bands look for it.
    for (const std::uint32_t contact : {44u, 47u, 96u, 36u, 19u, 33u, 34u, 46u, 21u, 56u, 42u, 0u})
        for (unsigned n = 0; n < 40; ++n) {
            auto item = call(contact, n % 2 ? 0x6c : 0);
            item.registers[2].second = 0;
            item.setup = [](State& state) { state.memory.map(0, 0x10000); };
            append(item.memory, scenario(n % 2 + 1));
            append(item.memory, draws(s, draw_values(14), far_before));
            add(std::move(item), "no target contact " + num(contact) + " world " + num(n));
        }
    // H. A low or a high modifier (f31 at its limits 0.1 and 10: the gates' bounds at their extremes; the divided gate of 1 reaches 1e5, past 0xffff).
    for (const std::uint32_t contact : {42u, 43u, 44u, 45u, 46u, 47u, 95u, 96u, 97u, 48u, 49u, 50u, 35u, 12u, 36u, 21u, 41u, 1u, 19u})
        for (unsigned n = 0; n < 160; ++n) {
            auto item = call(contact, n % 3 ? 0x6c : 0);
            append(item.memory, scenario(1));
            const bool low = n % 2 == 0;
            item.memory.push_back(w8(f.competition + 0x25, low ? pick({0xf0u, 0x80u, 0xe0u, 0xf8u, 0u}) : pick({0x7fu, 0x64u, 0x50u})));
            item.memory.push_back(w8(f.competition + 0x27, pick({0u, 2u, 0x7fu})));
            for (unsigned idx = 0; idx < 3; ++idx) item.memory.push_back(w8(f.match + 0x1c6 + idx, low ? pick({0u, 0u, 0x80u}) : 0x7f));
            std::vector<std::uint32_t> values;
            for (unsigned k = 0; k < 16; ++k) values.push_back(pick({0, 1, 65534, 65535, 65536, 131069, 14, 15, 99, 1000, 655349, next() % 100000}));
            append(item.memory, draws(s, values, far_before));
            add(std::move(item), std::string(low ? "low" : "high") + " modifier contact " + num(contact) + " world " + num(n));
        }
    // J. The pool refilled before each draw of a body (the generator answered): k samples before the end, so the k-th draw of the path
    // refills. The call trace shows the site of each refill (run filtered by "refill body <contact> ": 28 cases per contact).
    for (const std::uint32_t contact : {42u, 43u, 44u, 45u, 46u, 47u, 95u, 96u, 97u, 48u, 49u, 50u, 35u, 12u, 36u, 21u, 41u, 1u, 19u})
        for (unsigned k = 0; k < 14; ++k)
            for (unsigned world = 0; world < 2; ++world) {
                auto item = call(contact, 0x6c);
                // The first world makes every gate and body draw (values chosen to pass: 0 at the gates of the scaled rows, a non-multiple at the others).
                append(item.memory, scenario(1));
                item.memory.push_back(w16(f.referee + 8, 5000));
                std::vector<std::uint32_t> values;
                for (unsigned n = 0; n < 16; ++n) values.push_back(world == 0 ? (n % 3 == 0 ? 0u : 7u + n) : (n % 2 ? 1u : 0u));
                append(item.memory, draws(s, values, k));
                item.answers = answer_refill;
                add(std::move(item), "refill body " + num(contact) + " k " + num(k) + " world " + num(world));
            }
    // I. The unit's table of doubles changed (the gates' constants, the exponent 1.5, the bias, the scale, the zero): zero gates (f30 = 0.0), NaN
    // and infinite bounds, bounds past the word and bounds whose scaled draw reaches the cap.
    {
        const auto constants = toc(s, -0x5264);
        struct Double { const char* name; std::uint32_t high, low; };
        const Double doubles[] = {{"0", 0, 0}, {"1", 0x3ff00000, 0}, {"-1", 0xbff00000, 0}, {"nan", 0x7ff80000, 0}, {"inf", 0x7ff00000, 0}, {"-inf", 0xfff00000, 0},
                                  {"1e10", 0x4202a05f, 0x20000000}, {"-1e10", 0xc202a05f, 0x20000000}, {"6553500", 0x4158fff0, 0}, {"-6553500", 0xc158fff0, 0},
                                  {"1e7", 0x416312d0, 0}, {"100000", 0x40f86a00, 0}, {"0.5", 0x3fe00000, 0}, {"65535", 0x40efffe0, 0}};
        for (const std::uint32_t offset : {0x00u, 0x08u, 0x10u, 0x18u, 0x20u, 0x28u, 0x30u, 0x38u, 0x40u, 0x48u, 0x50u, 0x58u, 0x68u, 0x70u, 0x78u, 0x80u, 0x88u, 0x90u, 0x98u, 0xa0u, 0xa8u})
            for (const auto& value : doubles)
                for (unsigned n = 0; n < 3; ++n) {
                    static constexpr std::uint32_t contacts[] = {42, 44, 45, 47, 49, 35, 41, 1, 19, 21, 0x2a, 0xc, 43, 97, 12};
                    const auto contact = contacts[next() % std::size(contacts)];
                    auto item = call(contact, 0x6c);
                    append(item.memory, scenario(1));
                    item.memory.push_back(w32(constants + offset, value.high));
                    item.memory.push_back(w32(constants + offset + 4, value.low));
                    std::vector<std::uint32_t> values;
                    for (unsigned k = 0; k < 16; ++k) values.push_back(pick({0, 1, 65534, 65535, 14, 99, 655349, 3, 5, next() % 1000}));
                    append(item.memory, draws(s, values, far_before));
                    add(std::move(item), "constant +" + ce::hex(offset) + " = " + value.name + " contact " + num(contact) + " world " + num(n));
                }
    }
}

// At the play state (a call of the foul decision) the foul judgement's objects are the decision's referee and actor, and the target the
// first player of the other side.
Foul play_foul(State& s) {
    const auto referee = reg(s, 3), actor = reg(s, 4), match = r32(s, referee);
    const std::uint32_t other = (std::uint32_t(s.memory.read<1>(actor + 0x27)) & 1) ^ 1;
    return Foul{referee, match, r32(s, referee + 4), actor, match + rows_base + other * side_size + 3 * row_start};
}

void cases(State& s, std::vector<Case>& out) {
    Emit emit{out};
    if (s.pc == 0x1021b020) { emit.referee = reg(s, 3); setup_cases(s, emit); }
    else if (s.pc == 0x1021b860) { emit.referee = reg(s, 3); emit.strictness = std::uint16_t(s.memory.read<2>(emit.referee + 8)); play_cases(s, emit); offside_cases(s, emit); foul_cases(s, emit, play_foul(s)); }
    else if (s.pc == 0x10222290) offside_cases(s, emit);
    else if (s.pc == 0x1021c260) {
        const auto referee = reg(s, 3);
        emit.referee = referee;
        foul_cases(s, emit, Foul{referee, r32(s, referee), r32(s, referee + 4), reg(s, 4), reg(s, 5)});
    }
    else if (s.pc != 0x1029e9e0 && s.pc != 0x1029f920 && s.pc != 0x10433da0 && s.pc != 0x10433080 && s.pc != 0x1021bec0 && s.pc != 0x10221e00 && s.pc != 0x10223100) std::cerr << "match readers: the state's entry " << hex_address(s.pc) << " is no snapshot point of this checker\n";
}
const bool registered = [] {
    registry.blocks.emplace_back("match official", cases);
    return true;
}();

bool family_code(std::uint32_t address) {
    return (address >= 0x1021b010 && address < 0x10223894) || (address >= 0x1029e610 && address < 0x102a1064) || (address >= 0x10432540 && address < 0x10435878);
}
// The family spans MATCH_OFFICIAL.CPP's, MATCH_STATS.CPP's and WEATHER.CPP's routines: each adapter answers for its own.
bool lists_any(std::uint32_t entry) { return match_official_lists(entry) || match_stats_lists(entry) || weather_lists(entry); }
bool code_any(std::uint32_t address) { return match_official_code(address) || match_stats_code(address) || weather_code(address); }
std::uint32_t end_of_any(std::uint32_t entry) {
    return match_official_lists(entry) ? match_official_end(entry) : match_stats_lists(entry) ? match_stats_end(entry) : weather_end(entry);
}
unsigned results_any(std::uint32_t entry) {
    return match_official_lists(entry) ? match_official_results(entry) : match_stats_lists(entry) ? match_stats_results(entry) : weather_results(entry);
}
std::vector<std::uint32_t> entries_any() {
    auto entries = match_official_entries();
    for (const auto& more : {match_stats_entries(), weather_entries()}) entries.insert(entries.end(), more.begin(), more.end());
    return entries;
}
std::vector<std::uint32_t> production_entries_any() {
    auto entries = match_official_production_entries();
    for (const auto& more : {match_stats_production_entries(), weather_production_entries()}) entries.insert(entries.end(), more.begin(), more.end());
    return entries;
}
void run_original_any(State& s, std::uint32_t entry) {
    (match_official_lists(entry) ? match_official_run_original : match_stats_lists(entry) ? match_stats_run_original : weather_run_original)(s, entry);
}
void run_rewrite_any(State& s, std::uint32_t entry) {
    (match_official_lists(entry) ? match_official_run_rewrite : match_stats_lists(entry) ? match_stats_run_rewrite : weather_run_rewrite)(s, entry);
}
void print_case_counts(const std::vector<Case>& all) {
    std::map<std::uint32_t, unsigned> per_entry;
    for (const auto& item : all) ++per_entry[item.entry];
    std::cout << "cases by entry:";
    for (const auto entry : entries_any()) std::cout << ' ' << std::hex << entry << std::dec << '=' << per_entry[entry];
    std::cout << '\n';
}

// Entries whose r4-r10 at return no caller reads (tools/register_contract.py --after): the clear and ordinary constructors, the Random (its
// callers read r3) and the decision (its caller reads none).
// MATCH_STATS' entry after a match, the store, the record build and the comparator: their callers (the match day, the store and the sort) read
// only r3 (tools/register_contract.py --after: the store's callers read none; the sort reads r3 after its comparator).
// The index's load (its one caller, the constructor, reads r3 only) and save (its caller reads nothing).
constexpr std::uint32_t volatile_free[] = {0x1021b010, 0x1021b020, 0x1021b2a0, 0x1021b860, 0x1021bec0, 0x1021c260, 0x10221e00, 0x10222290, 0x10223100, 0x1029e9e0, 0x1029eec0, 0x1029f920, 0x102a0f80,
                                           0x102a07b0, 0x102a0bd0,
                                           // WEATHER: the zone value (its callers are 0x10433410's own, which read r3) and the postponement decision (its callers read r3).
                                           0x104339b0, 0x10433da0,
                                           // WEATHER's set-up, texts and news (tools/register_contract.py --after): the destructor, the load, the season parser, the condition text, the
                                           // posters and the news item texts have no volatile reader after them.
                                           0x10432690, 0x10432710, 0x10432ea0, 0x10434eb0, 0x10434fd0, 0x104353f0, 0x10435100, 0x10435520};
// The destructor's caller (0x101d3ed4) reads r7-r10 after it (the callee delete leaves them). The bucket's only caller, the store, reads r6-r10 after
// it: its seek reaches the file layer's imports with the registers the bucket left (r6 and r7 the cells it loaded, r8 the first manager's id, r9
// and r10 the callee's), which the import contract compares.
// MATCH_STATS' lifecycle (tools/register_contract.py --after, the callers outside the unit): the constructor and the destructor leave r5-r10 read (SETUP
// spills them), the slot query r5-r10 (screens), the record reader r6-r10, the fixture lookup r9-r10.
// WEATHER (tools/register_contract.py --after): the daily drift's caller reads r5-r10 (the string copy after it, through its import), the weather of a fixture's
// callers read r6-r10 (the screens' text routine, through its imports) and the pitch code's the same.
constexpr ce::VolatileRead volatile_read[] = {{0x1021b820, 0x78}, {0x1029f320, 0x7c}, {0x1029e610, 0x7e}, {0x1029e970, 0x7e}, {0x1029eb20, 0x7e}, {0x1029ec40, 0x7c},
                                              {0x1029f600, 0x60}, {0x10433080, 0x7e}, {0x10433410, 0x7c}, {0x10434ad0, 0x7c},
                                              // The constructor's callers read r5-r10, the region parser's (the load's) r3 and r7-r10 and the weather text's callers r6-r10.
                                              {0x10432540, 0x7e}, {0x10432d90, 0x78}, {0x10433b80, 0x7c}};
// Other units' C++ the rewrite calls typed: {the original's return address, callee}.
constexpr std::pair<std::uint32_t, std::uint32_t> typed_sites[] = {
    {0x1021b8a4, 0x101d5880}, {0x1021b8c0, 0x101e3d50}, {0x1021b8d4, 0x10239d10}, {0x1021ba78, 0x10239d10},
    // 0x10222290: the pending restart, the players ahead, the goal area, and the unit's own Random at the scaled arms' second level.
    {0x102222dc, 0x101d5880}, {0x10222390, 0x101ee680}, {0x102225d4, 0x10239d10},
    {0x1022278c, 0x1021b2a0}, {0x10222984, 0x1021b2a0}, {0x10222cc8, 0x1021b2a0}, {0x10222ec0, 0x1021b2a0},
    // 0x1021c260: the pending restart, the goal area, the side, the role, the protected action, the intensity and the response, and the
    // unit's Random at the double-form draws' second level (and the prefix's register draw).
    {0x1021c2d4, 0x101d5880},
    {0x1021c4d0, 0x10239d10}, {0x1021c4e4, 0x10239d10}, {0x1021c67c, 0x10239d10}, {0x1021c690, 0x10239d10}, {0x1021c73c, 0x10239d10},
    {0x1021c8bc, 0x1021b2a0}, {0x1021c9bc, 0x10283690}, {0x1021d050, 0x1021b2a0}, {0x1021d4f4, 0x1021b2a0}, {0x1021d9ac, 0x1021b2a0},
    {0x1021dd50, 0x1021b2a0}, {0x1021dde0, 0x10239d10}, {0x1021e268, 0x1021b2a0}, {0x1021e2fc, 0x10289560}, {0x1021e79c, 0x1021b2a0},
    {0x1021eb40, 0x1021b2a0}, {0x1021ee80, 0x1021b2a0}, {0x1021f224, 0x1021b2a0}, {0x1021f564, 0x1021b2a0}, {0x1021f8a4, 0x1021b2a0},
    {0x1021fbe4, 0x1021b2a0}, {0x1021ff18, 0x1021b2a0}, {0x10220128, 0x10239d10}, {0x1022025c, 0x1021b2a0}, {0x10220648, 0x1021b2a0},
    {0x10220978, 0x1021b2a0}, {0x10220ca8, 0x1021b2a0}, {0x1022103c, 0x1021b2a0}, {0x102210d0, 0x10289560}, {0x1022154c, 0x1021b2a0},
    {0x102219e4, 0x1021b2a0}, {0x10221d58, 0x101ee530}, {0x10221da0, 0x102865a0}, {0x10221db0, 0x10286650}, {0x10221dd4, 0x10286650},
    // The discipline routines: the position test, the side and the goal area (the single actor's and the contact's strict branches).
    {0x1021bf5c, 0x101e3d50}, {0x1021c018, 0x10283690}, {0x1021c024, 0x10239d10}, {0x10221fb0, 0x10283690}, {0x10221fbc, 0x10239d10},
    // MATCH_STATS: the entry after a match calls the record build and the store, the store calls the bucket.
    {0x1029eacc, 0x1029f920}, {0x1029eb08, 0x1029eec0}, {0x1029f174, 0x1029f320},
    // The constructor calls the index's load.
    {0x1029e75c, 0x102a07b0},
    // WEATHER: the postponement decision calls the weather of a fixture, which calls the zone value at nine places.
    {0x104340d4, 0x10433410},
    {0x10433770, 0x104339b0}, {0x104337b4, 0x104339b0}, {0x104337d4, 0x104339b0}, {0x104337f4, 0x104339b0}, {0x10433814, 0x104339b0},
    {0x10433834, 0x104339b0}, {0x10433854, 0x104339b0}, {0x10433874, 0x104339b0}, {0x10433884, 0x104339b0},
    // WEATHER's set-up: the constructor calls the load, the load the region parser and that the season parser four times.
    {0x1043266c, 0x10432710}, {0x104329d0, 0x10432d90}, {0x10432e08, 0x10432ea0}, {0x10432e28, 0x10432ea0}, {0x10432e48, 0x10432ea0}, {0x10432e68, 0x10432ea0}};
}

int main(int argc, char** argv) {
    static const ce::Family family{
        .binary = "cm-match-readers-checks",
        .description = "match reader",
        .env_prefix = "CM_MATCH_READERS",
        .routines_file = "match_official_routines.inc, match_stats_routines.inc and weather_routines.inc",
        .family_code = family_code,
        .routine_count = 38,
        .lists = lists_any,
        .code = code_any,
        .end_of = end_of_any,
        .results = results_any,
        .entries = entries_any,
        .production_entries = production_entries_any,
        .run_original = run_original_any,
        .run_rewrite = run_rewrite_any,
        .set_declining = [](bool declining) { match_official_declining = declining; match_stats_declining = declining; weather_declining = declining; },
        .volatile_free = volatile_free,
        .volatile_read = volatile_read,
        .accepted = {},
        .typed_sites = typed_sites,
        .registry = &registry,
        .prepare_world = prepare_world,
        .print_case_counts = print_case_counts,
    };
    const int code = ce::run_checks(argc, argv, family);
    cm::aot::match_readers_checks::print_discipline_outcomes();
    cm::aot::match_readers_checks::print_stats_outcomes();
    cm::aot::match_readers_checks::print_index_outcomes();
    cm::aot::match_readers_checks::print_weather_outcomes();
    cm::aot::match_readers_checks::print_weather_setup_outcomes();
    std::cout << "outcome classes (setup: strictness 5000 7750 7250 6750 6250 5750 5250 other):";
    for (unsigned n = 0; n < 8; ++n) std::cout << ' ' << outcomes[n];
    std::cout << "\ndecision outcomes (kind 0x24: no foul / foul, change none -250 +175 other; then kind 0x25):";
    for (unsigned n = 8; n < 24; ++n) std::cout << (n == 16 ? " |" : "") << ' ' << outcomes[n];
    std::cout << "\noffside outcomes (side 0: no player / player x change none -0x4b -0x19 -0xf +0xf; side 1 the same; other):";
    for (unsigned n = 24; n < 45; ++n) std::cout << (n == 34 ? " |" : "") << (n == 44 ? " |" : "") << ' ' << outcomes[n];
    std::cout << "\npower draw succeeding at the first candidate (small +, small -, scaled +, scaled -): " << outcomes[45] << ' ' << outcomes[46] << ' ' << outcomes[47] << ' ' << outcomes[48]
              << "\nwith a passer (same classes):";
    for (unsigned n = 52; n < 73; ++n) std::cout << (n == 62 ? " |" : "") << (n == 72 ? " |" : "") << ' ' << outcomes[n];
    std::cout << "\nfoul judgement (per body 42 43 44 45 46 47 95 96 97 48 49 50 35 12 36 21 41 1 19 default: answered 0 / non-zero):";
    for (unsigned n = 0; n < 40; ++n) std::cout << (n % 2 ? '/' : ' ') << outcomes[outcome_foul + n];
    std::cout << "\nfoul strictness change (-250 +200 +175 +25 none): " << outcomes[outcome_strictness] << ' ' << outcomes[outcome_strictness + 1] << ' ' << outcomes[outcome_strictness + 2] << ' '
              << outcomes[outcome_strictness + 3] << ' ' << outcomes[outcome_strictness + 4] << "; answers 0 1 7: " << outcomes[outcome_answer] << ' ' << outcomes[outcome_answer + 1] << ' ' << outcomes[outcome_answer + 2] << '\n';
    return code;
}
