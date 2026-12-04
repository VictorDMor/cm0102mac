// cm-match-readers-checks, MATCH_STATS.CPP's cases: the entry after a match 0x1029e9e0, the store 0x1029eec0, the bucket 0x1029f320, the record
// build 0x1029f920 and the incidents' comparator 0x102a0f80, against their generated bodies on the family's harness. The worlds are the
// runtime snapshots `stats_after` (the first dispatch of 0x1029e9e0 of ref-week) and `stats_build` (the first of 0x1029f920, the nested one: another
// stack depth), cut with `cm-world-replay CAPTURE --relax --snapshot-at`: the registers hold a real index, match, fixture and record, and the cases
// poke the real objects' fields (undone after each case), answer the callees that reach the host's files (the file layer: path, open, seek, write,
// close) and point real fields at blocks of the game's own allocator. Nothing is fabricated but the bytes a case writes.
#include "match_readers_checks.hpp"
#include "match_stats.hpp"
#include "match_stats_adapter.hpp"
#include "routine_check.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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
using namespace cm::aot::match_stats;

namespace cm::aot::match_readers_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90;
std::uint32_t r32(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<4>(at)); }
std::uint32_t r16(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<2>(at)); }
std::uint32_t r8(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<1>(at)); }
std::uint32_t toc_cell(State& s, std::int32_t slot) { return r32(s, program_toc + std::uint32_t(slot)); }
std::uint32_t reg(State& s, unsigned n) { guest::Cpu c(s); return c.r(n); }
std::string num(std::int64_t value) { return std::to_string(value); }
std::string hx(std::uint32_t value) { return ce::hex(value); }
using Memory = std::vector<ce::Write>;
using Answers = std::vector<std::pair<std::uint32_t, std::uint32_t>>;
Answers joined(Answers a, const Answers& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

// Outcome classes (indexes into the family's table, 300 and up).
constexpr unsigned outcome_bucket = 300;    // + the path of the model (0..15), 19 for the real callee's
constexpr unsigned outcome_store = 330;     // + 0 ok with the fixture's slot, 1 ok with a bucket's slot, 2 ok with a wrapped cursor, 3..9 the seven failures
constexpr unsigned outcome_after = 345;     // + 0 stored, 1 kept off the file, 2 assertion
constexpr unsigned outcome_build = 350;     // + 0..8 incident category present, 10..13 count class, 14 flag byte set, 15 terminator, 16 fifty, 17 assertion
constexpr unsigned outcome_compare = 380;   // + 0 same group, 1 category, 2 value, 3 order, 4 equal

// A block of the game's own allocator (operator new), the way the family's prepare_world makes one: the objects a case points a real field at.
std::uint32_t allocate(State& s, std::uint32_t size) {
    const auto registers = s.registers;
    const auto pc = s.pc;
    guest::Cpu c(s);
    c.set(2, program_toc);
    c.set(3, size);
    c.set_lr(return_sentinel);
    s.pc = 0x10773520;
    s.budget = s.executed + 4'000'000'000ULL;
    std::uint32_t block = 0;
    try { run_until(s, return_sentinel); block = c.r(3); } catch (const std::exception& error) { std::fprintf(stderr, "stats world: no block (%s)\n", error.what()); }
    s.registers = registers;
    s.pc = pc;
    return block;
}

// The objects a state holds.
struct World {
    std::uint32_t index = 0, match = 0, record = 0, fixture = 0, incidents = 0, club_a = 0, club_b = 0, competition = 0;
    std::uint32_t bound_at = 0;         // the address of the first id above the human managers' range
    std::uint32_t run_flag_at = 0;      // the byte that, with the record's kind byte, makes the bucket 3
    std::uint32_t human_at = 0;         // the address of the human club's competition id
    std::uint32_t stadiums = 0;         // the stadium table
    std::uint32_t blocks[6] = {0, 0, 0, 0, 0, 0};  // allocator blocks of 0x600 bytes
    std::uint32_t guard = program_toc - 0x38e7;     // the byte that marks the default date built
    std::uint32_t default_date = 0, scale = 0, success_flag_at = 0, squads = 0;
};
World world_of(State& s) {
    World w;
    w.match = reg(s, 4);
    w.record = reg(s, 5);
    w.index = s.pc == 0x1029e9e0 ? reg(s, 3) : r32(s, toc_cell(s, -0x7b4c));
    w.fixture = r32(s, w.match + match::fixture);
    w.incidents = r32(s, w.match + match::incidents);
    w.club_a = r32(s, w.fixture + fixture::first_club);
    w.club_b = r32(s, w.fixture + fixture::second_club);
    w.competition = r32(s, w.fixture + fixture::competition_record);
    w.bound_at = toc_cell(s, -0x7be4);
    w.run_flag_at = toc_cell(s, -0x642c);
    w.human_at = toc_cell(s, -0x7aa8);
    w.stadiums = r32(s, toc_cell(s, -0x7be0));
    w.default_date = toc_cell(s, -0x517c);
    w.scale = toc_cell(s, -0x5184);
    w.success_flag_at = toc_cell(s, -0x7bac);
    for (auto& block : w.blocks) block = allocate(s, 0x600);
    return w;
}

// The file layer the store reaches, answered on both sides (the checker's host has no such files): the folder path, the open (a scratch handle or
// 0), the seek (0 or an error), the write (the count or another) and the close.
constexpr std::uint32_t file_handle = ce::scratch_base + 0x10000, file_path = ce::scratch_base + 0x10100;
Answers file_answers(bool open_ok = true, std::uint32_t seek = 0, std::uint32_t write = 1) {
    return {{0x10746280, file_path}, {0x10739de0, open_ok ? file_handle : 0}, {0x10777f10, seek}, {0x10776360, write}, {0x107766f0, 0}};
}
// The assertion report's callees (the name splitter, the version text, the formatter, the dialog), answered: the report clears the success flag
// and the routine returns 0.
const Answers answer_assertion = {{0x10739890, 0}, {0x10768810, 0x1000}, {0x1077b720, 0}, {0x10769b60, 0}};

struct Rng {
    std::uint32_t seed;
    std::uint32_t next() { seed = seed * 1103515245u + 12345u; return seed >> 8; }
    std::uint32_t below(std::uint32_t n) { return next() % n; }
    std::uint32_t pick(std::initializer_list<std::uint32_t> values) { return *(values.begin() + next() % values.size()); }
    std::uint32_t byte_of(std::initializer_list<std::uint32_t> special) { return next() % 3 ? pick(special) : next() % 256; }
};

// ---- the bucket 0x1029f320 ------------------------------------------------------------------------------------------------------
// The bucket's inputs as a case sets them (the pokes), and a model of its answer: the Ghidra C's tests in order (the human test of each club, the
// flagged run, the played byte, the database's rating test) and the kind's table as the listing's compares give it. `database` is the answer the case
// gives to 0x100c7d00; a case without one runs the real callee and has no model.
struct BucketCase {
    std::int32_t bound = 7662;
    std::uint32_t manager_a = 0, manager_b = 0;        // 0: none; else an allocator block
    std::uint32_t id_a = 0, id_b = 0, flag_a = 1, flag_b = 1;
    std::uint32_t record_kind = 0, run_flag = 0, played = 1, kind = 1;
    std::uint32_t code_30 = 0, code_32 = 0, comp_half = 0, rating = 0;
    std::optional<std::uint32_t> database;
};
Memory bucket_pokes(const World& w, const BucketCase& b) {
    Memory m;
    m.push_back(w32(w.bound_at, std::uint32_t(b.bound)));
    m.push_back(w32(w.club_a + 0x90, b.manager_a));
    m.push_back(w32(w.club_b + 0x90, b.manager_b));
    if (b.manager_a) { m.push_back(w32(b.manager_a, b.id_a)); m.push_back(w8(b.manager_a + 0x6b, b.flag_a)); }
    if (b.manager_b) { m.push_back(w32(b.manager_b, b.id_b)); m.push_back(w8(b.manager_b + 0x6b, b.flag_b)); }
    m.push_back(w8(w.record + record::kind, b.record_kind));
    m.push_back(w8(w.run_flag_at, b.run_flag));
    m.push_back(w8(w.fixture + fixture::played, b.played));
    m.push_back(w8(w.fixture + fixture::kind, b.kind));
    m.push_back(w16(w.fixture + fixture::round_code_30, b.code_30));
    m.push_back(w16(w.fixture + fixture::round_code_32, b.code_32));
    m.push_back(w16(w.competition + 0x18, b.comp_half));
    m.push_back(w16(w.club_a + 0x1ec, b.rating));
    return m;
}
struct Verdict { unsigned path; std::int32_t result; };
Verdict model_bucket(const BucketCase& b) {
    const auto human = [&](std::uint32_t manager, std::uint32_t id_raw, std::uint32_t flag) {
        if (!manager) return false;
        const std::int32_t id = std::int32_t(id_raw);
        return !(id < std::int32_t(std::uint32_t(b.bound) - 0x10) || id >= b.bound || std::int8_t(flag) == 0);
    };
    if (human(b.manager_a, b.id_a, b.flag_a)) return {0, 0};
    if (human(b.manager_b, b.id_b, b.flag_b)) return {1, 0};
    if (std::int8_t(b.record_kind) != 0 && std::int8_t(b.run_flag) != 0) return {2, 3};
    const auto kind = std::int8_t(b.kind);
    if (std::int8_t(b.played) == 0) return kind == 1 ? Verdict{3, 3} : Verdict{4, 2};
    if (b.database && std::int8_t(*b.database) != 0) {
        const std::int32_t rating = std::int16_t(b.rating);
        return rating * 2 >= 10000 || rating >= 0x157c ? Verdict{5, 0} : Verdict{6, 2};
    }
    const std::int32_t code_30 = std::int16_t(b.code_30), code_32 = std::int16_t(b.code_32), half = std::int16_t(b.comp_half);
    // The round code 0x30's bands (upper bounds, exclusive) and what each answers for kind 8.
    struct Band { std::int32_t hi; std::int32_t answer; };
    static constexpr Band kind_8[] = {{0x78, 1}, {0x7d, 0}, {0x82, 1}, {0x88, 0}, {0x8c, 1}, {0x91, 0}, {0x96, 1}, {0x9c, 0}, {0x7fffffff, 1}};
    switch (std::uint32_t(std::int32_t(kind))) {
    case 1: return {7, 3};
    case 5: case 9: return {8, 1};
    case 8: {
        if (code_32 >= 0x41f && code_32 < 0x427) return {9, 0};
        const Band* band = kind_8;
        while (code_30 >= band->hi) ++band;
        return {10, band->answer};
    }
    case 6: {
        // 0 for code 0; 1 below 0x82 and for 0x88..0x8b, 0x91..0x95 and from 0x9c; 0 for 0x96..0x9b; the competition's halfword decides 0x82..0x87 and 0x8c..0x90.
        if (code_30 == 0) return {11, 0};
        if (code_30 < 0x82) return {11, 1};
        if (code_30 >= 0x96 && code_30 < 0x9c) return {11, 0};
        if (code_30 >= 0x9c || (code_30 >= 0x88 && code_30 < 0x8c) || (code_30 >= 0x91 && code_30 < 0x96)) return {11, 1};
        return {12, half < 0 || half <= 12 ? 1 : 0};
    }
    default: {
        const std::int32_t rating = std::int8_t(std::uint8_t(half));
        return rating > 13 ? Verdict{13, 1} : rating >= 7 ? Verdict{14, 2} : Verdict{15, 3};
    }
    }
}
Case bucket_case(const World& w, const BucketCase& b, const std::string& label) {
    Case item{.entry = 0x1029f320, .registers = {{3, w.index}, {4, w.fixture}, {5, w.record}}, .memory = bucket_pokes(w, b), .label = "bucket " + label};
    if (b.database) {
        item.answers = {{0x100c7d00, *b.database}};
        const auto verdict = model_bucket(b);
        item.verify = [verdict](State& s) {
            count_outcome(outcome_bucket + verdict.path);
            return std::int32_t(reg(s, 3)) == verdict.result;
        };
    } else {
        item.verify = [](State&) { count_outcome(outcome_bucket + 19); return true; };
    }
    return item;
}
void bucket_cases(const World& w, std::vector<Case>& out) {
    if (!w.blocks[0] || !w.blocks[1]) return;
    // A. The human test of each club: its manager's id around the bound (below bound - 16, up to it, at it), the live flag, the bound itself at the
    // ends of the word (the arithmetic wraps).
    for (const std::int32_t bound : {7662, 0x7fffffff, std::int32_t(0x80000000), 15, 16, 0}) {
        const std::uint32_t ids[] = {std::uint32_t(bound) - 0x11, std::uint32_t(bound) - 0x10, std::uint32_t(bound) - 1, std::uint32_t(bound), std::uint32_t(bound) + 1,
                                     0x7fffffffu, 0x80000000u, 0xffffffffu};
        struct Manager { bool present; std::uint32_t id, flag; };
        std::vector<Manager> managers{{false, 0, 0}};
        for (const auto id : ids) for (const std::uint32_t flag : {0u, 1u, 0x80u, 0xffu}) managers.push_back({true, id, flag});
        const std::size_t step = bound == 7662 ? 1 : 3;
        for (std::size_t a = 0; a < managers.size(); a += step)
            for (std::size_t b = 0; b < managers.size(); b += step) {
                BucketCase item;
                item.bound = bound;
                item.manager_a = managers[a].present ? w.blocks[0] : 0;
                item.id_a = managers[a].id;
                item.flag_a = managers[a].flag;
                item.manager_b = managers[b].present ? w.blocks[1] : 0;
                item.id_b = managers[b].id;
                item.flag_b = managers[b].flag;
                item.database = 0;
                item.kind = 5;
                out.push_back(bucket_case(w, item, "humans bound " + num(bound) + " a " + num(a) + " b " + num(b)));
            }
    }
    // B. No human: the record's kind byte and the run's flag, the played byte, every kind, the database's answers.
    for (const std::uint32_t record_kind : {0u, 1u, 0x80u})
        for (const std::uint32_t run_flag : {0u, 1u, 0x80u})
            for (const std::uint32_t played : {0u, 1u, 0x80u, 0xffu})
                for (const std::uint32_t kind : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 0x7fu, 0x80u, 0xffu})
                    for (const std::uint32_t database : {0u, 1u, 0x100u, 0x1ffu, 0x80u}) {
                        BucketCase item;
                        item.record_kind = record_kind;
                        item.run_flag = run_flag;
                        item.played = played;
                        item.kind = kind;
                        item.database = database;
                        item.code_30 = 0x7d;
                        item.comp_half = 5;
                        out.push_back(bucket_case(w, item, "kind " + num(kind) + " played " + num(played) + " flags " + num(record_kind) + "/" + num(run_flag) + " database " + hx(database)));
                    }
    // C. The database's rating test: twice the first club's rating at 10,000, the rating itself at 0x157c.
    for (const std::uint32_t rating : {0x8000u, 0xffffu, 0u, 1u, 4999u, 5000u, 5499u, 5500u, 0x7fffu, 0x3fffu, 0x157bu, 0x157cu, 0x2710u})
        for (const std::uint32_t database : {1u, 0x101u}) {
            BucketCase item;
            item.database = database;
            item.rating = rating;
            item.kind = 0;
            out.push_back(bucket_case(w, item, "rating " + num(std::int16_t(rating)) + " database " + hx(database)));
        }
    // D. Kind 8: the round code 0x32's window, and the code 0x30 across every cut.
    const std::uint32_t codes[] = {0x8000u, 0xffffu, 0u, 1u, 0x77u, 0x78u, 0x7cu, 0x7du, 0x81u, 0x82u, 0x87u, 0x88u, 0x8bu, 0x8cu, 0x90u, 0x91u, 0x95u, 0x96u, 0x9bu, 0x9cu, 0x7fffu, 0x100u};
    for (const std::uint32_t code_32 : {0x41eu, 0x41fu, 0x426u, 0x427u, 0u, 0xffffu, 0x8000u, 0x7fffu})
        for (const auto code_30 : codes) {
            BucketCase item;
            item.kind = 8;
            item.database = 0;
            item.code_30 = code_30;
            item.code_32 = code_32;
            out.push_back(bucket_case(w, item, "kind 8 codes " + num(std::int16_t(code_30)) + "/" + num(std::int16_t(code_32))));
        }
    // E. Kind 6: the same cuts, and the competition record's halfword where the original looks at it.
    for (const auto code_30 : codes)
        for (const std::uint32_t half : {0x8000u, 0xffffu, 0u, 5u, 12u, 13u, 0x7fffu, 0x100u, 0x10cu, 0x10du})
            for (const std::uint32_t database : {0u, 0x100u}) {
                BucketCase item;
                item.kind = 6;
                item.database = database;
                item.code_30 = code_30;
                item.comp_half = half;
                out.push_back(bucket_case(w, item, "kind 6 code " + num(std::int16_t(code_30)) + " half " + num(std::int16_t(half))));
            }
    // F. The other kinds by the competition record's rating byte (the halfword's low byte, signed).
    for (const std::uint32_t kind : {0u, 2u, 3u, 4u, 7u, 10u, 0x7fu, 0x80u, 0xffu, 0xf6u})
        for (const std::uint32_t half : {0x80u, 0xffu, 0u, 6u, 7u, 13u, 14u, 0x7fu, 0x100u, 0x10eu, 0xff0eu, 0x8006u, 0x7f0du, 0x1fu})
            for (const std::uint32_t database : {0u, 0x300u}) {
                BucketCase item;
                item.kind = kind;
                item.database = database;
                item.comp_half = half;
                out.push_back(bucket_case(w, item, "kind " + num(std::int8_t(kind)) + " half " + hx(half)));
            }
    // G. The real callee (no answer): a few of the fixture's own states, and each kind with it.
    for (const std::uint32_t kind : {0u, 1u, 5u, 6u, 8u, 2u})
        for (const std::uint32_t played : {1u, 0u}) {
            BucketCase item;
            item.kind = kind;
            item.played = played;
            item.rating = 100;
            out.push_back(bucket_case(w, item, "real database kind " + num(kind) + " played " + num(played)));
        }
}

// ---- the store 0x1029eec0 and the entry after a match 0x1029e9e0 -------------------------------------------------------------------
// One store scenario: the fixture's slot (-1: the bucket's), the index's capacity and the cursor of the bucket the model gives, the file layer's
// answers, the human check's and MATCH_EVENTS' answers, and which arguments are null. Its expectation: the returned value, and on success the
// fixture's slot, the cursor and the index entry.
struct StoreCase {
    std::int32_t slot = -1;
    std::optional<std::int32_t> capacity;
    std::optional<std::uint32_t> cursor;               // the poked cursor of the case's bucket
    BucketCase bucket;                                 // the world that picks the bucket (the database answered)
    bool open_ok = true;
    std::uint32_t seek = 0, write = 1;
    Answers human;                                     // the human check's answers (empty: the real callee)
    std::optional<std::uint32_t> summary;              // MATCH_EVENTS' answer (empty: the real callee)
    bool null_fixture = false, null_record = false, null_events = false;
    bool via_after = false;                            // 0x1029e9e0, with the match's kind byte `match_kind` and the competition equal to the human club's or not
    std::uint32_t match_kind = 0;
    bool human_equal = false, null_match = false;
};
Case store_case(const World& w, std::uint32_t human_value, const std::uint32_t* real_cursors, const StoreCase& st, const std::string& label) {
    Case item{.entry = st.via_after ? 0x1029e9e0u : 0x1029eec0u, .label = std::string(st.via_after ? "after " : "store ") + label};
    BucketCase bc = st.bucket;
    if (st.via_after) bc.record_kind = st.match_kind;  // the build copies the match's byte to the record
    item.memory = bucket_pokes(w, bc);
    item.memory.push_back(w32(w.fixture + fixture::slot, std::uint32_t(st.slot)));
    const auto verdict = model_bucket(bc);
    const std::uint32_t picked = std::uint32_t(verdict.result) & 3;
    if (st.capacity) item.memory.push_back(w32(w.index + index::capacity, std::uint32_t(*st.capacity)));
    if (st.cursor) item.memory.push_back(w32(w.index + index::cursors + 4 * picked, *st.cursor));
    if (st.via_after) {
        item.memory.push_back(w8(w.match + match::kind, st.match_kind));
        item.memory.push_back(w32(w.fixture + fixture::competition, st.human_equal ? human_value : human_value + 1));
    }
    item.answers = joined(file_answers(st.open_ok, st.seek, st.write), st.human);
    if (st.summary) item.answers.push_back({0x10204710, *st.summary});
    item.answers.push_back({0x100c7d00, bc.database.value_or(0)});
    const bool nulls = st.null_fixture || st.null_record || st.null_events || st.null_match;
    if (nulls) item.answers = joined(item.answers, answer_assertion);
    const auto fixture = st.null_fixture ? 0 : w.fixture, record = st.null_record ? 0 : w.record, events = st.null_events ? 0 : w.incidents;
    if (st.via_after) item.registers = {{3, w.index}, {4, st.null_match ? 0 : w.match}, {5, record}};
    else item.registers = {{3, w.index}, {4, fixture}, {5, record}, {6, events}};
    // The store runs when the arguments are there, and (after a match) unless a human club's match is flagged; it succeeds when nothing fails.
    const bool assertion_before_store = st.via_after && (st.null_match || st.null_record);
    const bool store_runs = !assertion_before_store && !(st.via_after && st.human_equal && st.match_kind != 0);
    const bool args_ok = !(st.via_after ? false : (st.null_fixture || st.null_record || st.null_events));
    const bool store_ok = store_runs && args_ok && st.open_ok && st.seek == 0 && st.write == 1;
    const auto real_cursor = real_cursors[picked];
    const auto poked_cursor = st.cursor.value_or(real_cursor);
    const auto capacity_poked = st.capacity;
    item.verify = [=](State& s) {
        const auto result = reg(s, 3);
        if (st.via_after) {
            if (result != (assertion_before_store ? 0u : 1u)) return false;
            count_outcome(outcome_after + (assertion_before_store ? 2 : store_runs ? 0 : 1));
        } else {
            if (result != (store_ok ? 1u : 0u)) return false;
        }
        if (assertion_before_store) return true;
        if (!store_runs) return true;
        if (!store_ok) {
            // A failure ends in the reported assertion: the success flag is cleared.
            count_outcome(outcome_store + 3 + (st.null_fixture ? 0 : st.null_record ? 1 : st.null_events ? 2 : !st.open_ok ? 3 : st.seek != 0 ? (st.slot == -1 ? 4 : 5) : 6));
            return r8(s, w.success_flag_at) == 0;
        }
        const auto slot = std::int32_t(r32(s, w.fixture + fixture::slot));
        if (st.slot != -1 && slot != st.slot) return false;
        const auto entry = r32(s, w.index) + std::uint32_t(slot) * IndexEntry::size;
        if (r32(s, entry) != r32(s, w.fixture + fixture::first_club_id) || r32(s, entry + 4) != r32(s, w.fixture + fixture::second_club_id) ||
            r16(s, entry + 8) != r16(s, w.fixture + fixture::date_b) || r16(s, entry + 10) != r16(s, w.fixture + fixture::date_a)) return false;
        if (st.slot == -1) {
            const std::int32_t cap = capacity_poked ? *capacity_poked : std::int32_t(r32(s, w.index + index::capacity));
            if (std::uint32_t(slot) != poked_cursor) return false;
            const std::int32_t limit = std::int32_t(std::uint32_t(picked + 1) * std::uint32_t(cap)) / 4;
            const bool wraps = std::int32_t(poked_cursor + 1) == limit;
            const auto expected = wraps ? poked_cursor + 1 - std::uint32_t(cap / 4) : poked_cursor + 1;
            if (r32(s, w.index + index::cursors + 4 * picked) != expected) return false;
            count_outcome(outcome_store + (wraps ? 2 : 1));
        } else {
            count_outcome(outcome_store);
        }
        return true;
    };
    return item;
}
void store_cases(State& s, const World& w, std::vector<Case>& out) {
    if (!w.blocks[0] || !w.blocks[1]) return;
    const auto human_value = r32(s, w.human_at);
    std::uint32_t real_cursors[4];
    for (unsigned b = 0; b < 4; ++b) real_cursors[b] = r32(s, w.index + index::cursors + 4 * b);
    // The worlds that pick each bucket.
    const auto world_of_bucket = [&](unsigned b) {
        BucketCase item;
        item.database = 0;
        item.comp_half = 5;
        switch (b) {
        case 0: item.manager_a = w.blocks[0]; item.id_a = 7661; item.flag_a = 1; item.kind = 5; break;
        case 1: item.kind = 5; break;
        case 2: item.played = 0; item.kind = 0; break;
        default: item.record_kind = 1; item.run_flag = 1; break;
        }
        return item;
    };
    const std::vector<Answers> humans = {{}, {{0x1014c2e0, 1}}, {{0x1014c2e0, 0}, {0x1014c2e0, 1}}, {{0x1014c2e0, 0}, {0x1014c2e0, 0}}, {{0x1014c2e0, 0x100}, {0x1014c2e0, 0x101}}};
    struct Failure { const char* name; bool open_ok; std::uint32_t seek, write; bool nf, nr, ne; };
    const Failure failures[] = {{"ok", true, 0, 1, false, false, false}, {"open fails", false, 0, 1, false, false, false}, {"seek 1", true, 1, 1, false, false, false},
                                {"seek -1", true, 0xffffffffu, 1, false, false, false}, {"seek 0x100", true, 0x100, 1, false, false, false},
                                {"write 0", true, 0, 0, false, false, false}, {"write 2", true, 0, 2, false, false, false}, {"write -1", true, 0, 0xffffffffu, false, false, false},
                                {"write 0x10000", true, 0, 0x10000, false, false, false}, {"no fixture", true, 0, 1, true, false, false},
                                {"no record", true, 0, 1, false, true, false}, {"no incidents", true, 0, 1, false, false, true}};
    // A. Each bucket's slot, a fixture slot of its own, with every failure, the human check's answers and MATCH_EVENTS' answers.
    for (const std::int32_t slot : {-1, 0, 1, 7, 9999})
        for (unsigned b = 0; b < (slot == -1 ? 4u : 1u); ++b)
            for (const auto& failure : failures)
                for (std::size_t h = 0; h < humans.size(); ++h)
                    for (const std::optional<std::uint32_t> summary : {std::optional<std::uint32_t>(), std::optional<std::uint32_t>(0), std::optional<std::uint32_t>(5)}) {
                        if (h > 1 && failure.name[0] != 'o') continue;
                        StoreCase st;
                        st.slot = slot;
                        st.bucket = world_of_bucket(b);
                        st.open_ok = failure.open_ok;
                        st.seek = failure.seek;
                        st.write = failure.write;
                        st.null_fixture = failure.nf;
                        st.null_record = failure.nr;
                        st.null_events = failure.ne;
                        st.human = humans[h];
                        st.summary = summary;
                        out.push_back(store_case(w, human_value, real_cursors, st, "slot " + num(slot) + " bucket " + num(b) + " " + failure.name + " human " + num(h) + (summary ? " summary " + num(*summary) : " real summary")));
                    }
    // B. The cursor: at the end of its quarter (the wrap), one before, past it, with capacities of every remainder modulo 4 and negative ones.
    for (unsigned b = 0; b < 4; ++b)
        for (const std::int32_t capacity : {8, 12, 40, 41, 43, 7, 3, 1, 0, -8, -7, 10000, 6, 5, 4, 2}) {
            const std::int32_t limit = std::int32_t(std::uint32_t(b + 1) * std::uint32_t(capacity)) / 4;
            for (const std::int32_t cursor : {limit - 1, limit, limit - 2, limit + 1, 0, 3}) {
                if (cursor < -30 || cursor > 9990) continue;
                StoreCase st;
                st.bucket = world_of_bucket(b);
                st.capacity = capacity;
                st.cursor = std::uint32_t(cursor);
                out.push_back(store_case(w, human_value, real_cursors, st, "bucket " + num(b) + " capacity " + num(capacity) + " cursor " + num(cursor)));
            }
        }
    // C. The real world (no pokes but the files): each of the real fixture's own buckets and slots.
    {
        StoreCase st;
        st.bucket = world_of_bucket(1);
        st.bucket.kind = 1;
        out.push_back(store_case(w, human_value, real_cursors, st, "the real call"));
    }
    // D. The entry after a match: kinds of the match's byte, the human club's competition equal or not, the slot, the file's failures, the null arguments.
    for (const std::uint32_t kind : {0u, 1u, 0x80u, 0xffu})
        for (const bool equal : {false, true})
            for (const std::int32_t slot : {-1, 3})
                for (const auto& failure : failures)
                    for (unsigned b : {0u, 1u, 2u, 3u}) {
                        if (b > 0 && failure.name[0] != 'o') continue;
                        StoreCase st;
                        st.via_after = true;
                        st.match_kind = kind;
                        st.human_equal = equal;
                        st.slot = slot;
                        st.bucket = world_of_bucket(b);
                        st.open_ok = failure.open_ok;
                        st.seek = failure.seek;
                        st.write = failure.write;
                        st.null_record = failure.nr;
                        st.null_match = failure.nf;
                        out.push_back(store_case(w, human_value, real_cursors, st, "kind " + num(kind) + (equal ? " equal" : " other") + " slot " + num(slot) + " bucket " + num(b) + " " + failure.name));
                    }
}

// ---- the record build 0x1029f920 -------------------------------------------------------------------------------------------------
// The incident list's entries: 0x14 bytes at +0x978 of the match's list object, a halfword code at +0, a value at +4, a detail at +5 and a flag at +6;
// the count is the halfword at +6 of the object.
struct Incident { std::uint32_t code, value, detail, flag; };
Memory incident_pokes(const World& w, std::int32_t count, const std::vector<Incident>& list) {
    Memory m;
    m.push_back(w16(w.incidents + 6, std::uint32_t(count)));
    for (std::size_t n = 0; n < list.size(); ++n) {
        const auto at = w.incidents + 0x978 + std::uint32_t(n) * 0x14;
        m.push_back(w16(at, list[n].code));
        m.push_back(w8(at + 4, list[n].value));
        m.push_back(w8(at + 5, list[n].detail));
        m.push_back(w8(at + 6, list[n].flag));
    }
    return m;
}
// The category the model gives a code: ranges as the Ghidra C names them.
int model_category(std::uint32_t raw) {
    const std::int32_t code = std::int16_t(raw);
    if (code == 0x1fcc || (code >= 0x2013 && code <= 0x201b) || code == 0x2114) return 1;
    if (code == 0x1fcd) return 2;
    if (code == 0x1fcf) return 3;
    if (code == 0x1fce) return 4;
    if (code >= 0x1ff5 && code <= 0x1ff8) return 5;
    if (code == 0x1f56 || code == 0x1f57) return 6;
    if (code == 0x2000) return 7;
    if (code == 0x2008) return 8;
    return 0;
}
struct BuildCase {
    std::uint32_t flag = 0;
    bool null_match = false, null_record = false;
    Memory memory;
    Answers answers;
    bool listed = false;                 // the case sets the incident list: the expectation checks the entries kept
    std::int32_t count = 0;
    std::vector<Incident> list;
};
Case build_case(const World& w, const BuildCase& b, const std::string& label) {
    Case item{.entry = 0x1029f920, .registers = {{3, w.index}, {4, b.null_match ? 0 : w.match}, {5, b.null_record ? 0 : w.record}, {6, b.flag}}, .memory = b.memory,
              .label = "build " + label};
    item.answers = b.answers;
    const bool assertion = b.null_match || b.null_record;
    if (assertion) item.answers = joined(item.answers, answer_assertion);
    item.verify = [w, assertion, b](State& s) {
        const auto result = reg(s, 3);
        if (assertion) { count_outcome(outcome_build + 17); return result == 0 && r8(s, w.success_flag_at) == 0; }
        if (result != 1) return false;
        // The header is copied from the fixture and the match.
        if (r32(s, w.record + record::first_club_id) != r32(s, w.fixture + fixture::first_club_id) || r32(s, w.record + record::second_club_id) != r32(s, w.fixture + fixture::second_club_id) ||
            r16(s, w.record + record::date_a) != r16(s, w.fixture + fixture::date_a) || r16(s, w.record + record::date_b) != r16(s, w.fixture + fixture::date_b) ||
            r8(s, w.record + record::kind) != r8(s, w.match + match::kind)) return false;
        // The incidents: up to fifty entries of the model's categories; the count, the terminator and the flag byte.
        unsigned count = 0;
        while (count < record::max_incidents && r8(s, w.record + record::incidents + 4 * count) != 0xff) ++count;
        std::uint32_t seen = 0;
        for (unsigned n = 0; n < count; ++n) {
            const auto category = r8(s, w.record + record::incidents + 4 * n + 2);
            if (category < 1 || category > 8) return false;
            seen |= 1u << category;
            if (r8(s, w.record + record::incidents + 4 * n) > 1) return false;  // only the sign flag is left
        }
        // The entries kept are the first fifty of the listed ones that have a category, by category (the sort only orders them).
        if (b.listed) {
            unsigned expected[9] = {}, kept = 0;
            for (std::int32_t n = 0; n < b.count && std::size_t(n) < b.list.size(); ++n) {
                const auto category = model_category(b.list[std::size_t(n)].code);
                if (category && kept < record::max_incidents) { ++expected[category]; ++kept; }
            }
            unsigned actual[9] = {};
            for (unsigned n = 0; n < count; ++n) ++actual[r8(s, w.record + record::incidents + 4 * n + 2) & 15];
            if (kept != count) return false;
            for (unsigned category = 1; category <= 8; ++category) if (expected[category] != actual[category]) return false;
        }
        for (unsigned category = 1; category <= 8; ++category) if (seen >> category & 1) count_outcome(outcome_build + category);
        count_outcome(outcome_build + 10 + (count == 0 ? 0 : count < 10 ? 1 : count < 50 ? 2 : 3));
        if (count < record::max_incidents) count_outcome(outcome_build + 15);
        if (count == record::max_incidents) count_outcome(outcome_build + 16);
        if (seen >> 7 & 3) { if (r8(s, w.record + record::flags) != 1) return false; count_outcome(outcome_build + 14); }
        return true;
    };
    return item;
}
void build_cases(State& s, const World& w, std::vector<Case>& out, bool full) {
    Rng rng{20261204};
    const auto next = [&] { return rng.next(); };
    const auto pick = [&](std::initializer_list<std::uint32_t> values) { return rng.pick(values); };
    const auto push = [&](BuildCase b, const std::string& label) { out.push_back(build_case(w, b, label)); };
    const Memory none;
    // A. The real call with each flag value (its low byte decides), and the assertions.
    for (const std::uint32_t flag : {0u, 1u, 0x100u, 0x101u, 0x80u, 0xffu, 0xffffff00u, 0x12345601u, 2u}) {
        BuildCase b;
        b.flag = flag;
        push(b, "real flag " + hx(flag));
    }
    for (const bool null_match : {true, false}) {
        BuildCase b;
        b.null_match = null_match;
        b.null_record = !null_match;
        push(b, null_match ? "no match" : "no record");
    }
    { BuildCase b; b.null_match = b.null_record = true; push(b, "no match, no record"); }
    if (!full) return;
    // B. The default date's guard (the constructor runs when it is clear), the level byte, the minute's quotient, the match's kind byte and halfwords.
    for (const std::uint32_t guard : {0u, 1u, 0x80u})
        for (const std::uint32_t level : {0u, 1u, 2u, 3u, 4u, 5u, 0x80u, 0xffu, 0x101u}) {
            BuildCase b;
            b.memory = {w8(w.guard, guard), w8(w.match + match::level, level)};
            push(b, "guard " + hx(guard) + " level " + hx(level));
        }
    for (const std::uint32_t minute : {0u, 1u, 10u, 11u, 12u, 21u, 22u, 54u, 99u, 0xffffu, 0xfff5u, 0xfff4u, 0xffeau, 0xffe9u, 0x7fffu, 0x8000u, 0x8001u, 0x10beu, 0x8288u, 0x7ffeu})
        for (const std::uint32_t kind : {0u, 1u, 0xffu}) {
            BuildCase b;
            b.memory = {w16(w.match + match::minute, minute), w8(w.match + match::kind, kind), w16(w.match + match::half_794a, next() & 0xffff), w16(w.match + match::half_794c, next() & 0xffff)};
            push(b, "minute " + num(std::int16_t(minute)) + " kind " + hx(kind));
        }
    // C. The stadium, the supervisor, the pool value: the table's index (negative: -1), the holder pointer and the ids.
    for (const std::uint32_t stadium : {0xffffffffu, 0xfffffff0u, 0x80000000u, 0u, 1u, 2u, 7u})
        for (const std::uint32_t holder : {0u, 1u})
            for (const std::uint32_t supervisor : {0u, 1u, 2u, 3u}) {
                if (!w.blocks[2] || !w.blocks[3]) break;
                BuildCase b;
                b.memory = {w32(w.match + match::stadium_index, stadium), w32(w.match + match::supervisor, supervisor ? w.blocks[3] : 0)};
                if (supervisor) b.memory.push_back(w32(w.blocks[3], supervisor == 1 ? 5 : supervisor == 2 ? 0xffffffffu : 0x80000000u));
                if (stadium < 1000) b.memory.push_back(w32(w.stadiums + stadium * 0x70 + 0x14, holder ? w.blocks[2] : 0));
                if (holder) b.memory.push_back(w32(w.blocks[2], next()));
                push(b, "stadium " + num(std::int32_t(stadium)) + (holder ? " holder" : " no holder") + " supervisor " + num(supervisor));
            }
    // D. The incident list: each code around every cut alone (a listed one with its flag byte), the null list, the counts, the full list.
    std::vector<std::uint32_t> codes;
    for (const std::uint32_t center : {0x1f56u, 0x1fccu, 0x1fcfu, 0x1ff5u, 0x1ff9u, 0x2000u, 0x2008u, 0x2013u, 0x201bu, 0x2114u})
        for (std::uint32_t d = 0; d < 8; ++d) codes.push_back(center - 3 + d);
    for (const std::uint32_t extra : {0u, 1u, 0x7fffu, 0x8000u, 0xffffu, 0x2f58u, 0x1fd0u, 0x2009u, 0x2012u}) codes.push_back(extra);
    for (const auto code : codes)
        for (const std::uint32_t flag : {0u, 1u, 0x80u}) {
            BuildCase b;
            b.listed = true;
            b.count = 1;
            b.list = {{code, 7, 9, flag}};
            b.memory = incident_pokes(w, b.count, b.list);
            push(b, "incident code " + hx(code) + " flag " + hx(flag));
        }
    for (const std::int32_t count : {0, -1, -32768, 1, 2, 3, 7, 8, 9, 16, 31, 49, 50, 51, 52, 60}) {
        for (unsigned mode = 0; mode < 6; ++mode) {
            std::vector<Incident> list;
            for (std::int32_t n = 0; n < std::max<std::int32_t>(count, 0) && n < 64; ++n) {
                std::uint32_t code = mode == 0 ? pick({0x1fccu, 0x1fcdu, 0x1fcfu, 0x1fceu, 0x1ff5u, 0x1f56u, 0x2000u, 0x2008u, 0x2013u})
                                   : mode == 1 ? 0x1fccu : mode == 2 ? (n % 2 ? 0x2000u : 0x2008u) : mode == 3 ? codes[next() % codes.size()] : mode == 4 ? 0x1fcdu : pick({0x1fccu, 0x1fcdu, 0x1fcfu});
                list.push_back({code, mode == 5 ? next() % 3 : next() % 256, next() % 256, mode == 4 ? 0u : pick({0u, 1u, 0x80u, 0xffu})});
            }
            BuildCase b;
            b.listed = true;
            b.count = count;
            b.list = list;
            b.memory = incident_pokes(w, count, list);
            push(b, "incidents " + num(count) + " mode " + num(mode));
        }
    }
    { BuildCase b; b.memory = {w32(w.match + match::incidents, 0)}; push(b, "no incident list"); }
    // E. Teams and players: random bytes in every field the record copies (the team rows, the statistics halfwords, the referee objects, the lineup's
    // pool values, the captains, the players' rows), a person for each row (the real one, none, a block with an id or a negative one).
    const std::uint32_t row_bytes[] = {0x19, 0x1a, 0x1c, 0xc, 0xf, 0xd, 0xe, 0xa, 0xb, 0x10, 0x11, 0x14, 0x15, 0x13, 0x24, 0x23, 0x25, 0x26, 0x20, 0x17, 0x1f, 0x22, 0x21, 0x1b,
                                       1, 2, 3, 4, 5, 6, 7, 8, 9, 0x12};
    for (unsigned n = 0; n < 160; ++n) {
        BuildCase b;
        b.flag = n % 3 == 0 ? 1 : 0;
        for (std::uint32_t at = 0; at < 0x6c; ++at) b.memory.push_back(w8(w.match + match::teams + at, next()));
        for (std::uint32_t k = 0; k < 20; ++k) b.memory.push_back(w16(w.match + match::team_stats + 2 * k, next()));
        for (std::uint32_t side = 0; side < 2; ++side) {
            b.memory.push_back(w32(w.match + 0xb3b4 + side * match::formation_stride, next() * 0x101u));
            b.memory.push_back(w16(w.match + 0x1f0 + 2 * side, next()));
            const auto referee = w.match + side * 0xd8;
            b.memory.push_back(w32(referee + 0x7acc, next() % 3 == 0 || !w.blocks[4] ? 0u : w.blocks[4]));
            for (std::uint32_t k = 0; k < 3; ++k) b.memory.push_back(w16(referee + 0x7aac + 2 * k, next()));
            for (std::uint32_t player = 0; player < 20; ++player) {
                const auto row = w.match + match::rows + side * match::side_stride + player * match::row_size;
                for (const auto at : row_bytes) b.memory.push_back(w8(row + at, next()));
                for (const std::uint32_t at : {0x48u, 0x4au, 0x4cu}) b.memory.push_back(w16(row + at, next()));
                for (const std::uint32_t at : {0x60u, 0x64u, 0x68u}) b.memory.push_back(w32(row + at, next() * 0x101u));
                if (next() % 12 == 0) b.memory.push_back(w32(row + 0x6c, 0));
                if (next() % 12 == 0) b.memory.push_back(w32(row + 0x70, 0));
            }
        }
        if (w.blocks[4]) b.memory.push_back(w32(w.blocks[4], next()));
        b.memory.push_back(w8(w.match + match::captain_a, next()));
        b.memory.push_back(w8(w.match + match::captain_b, next()));
        push(b, "teams and players " + num(n));
    }
    // F. The squad manager's answers (the lineup kept: the played bytes; the confirmation; the rating and the registration) and the tactics object's.
    for (const std::uint32_t played_a : {0u, 1u, 0x80u})
        for (const std::uint32_t played_b : {0u, 1u})
            for (const std::uint32_t confirm : {0u, 1u, 0x100u, 0x1ffu})
                for (const std::uint32_t rating : {0u, 5u, 0xffu, 0x80u, 0x100u})
                    for (const std::uint32_t register_rating : {0u, 9u}) {
                        BuildCase b;
                        b.memory = {w8(w.fixture + fixture::played, played_a), w8(w.fixture + fixture::away_played, played_b)};
                        b.answers = {{0x104ae570, confirm}, {0x104add10, rating}, {0x104add10, register_rating}, {0x104ad840, 0}};
                        push(b, "squad a " + hx(played_a) + " b " + hx(played_b) + " confirm " + hx(confirm) + " rating " + hx(rating) + "/" + hx(register_rating));
                    }
    // The tactics object (0x103b0a00, a C++ owner the original calls in place, so it cannot be answered on both sides) runs for real: the flag, the
    // played bytes (which side's byte it is asked about) and the rows it indexes.
    for (const std::uint32_t flag : {1u, 0x101u, 0x81u})
        for (const std::uint32_t played_a : {0u, 1u})
            for (const std::uint32_t played_b : {0u, 1u}) {
                BuildCase b;
                b.flag = flag;
                b.memory = {w8(w.fixture + fixture::played, played_a), w8(w.fixture + fixture::away_played, played_b)};
                push(b, "tactics flag " + hx(flag) + " played " + hx(played_a) + "/" + hx(played_b));
            }
    // G. The floats: the rating scale (the double the unit points at) and the players' two floats, over the values the conversion saturates or rounds.
    const std::uint64_t doubles[] = {0x0000000000000000ull, 0x3ff0000000000000ull, 0xbff0000000000000ull, 0x7ff8000000000000ull, 0x7ff0000000000000ull, 0xfff0000000000000ull,
                                     0x4059000000000000ull, 0x3fe0000000000000ull, 0x7e37e43c8800759cull, 0xfe37e43c8800759cull, 0x0000000000000001ull, 0x4070000000000000ull, 0x406fe00000000000ull};
    const std::uint32_t floats[] = {0x00000000u, 0x3f800000u, 0xbf800000u, 0x7fc00000u, 0x7f800000u, 0xff800000u, 0x437f0000u, 0x43800000u, 0x3f000000u, 0xbf000000u, 0x4f000000u,
                                    0xcf000000u, 0x4efffffeu, 0x477fff00u, 0x47000000u, 0xc7000100u, 0x42c80000u, 0x7f7fffffu, 0x00000001u, 0x80000000u, 0x3f7fffffu};
    for (const auto scale : doubles)
        for (unsigned n = 0; n < 5; ++n) {
            BuildCase b;
            b.memory = {w32(w.scale, std::uint32_t(scale >> 32)), w32(w.scale + 4, std::uint32_t(scale))};
            const auto row = w.match + match::rows + (n % 2) * match::side_stride + (next() % 20) * match::row_size;
            b.memory.push_back(w32(row + 0x50, floats[next() % std::size(floats)]));
            b.memory.push_back(w32(row + 0x54, floats[next() % std::size(floats)]));
            push(b, "scale " + hx(std::uint32_t(scale >> 32)) + " " + num(n));
        }
    for (const auto rating : floats)
        for (const auto shirt : floats) {
            BuildCase b;
            const auto row = w.match + match::rows + (next() % 2) * match::side_stride + (next() % 20) * match::row_size;
            b.memory = {w32(row + 0x50, rating), w32(row + 0x54, shirt)};
            push(b, "floats " + hx(rating) + " " + hx(shirt));
        }
    // H. The static default date (a player without a person), and a negative person id.
    for (unsigned n = 0; n < 24; ++n) {
        BuildCase b;
        const auto row = w.match + match::rows + (n % 2) * match::side_stride + (n % 20) * match::row_size;
        b.memory = {w32(row + 0x6c, 0), w16(w.default_date, next()), w16(w.default_date + 2, next()), w8(w.default_date + 4, next())};
        if (n % 3 == 0) b.memory.push_back(w32(row + 0x70, 0));
        push(b, "no person " + num(n));
    }
    for (unsigned n = 0; n < 16; ++n) {
        const auto row = w.match + match::rows + (n % 2) * match::side_stride + (n % 20) * match::row_size;
        const auto person = r32(s, row + 0x6c);
        if (!person) continue;
        BuildCase b;
        b.memory = {w32(person, n % 4 == 0 ? 0xffffffffu : n % 4 == 1 ? 0x80000000u : n % 4 == 2 ? 0u : 0x7fffffffu)};
        push(b, "person id " + num(n));
    }
}

// ---- the comparator 0x102a0f80 ------------------------------------------------------------------------------------------------
std::int32_t model_compare(const std::uint8_t* a, const std::uint8_t* b) {
    const auto first = std::int8_t(a[2]), second = std::int8_t(b[2]);
    std::int32_t difference;
    if ((first == 1 || first == 2 || first == 3) && (second == 1 || second == 2 || second == 3)) difference = 0;
    else if ((first == 7 || first == 8) && (second == 7 || second == 8)) difference = 0;
    else difference = std::int32_t(first) - std::int32_t(second);
    if (difference != 0) return difference;
    if (std::int32_t(a[3]) - std::int32_t(b[3]) != 0) return std::int32_t(a[3]) - std::int32_t(b[3]);
    return (std::int32_t(std::int8_t(a[0])) >> 1) - (std::int32_t(std::int8_t(b[0])) >> 1);
}
void compare_cases(const World& w, std::vector<Case>& out) {
    const auto first = w.record + record::incidents, second = w.record + record::incidents + 4;
    Rng rng{99};
    for (const std::uint32_t category_a : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 0x7fu, 0x80u, 0xffu})
        for (const std::uint32_t category_b : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 0x7fu, 0x80u, 0xffu})
            for (const auto& values : std::vector<std::pair<std::uint32_t, std::uint32_t>>{{0, 0}, {1, 0}, {0, 1}, {0x80, 0x7f}, {0x7f, 0x80}, {0xff, 0}, {0, 0xff}, {5, 5}})
                for (const auto& orders : std::vector<std::pair<std::uint32_t, std::uint32_t>>{{0, 0}, {2, 0}, {0, 2}, {1, 0}, {0x7e, 0x7f}, {0x80, 0x7f}, {0xff, 0xfe}, {0xfe, 0xff}, {0x81, 0x80}, {3, 3}}) {
                    // The categories' grid is sampled: every pair with the extreme values, a third of the rest.
                    if (rng.next() % 3 == 0 && !(values.first == 0 && values.second == 0)) continue;
                    std::uint8_t a[4] = {std::uint8_t(orders.first), std::uint8_t(rng.next()), std::uint8_t(category_a), std::uint8_t(values.first)};
                    std::uint8_t b[4] = {std::uint8_t(orders.second), std::uint8_t(rng.next()), std::uint8_t(category_b), std::uint8_t(values.second)};
                    Case item{.entry = 0x102a0f80, .registers = {{3, first}, {4, second}}, .label = "compare " + num(category_a) + "/" + num(category_b) + " values " + num(values.first) + "/" + num(values.second) +
                                                                                                   " orders " + hx(orders.first) + "/" + hx(orders.second)};
                    for (unsigned k = 0; k < 4; ++k) { item.memory.push_back(w8(first + k, a[k])); item.memory.push_back(w8(second + k, b[k])); }
                    const auto expected = model_compare(a, b);
                    const unsigned klass = expected == 0 ? 4 : std::int8_t(a[2]) != std::int8_t(b[2]) && !((std::int8_t(a[2]) >= 1 && std::int8_t(a[2]) <= 3 && std::int8_t(b[2]) >= 1 && std::int8_t(b[2]) <= 3) ||
                                                                                                           ((std::int8_t(a[2]) == 7 || std::int8_t(a[2]) == 8) && (std::int8_t(b[2]) == 7 || std::int8_t(b[2]) == 8))) ? 1u
                                         : a[3] != b[3] ? 2u : 3u;
                    item.verify = [expected, klass](State& s) { count_outcome(outcome_compare + klass); return std::int32_t(reg(s, 3)) == expected; };
                    out.push_back(std::move(item));
                }
}

void stats_cases(State& s, std::vector<Case>& out) {
    if (s.pc != 0x1029e9e0 && s.pc != 0x1029f920) return;
    const auto w = world_of(s);
    // The entry state has the whole store; the nested state (another stack depth) only the build and the comparator.
    if (s.pc == 0x1029e9e0) {
        bucket_cases(w, out);
        store_cases(s, w, out);
        build_cases(s, w, out, true);
    } else {
        build_cases(s, w, out, false);
    }
    compare_cases(w, out);
}
const bool registered = [] {
    registry().blocks.emplace_back("match stats", stats_cases);
    return true;
}();
}

void print_stats_outcomes() {
    std::cout << "\nstats bucket paths (human a, human b, flagged run, not played kind 1, not played, database + rating, database, kind 1, kinds 5 9, kind 8 window, kind 8, kind 6 by code, "
                 "kind 6 by half, default >13, 7..13, other; real callee):";
    for (unsigned n = 0; n < 16; ++n) std::cout << ' ' << outcome_count(outcome_bucket + n);
    std::cout << " ; " << outcome_count(outcome_bucket + 19);
    std::cout << "\nstats store (fixture slot, bucket slot, wrapped; failures: no fixture, no record, no incidents, open, seek with a bucket slot, seek, write):";
    for (unsigned n = 0; n < 10; ++n) std::cout << ' ' << outcome_count(outcome_store + n);
    std::cout << "\nstats after a match (stored, kept off the file, assertion): " << outcome_count(outcome_after) << ' ' << outcome_count(outcome_after + 1) << ' ' << outcome_count(outcome_after + 2);
    std::cout << "\nstats build (categories 1..8 present; counts 0, <10, <50, 50; flag byte; terminator; fifty; assertion):";
    for (unsigned n = 1; n <= 8; ++n) std::cout << ' ' << outcome_count(outcome_build + n);
    std::cout << " |";
    for (unsigned n = 10; n <= 17; ++n) std::cout << ' ' << outcome_count(outcome_build + n);
    std::cout << "\nstats comparator (groups, category, value, order, equal):";
    for (unsigned n = 0; n < 5; ++n) std::cout << ' ' << outcome_count(outcome_compare + n);
    std::cout << '\n';
}
}
