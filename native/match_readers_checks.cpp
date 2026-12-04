// cm-match-readers-checks: the match readers' C++ (MATCH_OFFICIAL.CPP today; MATCH_STATS.CPP and WEATHER.CPP join in later blocks)
// against their generated bodies, on the common harness (competition_engine_checks.hpp), compared under the native contract.
// The world is a runtime snapshot taken inside a real replay with `cm-world-replay CAPTURE --relax --snapshot-at 0xENTRY#N FILE`
// (the files under .local/benchmarks/world/match-states/): at the referee constructor's first dispatch (`setup`, ref-week) or at a
// call of the foul decision (`play`). Each case list reads the pointers the snapshot's registers hold (a real referee, match,
// competition and actor), so a snapshot yields the cases of the entries whose state it holds; none is fabricated.
// Cases of other families' routines are answered only where the rewrite also dispatches them (the pool's refill 0x1077b770, delete
// 0x107735a0); the typed callees (restart_still_valid, position_value_a, in_goal_area) run for real on both sides, driven by memory.
#include "competition_engine_checks.hpp"
#include "match_official_adapter.hpp"
#include "routine_check.hpp"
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
    void* shared = ::mmap(nullptr, 64 * sizeof(unsigned), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    if (shared == MAP_FAILED) throw std::runtime_error("mmap");
    return static_cast<unsigned*>(shared);
}();
void count_outcome(unsigned index) { __atomic_fetch_add(&outcomes[index], 1, __ATOMIC_SEQ_CST); }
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

ce::CaseRegistry registry;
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

void cases(State& s, std::vector<Case>& out) {
    Emit emit{out};
    if (s.pc == 0x1021b020) { emit.referee = reg(s, 3); setup_cases(s, emit); }
    else if (s.pc == 0x1021b860) { emit.referee = reg(s, 3); emit.strictness = std::uint16_t(s.memory.read<2>(emit.referee + 8)); play_cases(s, emit); }
    else std::cerr << "match readers: the state's entry " << hex_address(s.pc) << " is no snapshot point of this checker\n";
}
const bool registered = [] {
    registry.blocks.emplace_back("match official", cases);
    return true;
}();

bool family_code(std::uint32_t address) { return address >= 0x1021b010 && address < 0x10223894; }
void print_case_counts(const std::vector<Case>& all) {
    std::map<std::uint32_t, unsigned> per_entry;
    for (const auto& item : all) ++per_entry[item.entry];
    std::cout << "cases by entry:";
    for (const auto entry : match_official_entries()) std::cout << ' ' << std::hex << entry << std::dec << '=' << per_entry[entry];
    std::cout << '\n';
}

// Entries whose r4-r10 at return no caller reads (tools/register_contract.py --after): the clear and ordinary constructors, the Random (its
// callers read r3) and the decision (its caller reads none).
constexpr std::uint32_t volatile_free[] = {0x1021b010, 0x1021b020, 0x1021b2a0, 0x1021b860};
// The destructor's caller (0x101d3ed4) reads r7-r10 after it (the callee delete leaves them).
constexpr ce::VolatileRead volatile_read[] = {{0x1021b820, 0x78}};
// Other units' C++ the rewrite calls typed: {the original's return address, callee}.
constexpr std::pair<std::uint32_t, std::uint32_t> typed_sites[] = {
    {0x1021b8a4, 0x101d5880}, {0x1021b8c0, 0x101e3d50}, {0x1021b8d4, 0x10239d10}, {0x1021ba78, 0x10239d10}};
}

int main(int argc, char** argv) {
    static const ce::Family family{
        .binary = "cm-match-readers-checks",
        .description = "match reader",
        .env_prefix = "CM_MATCH_READERS",
        .routines_file = "match_official_routines.inc",
        .family_code = family_code,
        .routine_count = 5,
        .lists = match_official_lists,
        .code = match_official_code,
        .end_of = match_official_end,
        .results = match_official_results,
        .entries = match_official_entries,
        .production_entries = match_official_production_entries,
        .run_original = match_official_run_original,
        .run_rewrite = match_official_run_rewrite,
        .set_declining = [](bool declining) { match_official_declining = declining; },
        .volatile_free = volatile_free,
        .volatile_read = volatile_read,
        .accepted = {},
        .typed_sites = typed_sites,
        .registry = &registry,
        .prepare_world = prepare_world,
        .print_case_counts = print_case_counts,
    };
    const int code = ce::run_checks(argc, argv, family);
    std::cout << "outcome classes (setup: strictness 5000 7750 7250 6750 6250 5750 5250 other):";
    for (unsigned n = 0; n < 8; ++n) std::cout << ' ' << outcomes[n];
    std::cout << "\ndecision outcomes (kind 0x24: no foul / foul, change none -250 +175 other; then kind 0x25):";
    for (unsigned n = 8; n < 24; ++n) std::cout << (n == 16 ? " |" : "") << ' ' << outcomes[n];
    std::cout << '\n';
    return code;
}
