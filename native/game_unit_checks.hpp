#pragma once
// The GAME.CPP checker's case lists. A block adds a `game_unit_checks_<block>.cpp`
// with GAME_UNIT_CASES blocks; the checker runs each case's call as the original and as
// the C++ in forked children from a real state (a career with --world), then the same call with
// mutated inputs (values the original actually read), and compares all the game can observe.
// Pointers and states come from the real game, never fabricated.
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace cm::aot::game_unit_checks {
inline constexpr std::uint32_t module_start = 0x10118ec0, module_end = 0x1013f02c;
inline constexpr std::size_t module_routines = 30;
// A mapped area outside the game's memory for rows a case builds (192 MB of address space, backed only where written: a club table the large arm of the
// club draws can index anywhere in, around the middle).
inline constexpr std::uint32_t scratch_base = 0x60000000, scratch_size = 0xc000000;
struct Write { unsigned size; std::uint32_t address, value; };
struct Case {
    std::uint32_t entry = 0;
    std::vector<std::pair<unsigned, std::uint32_t>> registers;  // r3...
    std::vector<Write> memory;                                  // applied to both sides, undone afterwards
    std::optional<double> f1;
    std::string label = {};
    // Another module's routines answered on both sides (entry, r3) when dispatched, with no
    // body run: for paths that depend on what the snapshot can't produce. An entry listed several times
    // answers its successive calls in the order listed (the last repeats).
    std::vector<std::pair<std::uint32_t, std::uint32_t>> answers = {};
    // Memory written on both sides each time a routine the checked one calls is dispatched, before
    // it runs (or is answered): for outcomes that need a record to change in the middle of a call,
    // which no starting state produces. The comparison is of the two bodies from that same event.
    // The routine must reach the dispatcher on both sides (not a routine under check, a leaf run in
    // place or a tactics owner); with --call-trace a poke that fires on one side more than on the
    // other is a finding, and the ones that fire on neither are counted (pokes_unfired).
    struct Poke { std::uint32_t entry; std::vector<Write> writes; };
    std::vector<Poke> pokes = {};
    // The run ends as the game's exit would (ApplicationExit, what the original does at 0x1076f7d0) when `entry` is dispatched for the nth time (1-based), on
    // both sides: for a loop the original never leaves (the game driver). The case's expectation (`verify`) runs on the state at that moment, and the comparison
    // is of the memory written up to it (and the imports seen), not of the registers.
    std::vector<std::pair<std::uint32_t, unsigned>> exits = {};
    // An expectation checked on the final state of both runs (not of the mutated ones): false is a failure of the whole check. For what
    // the two runs can agree on and still get wrong (the bytes of a file against an independent serialization, a round trip).
    std::function<bool(State&)> verify = nullptr;
    // Start with FPSCR cleared (the snapshot's has the sticky inexact bit set, which hides a missing inexact result).
    bool clear_fpscr = false;
    // When nonzero, each answered call of the pointer-call glue 0x10781320 writes r12 (the descriptor the caller loaded from the object's vtable) at glue_log + 4 * the
    // call's ordinal, on both sides: the answer carries no r12 otherwise, so a call through the wrong vtable slot would be invisible.
    std::uint32_t glue_log = 0;
    // Set by the runner: the case's place among its routine's cases as built (before a label filter or a shard).
    unsigned ordinal = 0;
    // Entries of this unit the case answers although the checker checks them: allowed only for a routine both sides reach through
    // the dispatcher (the game driver's cases answer 0x1011c330, which the C++ driver calls with c.call and the original's page in
    // place, declining to the dispatcher): the answer then applies to both sides alike.
    std::vector<std::uint32_t> answered_checked = {};
};
struct Scenario {
    State& s;
    std::uint32_t r32(std::uint32_t at) const { return std::uint32_t(s.memory.read<4>(at)); }
    std::uint32_t u16(std::uint32_t at) const { return std::uint32_t(s.memory.read<2>(at)); }
    std::uint32_t u8(std::uint32_t at) const { return std::uint32_t(s.memory.read<1>(at)); }
    std::uint32_t toc(int slot) const { return r32(0x108bba90 + std::uint32_t(slot)); }
    std::uint32_t global(int slot) const { return r32(toc(slot)); }
    // The world's records: club (0x248) and competition (0x6c) tables, and the people
    // (0x70 each, `people()` of them; database_init_detail.hpp's person).
    std::uint32_t club(unsigned index) const { return global(-0x7be8) + index * 0x248; }
    std::uint32_t competition(unsigned index) const { return global(-0x7bbc) + index * 0x6c; }
    std::uint32_t person(unsigned index) const { return global(-0x7be0) + index * 0x70; }
    std::uint32_t people() const { return global(-0x7be4); }
    // The stack pointer a case starts from (a frame's locals sit at fixed addresses below it).
    std::uint32_t sp() const { return std::uint32_t(s.r<4>(guest::reg::gpr(1))); }
};
// Writes for a case's memory, and a label's hex.
inline Write w8(std::uint32_t at, std::uint32_t value) { return {1, at, value & 0xff}; }
inline Write w16(std::uint32_t at, std::uint32_t value) { return {2, at, value & 0xffff}; }
inline Write w32(std::uint32_t at, std::uint32_t value) { return {4, at, value}; }
inline void append(std::vector<Write>& to, const std::vector<Write>& more) { to.insert(to.end(), more.begin(), more.end()); }
inline std::string hex(std::uint32_t value) {
    char text[16];
    std::snprintf(text, sizeof text, "%x", value);
    return text;
}
using CaseList = std::function<void(const Scenario&, std::vector<Case>&)>;
struct CaseBlock {
    CaseBlock(const char* name, CaseList list);
};
#define GAME_UNIT_CASES_JOIN2(a, b) a##b
#define GAME_UNIT_CASES_JOIN(a, b) GAME_UNIT_CASES_JOIN2(a, b)
// GAME_UNIT_CASES("ratings") { if (!scenario.match) cases.push_back({.entry = 0x..., .registers = {{3, ...}}}); }
#define GAME_UNIT_CASES(name) \
    static void GAME_UNIT_CASES_JOIN(game_unit_cases_, __LINE__)(const ::cm::aot::game_unit_checks::Scenario&, std::vector<::cm::aot::game_unit_checks::Case>&); \
    static ::cm::aot::game_unit_checks::CaseBlock GAME_UNIT_CASES_JOIN(game_unit_block_, __LINE__){name, GAME_UNIT_CASES_JOIN(game_unit_cases_, __LINE__)}; \
    static void GAME_UNIT_CASES_JOIN(game_unit_cases_, __LINE__)([[maybe_unused]] const ::cm::aot::game_unit_checks::Scenario& scenario, [[maybe_unused]] std::vector<::cm::aot::game_unit_checks::Case>& cases)
}
