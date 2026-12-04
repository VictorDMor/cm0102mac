// cm-match-readers-checks, MATCH_OFFICIAL.CPP's discipline routines: 0x1021bec0 (a foul by one actor), 0x10221e00 (a foul in a contact) and
// 0x10223100 (the referee's response to a card), against their generated bodies on the family's harness. The worlds are the runtime snapshots
// `disc_bec0`, `disc_1e00` and `disc_3100` (the first dispatch of each in ref-week, cut with `cm-world-replay CAPTURE --relax --snapshot-at`): the
// registers hold a real referee, match, competition and actor; each snapshot yields the cases of its own entry (a case writes the fields the
// routine reads, undone afterwards). Nothing is fabricated but the bytes a case writes.
//
// What a case controls: the incident cell and the registers' bytes (the routines read signed and unsigned bytes of them), the actor's fields, the
// match's stopped byte, clock and position table, the competition's tier and byte, the unit's table of singles and its conversion bias, and the
// pooled generator: the draws' values (salt 0, each sample the value wanted, so a draw is the value), or an extreme salt (totals negative or
// near the word's limits, which the compiler's magic divisions and the `divw` draws must follow), the cursor placed so the pool refills (the
// generator answered). Outcome classes (indexes into the family's table): 160 + 10 * routine + the effect slot written (0..8, 9 other), 200 +
// 16 * routine + the incident byte afterwards (15: untouched), 250 + 8 * routine + the discipline halfword's change (0 none, 1 -0x2ee, 2 -0x177,
// 3 -1000, 4 -25, 5 any other).
#include "match_readers_checks.hpp"
#include "match_official_adapter.hpp"
#include "routine_check.hpp"
#include <algorithm>
#include <cstdio>
#include <functional>
#include <iostream>
#include <optional>
#include <string>

using namespace cm::aot;
namespace ce = cm::aot::competition_engine_checks;
using ce::Case;
using ce::w8;
using ce::w16;
using ce::w32;

namespace cm::aot::match_readers_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90, refill = 0x1077b770;
constexpr std::uint32_t rows_base = 0x311c, side_size = 0x2350, row_start = 0x1c4;
constexpr unsigned outcome_effect = 160, outcome_incident = 200, outcome_delta = 250;
constexpr std::uint32_t single_entry = 0x1021bec0, contact_entry = 0x10221e00, response_entry = 0x10223100;

std::uint32_t r32(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<4>(at)); }
std::uint32_t r8(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<1>(at)); }
std::uint32_t toc_cell(State& s, std::int32_t slot) { return r32(s, program_toc + std::uint32_t(slot)); }
std::uint32_t reg(State& s, unsigned n) { guest::Cpu c(s); return c.r(n); }
std::string num(std::int64_t value) { return std::to_string(value); }
using Memory = std::vector<ce::Write>;
const std::vector<std::pair<std::uint32_t, std::uint32_t>> answer_refill = {{refill, 0x1234}, {refill, 0xfedc5678u}};

// The pool: the cells the routines load from the table of contents.
struct Pool {
    std::uint32_t salt, cursor, end_cell, start;
    explicit Pool(State& s) : salt(toc_cell(s, -0x7b90)), cursor(toc_cell(s, -0x7b84)), end_cell(toc_cell(s, -0x7b88)), start(toc_cell(s, -0x7b8c)) {}
};

// The cursor `before` samples before the last one with each sample the value that makes the draw (sample + salt) equal the value listed, in
// order; a refill answers as `answer_refill` does (the salt becomes 0x1234, then 0x5678).
Memory draws(State& s, const Pool& pool, const std::vector<std::uint32_t>& values, std::uint32_t before) {
    const auto end = r32(s, pool.end_cell), start = pool.start;
    Memory writes{w32(pool.salt, 0), w32(pool.cursor, end - 2 * before)};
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
// An extreme salt with the samples listed (raw halfwords), far from the pool's end.
Memory salted(State& s, const Pool& pool, std::uint32_t salt, const std::vector<std::uint32_t>& samples) {
    const auto end = r32(s, pool.end_cell);
    const std::uint32_t before = std::min<std::uint32_t>(200, (end - pool.start) / 2 - 4);
    Memory writes{w32(pool.salt, salt), w32(pool.cursor, end - 2 * before)};
    std::uint32_t cursor = end - 2 * before;
    for (const auto sample : samples) writes.push_back(w16(cursor += 2, sample));
    return writes;
}

// The deterministic generator of the random worlds.
struct Random {
    std::uint32_t seed;
    std::uint32_t next() { seed = seed * 1103515245u + 12345u; return seed >> 8; }
    std::uint32_t pick(std::initializer_list<std::uint32_t> values) { return *(values.begin() + next() % values.size()); }
    // A byte biased to the values the routine compares with, else any.
    std::uint32_t byte_of(std::initializer_list<std::uint32_t> special) { return next() % 3 ? pick(special) : next() % 256; }
};

struct Objects {
    std::uint32_t referee, match, competition, actor, victim, sp;
    std::uint32_t incident = ce::scratch_base + 0x200, effect = ce::scratch_base + 0x204;
    std::uint32_t effects, constants;
};

// The outcome of a finished case: counted by class, and checked against what the routine can leave (the incident byte is untouched or one
// of the codes it writes; the effect word is one of the table's singles or the value the case put there).
std::function<bool(State&)> outcome(const Objects& o, unsigned routine, std::uint32_t incident_before, std::uint32_t discipline_before,
                                    std::vector<std::uint32_t> codes) {
    return [o, routine, incident_before, discipline_before, codes](State& s) {
        const auto incident = r8(s, o.incident);
        const auto delta = std::uint16_t(std::uint16_t(s.memory.read<2>(o.actor + 0x36)) - discipline_before);
        const unsigned delta_class = delta == 0 ? 0 : delta == std::uint16_t(-0x2ee) ? 1 : delta == std::uint16_t(-0x177) ? 2
            : delta == std::uint16_t(-1000) ? 3 : delta == std::uint16_t(-25) ? 4 : 5;
        count_outcome(outcome_incident + 16 * routine + (incident == (incident_before & 0xff) ? 15 : std::min(incident, 14u)));
        count_outcome(outcome_delta + 8 * routine + delta_class);
        const auto word = r32(s, o.effect);
        unsigned slot = 9;
        for (unsigned n = 0; n < 9; ++n) if (r32(s, o.effects + 4 * n) == word) { slot = n; break; }
        count_outcome(outcome_effect + 10 * routine + slot);
        return incident == (incident_before & 0xff) || std::find(codes.begin(), codes.end(), incident) != codes.end();
    };
}

void discipline_cases(State& s, std::vector<Case>& out) {
    const bool single = s.pc == single_entry, contact = s.pc == contact_entry, response = s.pc == response_entry;
    if (!single && !contact && !response) return;
    const Pool pool(s);
    const std::uint32_t far_before = std::min<std::uint32_t>(200, (r32(s, pool.end_cell) - pool.start) / 2 - 4);
    Objects o{};
    o.referee = reg(s, 3);
    o.actor = reg(s, 4);
    o.match = r32(s, o.referee);
    o.competition = r32(s, o.referee + 4);
    o.sp = reg(s, 1);
    o.effects = toc_cell(s, -0x5268);
    o.constants = toc_cell(s, -0x5264);
    const unsigned routine = single ? 0 : contact ? 1 : 2;
    const std::uint32_t entry = single ? single_entry : contact ? contact_entry : response_entry;
    {
        const std::uint32_t other = (std::uint32_t(s.memory.read<1>(o.actor + 0x27)) & 1) ^ 1;
        o.victim = contact ? reg(s, 5) : o.match + rows_base + other * side_size + 3 * row_start;
    }
    const std::uint32_t position_table = r32(s, o.match + 0x7934 + 4 * (r8(s, o.actor + 0x27) & 1));
    const std::uint32_t discipline_start = std::uint32_t(s.memory.read<2>(o.actor + 0x36));
    const std::vector<std::uint32_t> codes = single ? std::vector<std::uint32_t>{2, 3, 4, 6, 9}
                                           : contact ? std::vector<std::uint32_t>{2, 3, 4, 5, 9} : std::vector<std::uint32_t>{2, 3, 4, 9};
    Random rng{single ? 20241204u : contact ? 4120241u : 99172u};
    const auto append = [](Memory& to, const Memory& more) { to.insert(to.end(), more.begin(), more.end()); };

    // The registers of a call (the original's argument registers): a base, then the case sets what it varies.
    struct Args {
        std::uint32_t incident = 1, reason = 9, chance = 5, special = 0, kind = 1, flag = 0, stack_flag = 0, leftover = 0;
        std::uint32_t referee, actor, victim, effect;
    };
    const auto make = [&](const Args& a, Memory memory, const std::string& label, std::vector<std::pair<std::uint32_t, std::uint32_t>> answers = {}) {
        Case item;
        item.entry = entry;
        item.label = label;
        memory.push_back(w8(o.incident, a.incident));
        memory.push_back(w32(o.effect, 0xdeadbeefu));
        if (single) item.registers = {{3, a.referee}, {4, a.actor}, {5, o.incident}, {6, a.reason}, {7, a.chance}, {8, a.special}, {9, o.effect}};
        else if (contact) {
            item.registers = {{3, a.referee}, {4, a.actor}, {5, a.victim}, {6, o.incident}, {7, a.reason}, {8, a.chance}, {9, a.special}, {10, o.effect}};
            memory.push_back(w8(o.sp + 0x3b, a.stack_flag));
        } else {
            item.registers = {{3, a.referee}, {4, a.actor}, {5, o.incident}, {6, a.kind}, {7, a.flag}};
            if (a.leftover) item.registers.push_back({28, a.leftover});
        }
        // The last write to the actor's halfword names the discipline the case starts from.
        std::uint32_t discipline = discipline_start;
        for (const auto& write : memory) if (write.size == 2 && write.address == o.actor + 0x36) discipline = write.value;
        item.memory = std::move(memory);
        item.answers = std::move(answers);
        item.verify = outcome(o, routine, a.incident, discipline, codes);
        out.push_back(std::move(item));
    };
    Args base;
    base.referee = o.referee;
    base.actor = o.actor;
    base.victim = o.victim;
    base.effect = o.effect;

    // The world's fields a case may set.
    const auto actor_fields = [&](Memory& m, std::uint32_t position, std::uint32_t fouls, std::uint32_t bookings, std::uint32_t earlier, std::uint32_t side) {
        m.push_back(w8(o.actor + 0x19, position));
        m.push_back(w8(o.actor + 0x14, fouls));
        m.push_back(w8(o.actor + 0x24, bookings));
        m.push_back(w8(o.actor + 0x23, earlier));
        m.push_back(w8(o.actor + 0x27, side));
    };
    // The position table's halfwords (bit 0 of the one at the actor's position decides the strict branch).
    const auto position_entries = [&](Memory& m, std::uint32_t value) {
        if (position_table) for (unsigned n = 0; n < 12; ++n) m.push_back(w16(position_table + 2 * n, value));
    };
    const auto random_entries = [&](Memory& m) {
        if (position_table) for (unsigned n = 0; n < 12; ++n) m.push_back(w16(position_table + 2 * n, rng.pick({0, 1, 2, 3, 0x8001, 0xffff})));
    };
    const std::uint32_t threshold = single ? 0x1db : 0x177;

    // F. The pool refilled before each draw (the generator answered). First in the list: the call trace samples the head of each entry's
    // cases, and the refill is the one dispatched callee of these routines (every site of it is traced from here).
    for (std::uint32_t before = 0; before < 5; ++before)
        for (const std::uint32_t variant : {0u, 1u, 2u, 3u}) {
            Args a = base;
            Memory m;
            std::vector<std::uint32_t> values;
            if (response) {
                a.kind = variant == 0 ? 1 : variant == 1 ? 2 : variant == 2 ? 6 : 4;
                a.flag = 0;
                actor_fields(m, 5, 9, variant == 1 ? 0 : 1, 0, 0);
                values = {3, 2, 5, 2, 1};
            } else {
                a.special = variant & 1;
                a.chance = variant == 2 ? 100 : 12;
                actor_fields(m, 5, 3, variant == 3 ? 1 : 0, 0, 0);
                position_entries(m, 0);
                values = {variant < 2 ? 40u : 2u, 1, 1};
            }
            m.push_back(w8(o.match + 0x7929, 0));
            append(m, draws(s, pool, values, before));
            make(a, std::move(m), "refill after " + num(before) + " samples variant " + num(variant), answer_refill);
        }

    if (single || contact) {
        const std::vector<std::uint32_t> three_thousand = {0, 1, 2, 49, 50, 51, 52, 100, threshold - 1, threshold, threshold + 1, threshold + 2, 1000, 2998, 2999};
        // A. The gates: the incident cell (a byte: 1 is a foul to punish), the match's stopped byte, the side, the actor's position (negative
        // is off the pitch: the contact's early answer), the counters at their wrap.
        for (const std::uint32_t incident : {1u, 0u, 2u, 3u, 7u, 0xffu, 0x81u, 0x107u})
            for (const std::uint32_t stopped : {0u, 1u, 0x80u, 0xffu})
                for (const std::uint32_t special : {1u, 0u})
                    for (const std::uint32_t position : {5u, 0xffu, 0x80u, 0u})
                        for (const std::uint32_t side : {0u, 1u})
                            for (const std::uint32_t fouls : {0u, 0xffu}) {
                                Args a = base;
                                a.incident = incident;
                                a.special = special;
                                Memory m;
                                actor_fields(m, position, fouls, 0, 0, side);
                                m.push_back(w8(o.match + 0x7929, stopped));
                                m.push_back(w8(o.match + 0xe049 + 0x36 * side, fouls));
                                m.push_back(w8(o.victim + 0x15, fouls));
                                append(m, draws(s, pool, {0, 1, 2, 3}, far_before));
                                make(a, std::move(m), "gate incident " + num(incident) + " stopped " + num(stopped) + " special " + num(special) + " position " + num(position) + " side " + num(side) + " fouls " + num(fouls));
                            }
        // B. The strict branch's selection: the special byte (extended from a byte), or the position table's halfword (bit 0), and the strict
        // draw's thresholds, with the goal-area test (the side and the actor's column and row) and the bookings it makes or doubles.
        const std::pair<std::uint32_t, std::uint32_t> places[] = {{1, 0}, {10, 1}, {5, 0}, {10, 0}};
        for (const std::uint32_t special : {0u, 1u, 0x80u, 0xffu, 0x100u, 0x7fu})
            for (const std::uint32_t entry_value : {0u, 1u, 2u, 0x8001u, 0xffffu}) {
                if (special != 0 && entry_value != 0) continue;  // the table is not asked
                for (const std::uint32_t draw : three_thousand)
                    for (const std::uint32_t bookings : {0u, 1u, 0xffu})
                        for (const auto& [row, side] : places) {
                            Args a = base;
                            a.special = special;
                            a.reason = rng.pick({0, 9, 0xff, 5});
                            Memory m;
                            actor_fields(m, 5, 3, bookings, 0, side);
                            m.push_back(w8(o.actor + 0x105, rng.pick({1, 2, 6, 7, 3})));
                            m.push_back(w8(o.actor + 0x106, row));
                            m.push_back(w8(o.match + 0x7929, 0));
                            position_entries(m, entry_value);
                            append(m, draws(s, pool, {draw, 1, 2}, far_before));
                            make(a, std::move(m), "strict special " + num(special) + " table " + num(entry_value) + " draw " + num(draw) + " bookings " + num(bookings) + " row " + num(row) + " side " + num(side));
                        }
            }
        // C. The regular branch: the chance (a signed byte) against the draws below 15 and below 5 (single) or 6 (contact).
        const unsigned second = single ? 5 : 6;
        for (const std::uint32_t chance : {0x80u, 0xffu, 0u, 1u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 15u, 16u, 21u, 22u, 23u, 24u, 25u, 0x7fu, 0x17fu, 0x1ffu})
            for (std::uint32_t d15 = 0; d15 < 15; ++d15)
                for (std::uint32_t d2 = 0; d2 < second; ++d2) {
                    if ((chance > 30 && chance < 0x7f) || (d2 != 0 && d2 != second - 1 && d15 % 4 != 1 && d15 != 14)) continue;
                    Args a = base;
                    a.chance = chance;
                    a.special = 0;
                    a.reason = rng.pick({0, 9, 0xff, 12});
                    a.stack_flag = rng.pick({0, 1, 0x80, 0xff});
                    Memory m;
                    actor_fields(m, 5, rng.pick({0, 7, 0xff}), rng.pick({0, 1, 0xff}), 0, rng.next() % 2);
                    m.push_back(w8(o.match + 0x7929, 0));
                    position_entries(m, 0);  // the table's bit 0 clear: the regular branch
                    m.push_back(w16(o.match + 0x7948, rng.pick({0, 495, 505, 506, 0x7fff, 0x8000, 0xffff})));
                    append(m, draws(s, pool, {d15, d2, 1}, far_before));
                    make(a, std::move(m), "regular chance " + num(chance) + " draws " + num(d15) + "," + num(d2));
                }
    }

    // D. The booking's scaled cost: the clock (halfword: its eleventh), and the table's singles and the conversion bias at their extremes.
    struct Single { const char* name; std::uint32_t bits; };
    const Single singles[] = {{"0", 0}, {"1", 0x3f800000}, {"-1", 0xbf800000}, {"nan", 0x7fc00000}, {"snan", 0x7f800001}, {"inf", 0x7f800000}, {"-inf", 0xff800000},
                              {"1e10", 0x501502f9}, {"-1e10", 0xd01502f9}, {"1e-30", 0x0da24260}, {"tiny", 0x00000001}, {"1000", 0x447a0000}, {"-1000", 0xc47a0000}};
    struct Double { const char* name; std::uint32_t high, low; };
    const Double doubles[] = {{"0", 0, 0}, {"nan", 0x7ff80000, 0}, {"inf", 0x7ff00000, 0}, {"bias", 0x43300000, 0x80000000u}, {"bias46", 0x43300000, 0x8000002eu},
                              {"bias47", 0x43300000, 0x8000002fu}, {"1", 0x3ff00000, 0}};
    const auto booking_world = [&](Memory& m, std::uint32_t clock, std::uint32_t draw_a, std::uint32_t draw_b) {
        actor_fields(m, 5, 3, 0, 0, 0);
        m.push_back(w8(o.match + 0x7929, 0));
        m.push_back(w16(o.match + 0x7948, clock));
        m.push_back(w16(o.actor + 0x36, 0x1234));
        if (single || contact) {
            position_entries(m, 0);
            append(m, draws(s, pool, {draw_a, draw_b, 1}, far_before));
        }
    };
    for (const std::uint32_t clock : {0u, 494u, 495u, 505u, 506u, 516u, 0x7fffu, 0x8000u, 0xffffu, 0x1000u, 0xfffeu, 5000u}) {
        for (unsigned which = 0; which < 3; ++which) {
            if (response && which) continue;
            Args a = base;
            Memory m;
            if (single || contact) {
                a.special = which == 0 ? 0 : 1;      // 0: regular booking by the second draw; 1: strict booking (contact scales; single's is flat)
                a.chance = 20;
                booking_world(m, clock, which == 0 ? 14 : which == 1 ? 100 : 0, which == 0 ? 0 : 1);
                if (which == 2) a.special = 0x80;
            } else {
                a.kind = 2; a.flag = 0;
                actor_fields(m, 5, 255, 0, 0, 0);
                m.push_back(w8(o.match + 0x7929, 0));
                m.push_back(w16(o.match + 0x7948, clock));
                append(m, draws(s, pool, {0, 0, 0, 0}, far_before));
            }
            make(a, std::move(m), "booking clock " + num(clock) + " variant " + num(which));
        }
    }
    for (const std::uint32_t offset : {0x10u, 0x14u, 0x18u})
        for (const auto& value : singles)
            for (const std::uint32_t clock : {0u, 495u, 506u, 0x7fffu}) {
                Args a = base;
                Memory m;
                if (single || contact) {
                    a.special = 0;
                    a.chance = 20;
                    booking_world(m, clock, 14, 0);
                } else {
                    a.kind = 2;
                    actor_fields(m, 5, 255, 0, 0, 0);
                    m.push_back(w8(o.match + 0x7929, 0));
                    m.push_back(w16(o.match + 0x7948, clock));
                    append(m, draws(s, pool, {0, 0, 0, 0}, far_before));
                }
                m.push_back(w32(o.effects + offset, value.bits));
                make(a, std::move(m), "single +" + ce::hex(offset) + " = " + value.name + " clock " + num(clock));
            }
    for (const auto& value : doubles)
        for (const std::uint32_t clock : {0u, 506u, 516u, 0x7fffu, 0x8000u}) {
            Args a = base;
            Memory m;
            if (single || contact) {
                a.special = 0;
                a.chance = 20;
                booking_world(m, clock, 14, 0);
            } else {
                a.kind = 2;
                actor_fields(m, 5, 255, 0, 0, 0);
                m.push_back(w8(o.match + 0x7929, 0));
                m.push_back(w16(o.match + 0x7948, clock));
                append(m, draws(s, pool, {0, 0, 0, 0}, far_before));
            }
            m.push_back(w32(o.constants + 8, value.high));
            m.push_back(w32(o.constants + 12, value.low));
            make(a, std::move(m), std::string("bias ") + value.name + " clock " + num(clock));
        }

    // E. The response (0x10223100): the actor's fouls, the competition's tier and byte, the kind, r28, the bookings and the flag, over the draws
    // it makes in order (the chance's, the warning's, the direct red's, the booking's).
    if (response) {
        const std::vector<std::uint32_t> kinds = {1, 2, 3, 4, 5, 6, 0, 7, 0x80, 0xff, 0x101, 0x102};
        const std::vector<std::uint32_t> tiers = {0x80, 0xff, 0, 2, 3, 6, 7, 12, 13, 18, 19, 0x7f};
        for (const std::uint32_t kind : kinds)
            for (const std::uint32_t tier : tiers)
                for (unsigned n = 0; n < 12; ++n) {
                    const std::uint32_t fouls = rng.pick({0, 1, 2, 4, 0x7f, 0xff}), bookings = rng.pick({0, 1, 0xff, 0x7f, 2}), d = rng.pick({0, 1, 3, 9, 14});
                    Args a = base;
                    a.kind = kind;
                    a.flag = rng.pick({0, 0, 0, 1, 0x80, 0xff});
                    a.leftover = rng.pick({0, 5, 8, 12, 0x1ff, 0xff});
                    Memory m;
                    actor_fields(m, rng.pick({5, 5, 5, 0xff, 0}), fouls, bookings, rng.pick({0, 0, 1, 0xff}), 0);
                    m.push_back(w8(o.competition + 0x25, tier));
                    m.push_back(w8(o.competition + 0x24, rng.pick({0, 1, 0xff, 0x80, 0x7f, 5, 0xfb})));
                    m.push_back(w16(o.match + 0x7948, rng.pick({0, 495, 506, 0x7fff, 0x8000})));
                    append(m, draws(s, pool, {d, rng.pick({0, 1, 3}), d / 2, rng.pick({0, 2, 7, 11, 14}), 1}, far_before));
                    make(a, std::move(m), "response kind " + num(kind) + " tier " + num(tier) + " fouls " + num(fouls) + " bookings " + num(bookings) + " draw " + num(d));
                }
        // No competition (the byte at its address 0x24 is read when a booked actor of a serious incident is judged).
        for (const std::uint32_t kind : {1u, 6u, 2u, 3u, 4u, 5u, 0u})
            for (const std::uint32_t bookings : {0u, 1u}) {
                Args a = base;
                a.kind = kind;
                Memory m;
                actor_fields(m, 5, 3, bookings, 0, 0);
                m.push_back(w32(o.referee + 4, 0));
                append(m, draws(s, pool, {1, 1, 14, 1, 1}, far_before));
                make(a, std::move(m), "response without a competition kind " + num(kind) + " bookings " + num(bookings));
            }
    }

    // G. Extreme salts: the draws' totals negative or at the word's limits (the real samples stand), over every branch's registers.
    for (const std::uint32_t salt : {0xffffffffu, 0xfffffff0u, 0xffff0000u, 0x80000000u, 0x80000001u, 0x7fffffffu, 0x7fff0000u, 0xfffff000u, 0x10000u, 0xfedc5678u}) {
        for (unsigned n = 0; n < 160; ++n) {
            Args a = base;
            Memory m;
            actor_fields(m, rng.pick({5, 5, 5, 0xff}), rng.byte_of({0, 1, 2, 255}), rng.byte_of({0, 1, 0xff}), rng.byte_of({0, 1, 0xff}), rng.next() % 2);
            m.push_back(w8(o.match + 0x7929, 0));
            m.push_back(w16(o.match + 0x7948, rng.pick({0, 495, 506, 0x7fff, 0x8000})));
            m.push_back(w8(o.competition + 0x25, rng.byte_of({0, 2, 3, 6, 7, 12, 13, 18, 19, 0x80})));
            m.push_back(w8(o.competition + 0x24, rng.byte_of({0, 1, 0xff, 0x80})));
            if (single || contact) {
                a.special = rng.pick({0, 0, 1});
                a.chance = rng.byte_of({0, 1, 5, 10, 16, 0x7f, 0x80, 0xff});
                a.reason = rng.next() % 256;
                a.stack_flag = rng.next() % 3 == 0;
                random_entries(m);
            } else {
                a.kind = rng.pick({1, 2, 3, 4, 5, 6, 0});
                a.flag = rng.pick({0, 0, 1});
                a.leftover = rng.next();
            }
            std::vector<std::uint32_t> samples;
            for (unsigned k = 0; k < 6; ++k) samples.push_back(rng.next() % 4 == 0 ? rng.next() % 4 : rng.next() & 0xffff);
            append(m, salted(s, pool, salt, samples));
            make(a, std::move(m), "salt " + ce::hex(salt) + " world " + num(n));
        }
    }

    // H. Random worlds: every field at the values the routine compares with, the draws near each threshold.
    for (unsigned n = 0; n < 3200; ++n) {
        Args a = base;
        Memory m;
        const std::uint32_t side = rng.next() % 8 ? rng.next() % 2 : rng.next() % 256;
        const bool junk_side = side > 1;
        actor_fields(m, rng.byte_of({5, 0, 0xff, 0x80}), rng.byte_of({0, 1, 2, 255}), rng.byte_of({0, 1, 2, 0xff, 0x7f}), rng.byte_of({0, 1, 0xff}), side);
        m.push_back(w8(o.match + 0x7929, rng.next() % 6 == 0 ? rng.pick({1, 0x80, 0xff}) : 0));
        m.push_back(w16(o.match + 0x7948, rng.pick({0, 494, 495, 505, 506, 517, 0x7fff, 0x8000, 0xffff, rng.next() & 0xffff})));
        m.push_back(w16(o.actor + 0x36, rng.pick({0, 1, 0x8000, 0x7fff, 0xffff, rng.next() & 0xffff})));
        m.push_back(w8(o.actor + 0x25, rng.next())); m.push_back(w8(o.actor + 0x26, rng.next())); m.push_back(w8(o.actor + 0x16, rng.next() % 2));
        m.push_back(w8(o.actor + 0x105, rng.pick({1, 2, 6, 7, 3, 0, 9}))); m.push_back(w8(o.actor + 0x106, rng.pick({0, 1, 2, 9, 10, 11, 5, 12})));
        if (rng.next() % 4 == 0) m.push_back(w32(o.referee + 4, 0));
        else {
            m.push_back(w8(o.competition + 0x25, rng.byte_of({0, 2, 3, 6, 7, 12, 13, 18, 19, 0x80, 0xff, 0x7f})));
            m.push_back(w8(o.competition + 0x24, rng.byte_of({0, 1, 0xff, 0x80, 0x7f, 0xfd, 3})));
        }
        if (single || contact) {
            a.incident = rng.next() % 12 ? (contact && rng.next() % 6 == 0 ? 7u : 1u) : rng.next() % 256;
            a.special = rng.next() % 3 == 0 ? rng.pick({1, 0x80, 0xff, 0x100}) : 0;
            a.chance = rng.byte_of({0, 1, 3, 4, 5, 8, 9, 10, 11, 12, 15, 16, 22, 23, 24, 0x7f, 0x80, 0xff});
            a.reason = rng.next() % 256;
            a.stack_flag = rng.pick({0, 1, 0x80, 0xff});
            if (junk_side && a.special == 0) a.special = 1;
            random_entries(m);
        } else {
            a.kind = rng.byte_of({1, 2, 3, 4, 5, 6, 0, 7, 0x80, 0xff});
            a.flag = rng.pick({0, 0, 0, 1, 0x80, 0xff});
            a.leftover = rng.pick({0, 5, 8, 12, 1, rng.next()});
        }
        std::vector<std::uint32_t> values;
        for (unsigned k = 0; k < 6; ++k) values.push_back(rng.next() % 3 == 0 ? rng.next() % 4 : rng.next() % 3 == 0 ? rng.pick({14, 15, 49, 50, 51, 52, 374, 375, 376, 474, 475, 476, 2999, 5, 6}) : rng.next() % 400);
        if (rng.next() % 5 == 0) {
            append(m, draws(s, pool, values, rng.next() % 4));
            make(a, std::move(m), "random world " + num(n) + " (refill)", answer_refill);
        } else {
            append(m, draws(s, pool, values, far_before));
            make(a, std::move(m), "random world " + num(n));
        }
    }

    // R. The call itself as the game made it at the snapshot (the registers stand), over draws.
    for (unsigned n = 0; n < 200; ++n) {
        Case item;
        item.entry = entry;
        item.label = "real call " + num(n);
        std::vector<std::uint32_t> values;
        for (unsigned k = 0; k < 6; ++k) values.push_back(rng.next() % 3 == 0 ? rng.next() % 4 : rng.next() % 700);
        item.memory = draws(s, pool, values, far_before);
        Objects real = o;
        real.incident = reg(s, contact ? 6 : 5);
        if (!response) real.effect = reg(s, contact ? 10 : 9);
        item.verify = outcome(real, routine, r8(s, real.incident), discipline_start, codes);
        for (unsigned r = 3; r <= (contact ? 10u : single ? 9u : 7u); ++r) item.registers.push_back({r, reg(s, r)});
        out.push_back(std::move(item));
    }
}
const bool registered = [] {
    registry().blocks.emplace_back("match discipline", discipline_cases);
    return true;
}();
}

void print_discipline_outcomes() {
    const char* names[] = {"single 0x1021bec0", "contact 0x10221e00", "response 0x10223100"};
    for (unsigned r = 0; r < 3; ++r) {
        std::cout << "discipline " << names[r] << " incident after (0..14, 15 untouched):";
        for (unsigned n = 0; n < 16; ++n) std::cout << ' ' << outcome_count(outcome_incident + 16 * r + n);
        std::cout << "\n  discipline change (none -0x2ee -0x177 -1000 -25 other):";
        for (unsigned n = 0; n < 6; ++n) std::cout << ' ' << outcome_count(outcome_delta + 8 * r + n);
        std::cout << "\n  effect slot (0..8, other):";
        for (unsigned n = 0; n < 10; ++n) std::cout << ' ' << outcome_count(outcome_effect + 10 * r + n);
        std::cout << '\n';
    }
}
}
