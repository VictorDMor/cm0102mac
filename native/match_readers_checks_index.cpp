// cm-match-readers-checks, MATCH_STATS.CPP's store lifecycle: the constructor 0x1029e610, the destructor 0x1029e970, the slot query 0x1029eb20, the
// record reader 0x1029ec40, the fixture lookup 0x1029f600 and the index's load 0x102a07b0 and save 0x102a0bd0, against their generated bodies. No
// capture reaches any of these seven (the design's census), so the world is the runtime snapshot `stats_after` (the entry after a match: a real
// index, with entries, cursors and the TOC's cells), the cases poke the real index's fields (undone after each case), build synthetic objects in the
// scratch area or the game's own allocator, and a per-case service plays the file layer, the zip layer, the file-spec glue and FIX_MAN's iterator:
// each records what the routine passes it (the arguments, the bytes it writes, the stack words it leaves for the callee) and answers what the case
// scripts (a failure at the nth transfer, a missing file, a CD that is not there). The expectations are independent of the rewrite: the file
// layer's calls in order, the bytes of the index's serialization (count, entries, cursors, capacity, saved word, big-endian) against the model,
// and the fields the constructor and the load leave.
#include "match_readers_checks.hpp"
#include "match_stats.hpp"
#include "match_stats_adapter.hpp"
#include "match_stats_detail.hpp"
#include "routine_check.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>

using namespace cm::aot;
namespace ce = cm::aot::competition_engine_checks;
using ce::Case;
using ce::w8;
using ce::w16;
using ce::w32;
using namespace cm::aot::match_stats;
namespace text = cm::aot::match_stats::detail::text;

namespace cm::aot::match_readers_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90;
std::uint32_t r32(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<4>(at)); }
std::uint32_t r8(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<1>(at)); }
std::uint32_t toc_cell(State& s, std::int32_t slot) { return r32(s, program_toc + std::uint32_t(slot)); }
std::uint32_t reg(State& s, unsigned n) { guest::Cpu c(s); return c.r(n); }
std::string num(std::int64_t value) { return std::to_string(value); }
using Memory = std::vector<ce::Write>;
using Answers = std::vector<std::pair<std::uint32_t, std::uint32_t>>;
const Answers answer_assertion = {{0x10739890, 0}, {0x10768810, 0x1000}, {0x1077b720, 0}, {0x10769b60, 0}};

// Outcome classes (the family's table: MATCH_STATS' are 300..511).
constexpr unsigned outcome_slot = 400;       // + 0 held, 1 clubs differ, 2 date differs, 3 no slot (-1), 4 assertion
constexpr unsigned outcome_read = 410;       // + 0 ok, 1 no slot (-1), 2 slot out of range, 3 no buffer, 4 open, 5 seek, 6 read
constexpr unsigned outcome_find = 420;       // + 0 found first row, 1 found later row, 2 none, 3 slot out of range, 4 no out
constexpr unsigned outcome_destroy = 430;    // + 0 null, 1 entries and object, 2 entries only, 3 no entries
constexpr unsigned outcome_construct = 440;  // + 0 new file, 1 loaded, 2 load failed then new, 3 CD retried, 4 allocation, 5 open, 6 write, 7 no entries written
constexpr unsigned outcome_load = 450;       // + 0 ok, 1 no file, 2 no member, 3..7 short transfer at count entries cursors capacity saved, 8 allocation
constexpr unsigned outcome_save = 460;       // + 0 ok, 1 no file, 2 no member (the game exits), 3..7 short transfer at count entries cursors capacity saved

constexpr std::uint32_t area = ce::scratch_base;
constexpr std::uint32_t file_handle = area + 0x10000, file_path = area + 0x10100;
constexpr std::uint32_t synthetic_index = area + 0x20000, synthetic_entries = area + 0x21000, record_buffer = area + 0x22000,
                        out_buffer = area + 0x24000, zip_stream = area + 0x25000, zip_file_object = area + 0x25100;

// A block of the game's own allocator, by the routine the original allocates with (operator new 0x10773520, the array allocator 0x107735f0).
std::uint32_t heap_block(State& s, std::uint32_t size, std::uint32_t entry = 0x10773520) {
    const auto registers = s.registers;
    const auto pc = s.pc;
    guest::Cpu c(s);
    c.set(2, program_toc);
    c.set(3, size);
    c.set_lr(return_sentinel);
    s.pc = entry;
    s.budget = s.executed + 4'000'000'000ULL;
    std::uint32_t block = 0;
    try { run_until(s, return_sentinel); block = c.r(3); } catch (const std::exception& error) { std::fprintf(stderr, "index world: no block (%s)\n", error.what()); }
    s.registers = registers;
    s.pc = pc;
    return block;
}
std::string c_string(State& s, std::uint32_t at) {
    std::string text;
    for (unsigned n = 0; n < 48; ++n) { const auto byte = r8(s, at + n); if (!byte) break; text.push_back(char(byte)); }
    return text;
}

struct Rng {
    std::uint32_t seed;
    std::uint32_t next() { seed = seed * 1103515245u + 12345u; return seed >> 8; }
    std::uint32_t below(std::uint32_t n) { return next() % n; }
};

bool trace_enabled = std::getenv("CM_MATCH_READERS_INDEX_TRACE") != nullptr;
// ---- the services the lifecycle's callees get ---------------------------------------------------------------------------------------
// What a case scripts, and what the run records. The file layer: the path (0x10746280), the open (0x10739de0: a handle or 0), the seek (0x10777f10),
// the read (0x10775fe0) and write (0x10776360) of records, the close (0x107766f0); the file-spec glue (0x1077fee0: the answers in order, the last
// repeating); the zip layer (0x107475b0 open, 0x10747a80 read, 0x10747cc0 write, 0x10747900 close); FIX_MAN's lookup and its iterator.
struct Script {
    bool open_ok = true;
    std::uint32_t seek = 0, read = 1, write = 1;
    std::optional<unsigned> write_fails_at;                  // the nth write (from 1) answers `write`; the others the count
    std::vector<std::uint32_t> spec = {0};                    // the glue's answers
    std::uint32_t zip_open = zip_stream;                      // 0: the member is not there
    std::optional<unsigned> zip_fails_at;                     // the nth transfer (from 1) is short by `zip_short`
    std::uint32_t zip_short = 0xffffffffu;                    // the short transfer's answer: 0xffffffff means count - 1, else the value
    std::vector<std::uint8_t> zip_input;                      // the bytes a read serves
    std::vector<std::uint32_t> nodes;                         // the list the fixture lookup builds in the iterator: its nodes, in order
};
struct Run {
    std::vector<std::string> log;
    std::vector<std::uint8_t> written;                        // the zip layer's bytes in order, the file layer's zero records counted
    std::uint64_t file_bytes = 0;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> transfers;  // (size, count) of each zip transfer
    std::vector<std::vector<std::uint8_t>> names;             // the file spec's names
    std::size_t cursor = 0;
    unsigned spec_calls = 0, writes = 0, transfers_seen = 0;
    unsigned seen[16] = {};                                   // served calls per snapshot slot
    bool iterator_ok = true;                                  // the iterator's address as the lookup is given it
    std::uint32_t lookup_stack[2] = {0, 0}, lookup_regs[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    std::uint32_t path_args[2] = {0, 0}, open_mode = 0, close_arg = 0, write_args[4] = {0, 0, 0, 0}, zip_open_args[5] = {0, 0, 0, 0, 0}, seek_args[3] = {0, 0, 0};
    std::string mode;
};
using ScriptPtr = std::shared_ptr<Script>;
using RunPtr = std::shared_ptr<Run>;

// The family harness compares only the arguments a callee reads, not the non-volatile registers (they matter to the replays' import comparison, which no
// capture of these routines reaches). So each served call writes r13-r31 into guest scratch memory, where the comparison of the two sides' memory sees them: the
// k-th call of a kind has its place (the thirty-first and later share the last).
constexpr std::uint32_t register_image = area + 0x80000;
void snapshot(State& s, Run& run, unsigned slot) {
    guest::Cpu c(s);
    const auto ordinal = std::min(run.seen[slot]++, 31u);
    const auto at = register_image + slot * 0x1000 + ordinal * 0x80;
    for (unsigned n = 13; n < 32; ++n) s.memory.write<4>(at + (n - 13) * 4, c.r(n));
}
void serve_spec(State& s, const Script& script, Run& run) {
    guest::Cpu c(s);
    snapshot(s, run, 6);
    ++run.spec_calls;
    run.log.push_back("spec");
    const auto name = c.r(5);
    std::vector<std::uint8_t> bytes;
    const auto length = r8(s, name);
    for (std::uint32_t n = 0; n <= length; ++n) bytes.push_back(std::uint8_t(r8(s, name + n)));
    run.names.push_back(bytes);
    c.set(3, script.spec[std::min<std::size_t>(run.spec_calls - 1, script.spec.size() - 1)]);
}
bool serve_import(State& s, const Script& script, Run& run, const std::string& name) {
    if (name != "CarbonLib::FSMakeFSSpec") return false;
    serve_spec(s, script, run);
    s.pc = guest::Cpu(s).lr();
    return true;
}
bool serve(State& s, const Script& script, Run& run) {
    guest::Cpu c(s);
    if (trace_enabled && std::getenv("CM_MATCH_READERS_INDEX_CALLS")) std::cerr << "dispatch " << std::hex << s.pc << std::dec << '\n';
    const auto back = [&] { s.pc = c.lr(); return true; };
    switch (s.pc) {
    case 0x10746280:
        snapshot(s, run, 0);
        run.log.push_back("path");
        run.path_args[0] = c.r(3);
        run.path_args[1] = c.r(4);
        c.set(3, file_path);
        return back();
    case 0x10739de0:
        snapshot(s, run, 1);
        run.log.push_back("open");
        run.mode = c_string(s, c.r(4));
        c.set(3, script.open_ok ? file_handle : 0);
        return back();
    case 0x10777f10:
        snapshot(s, run, 2);
        run.log.push_back("seek " + std::to_string(c.r(4)));
        run.seek_args[0] = c.r(3); run.seek_args[1] = c.r(4); run.seek_args[2] = c.r(5);
        c.set(3, script.seek);
        return back();
    case 0x10775fe0:
    case 0x10776000:  // the wrapper's callee: the generated original inlines the wrapper, so only this inner call reaches the dispatcher there
        snapshot(s, run, 3);
        run.log.push_back("read");
        c.set(3, script.read);
        return back();
    case 0x10776360: {
        ++run.writes;
        snapshot(s, run, 4);
        run.log.push_back("write");
        for (unsigned n = 0; n < 4; ++n) run.write_args[n] = c.r(3 + n);
        const auto bytes = std::uint64_t(c.r(4)) * c.r(5);
        for (std::uint32_t n = 0; n < c.r(4) && n < 0x1000; ++n) if (r8(s, c.r(3) + n) != 0) run.log.push_back("nonzero");
        run.file_bytes += bytes;
        c.set(3, script.write_fails_at && run.writes == *script.write_fails_at ? script.write : c.r(5));
        return back();
    }
    case 0x107766f0:
        snapshot(s, run, 5);
        run.log.push_back("close");
        run.close_arg = c.r(3);
        c.set(3, 0);
        return back();
    case 0x1077fee0:
        // The glue saves the caller's TOC where the caller reloads it. (The generated original reaches the glue without a dispatch: its import, named
        // CarbonLib::FSMakeFSSpec, is served by serve_import.)
        s.memory.write<4>(c.r(1) + 0x14, c.r(2));
        serve_spec(s, script, run);
        return back();
    case 0x107475b0:
        snapshot(s, run, 7);
        run.log.push_back("zopen");
        for (unsigned n = 0; n < 5; ++n) run.zip_open_args[n] = c.r(3 + n);
        c.set(3, script.zip_open);
        return back();
    case 0x10747a80:
    case 0x10747cc0: {
        const bool reading = s.pc == 0x10747a80;
        snapshot(s, run, reading ? 8 : 9);
        ++run.transfers_seen;
        const auto size = c.r(4), count = c.r(5), dest = c.r(3);
        run.transfers.emplace_back(size, count);
        run.log.push_back(std::string(reading ? "zread " : "zwrite ") + std::to_string(size) + "x" + std::to_string(count));
        const bool fails = script.zip_fails_at && run.transfers_seen == *script.zip_fails_at;
        std::uint32_t moved = count;
        if (fails) moved = script.zip_short == 0xffffffffu ? count - 1 : script.zip_short;
        const auto bytes = std::uint64_t(size) * std::min<std::uint32_t>(moved, count);
        if (bytes > 0x100000) return false;
        for (std::uint64_t n = 0; n < bytes; ++n) {
            if (reading) s.memory.write<1>(dest + std::uint32_t(n), run.cursor < script.zip_input.size() ? script.zip_input[run.cursor++] : 0);
            else run.written.push_back(std::uint8_t(r8(s, dest + std::uint32_t(n))));
        }
        c.set(3, moved);
        return back();
    }
    case 0x10747900:
        snapshot(s, run, 10);
        run.log.push_back("zclose");
        s.memory.write<4>(c.r(3), 0);
        return back();
    case 0x1048b180: {
        // FIX_MAN's lookup fills the iterator's list (the iterator is the frame's sp + 0x50: the ninth register argument): its count, head and tail. The
        // generated original runs the list's constructor, `next` and destructor in place (they are never dispatched there), so they run for real on both
        // sides over the nodes the case allocated from the game's allocator: a node holds its row's block at +0 and the next node at +8.
        snapshot(s, run, 11);
        run.log.push_back("lookup");
        for (unsigned n = 0; n < 8; ++n) run.lookup_regs[n] = c.r(3 + n);
        run.lookup_stack[0] = r32(s, c.r(1) + 0x38);
        run.lookup_stack[1] = r32(s, c.r(1) + 0x3c);
        run.iterator_ok = run.iterator_ok && c.r(9) == c.r(1) + 0x50;
        const auto list = c.r(9);
        s.memory.write<2>(list, std::uint32_t(script.nodes.size()));
        s.memory.write<4>(list + 4, script.nodes.empty() ? 0 : script.nodes.front());
        s.memory.write<4>(list + 8, script.nodes.empty() ? 0 : script.nodes.back());
        c.set(3, 1);
        return back();
    }
    case 0x10738c20: {
        // The list's destructor (0x10738c20): the generated original runs it in place, where each node's release (0x10738ba0) is dispatched and answered
        // by the harness (a node is never freed); the rewrite's call is dispatched, so the harness would answer the whole destructor and a mutated node
        // pointer would fault on the original side only. Here it walks the list as the original does: head = node->next after each node.
        const auto list = c.r(3);
        run.iterator_ok = run.iterator_ok && list == c.r(1) + 0x50 && c.r(4) == 0xffffffffu;
        if (list != 0) {
            for (auto head = r32(s, list + 4); head != 0; head = r32(s, list + 4)) {
                const auto next = r32(s, head + 8);
                s.memory.write<4>(list + 4, next);
            }
        }
        return back();
    }
    default: return false;
    }
}
// A case's service and its run record, reset at the start of each side's run.
struct Harness {
    ScriptPtr script = std::make_shared<Script>();
    RunPtr run = std::make_shared<Run>();
    void install(Case& item) {
        auto script_ = script;
        auto run_ = run;
        item.setup = [run_](State&) { *run_ = Run{}; };
        item.answers = answer_assertion;
        item.service = [script_, run_](State& s) { return serve(s, *script_, *run_); };
        item.import_service = [script_, run_](State& s, const std::string& name) { return serve_import(s, *script_, *run_, name); };
    }
};
std::string join(const std::vector<std::string>& items) {
    std::string text;
    for (const auto& item : items) text += (text.empty() ? "" : ", ") + item;
    return text;
}
bool expect_log(const char* what, const Run& run, const std::vector<std::string>& expected) {
    if (run.log == expected) return true;
    if (trace_enabled) std::cerr << what << ": log [" << join(run.log) << "] expected [" << join(expected) << "]\n";
    return false;
}

// ---- the world -------------------------------------------------------------------------------------------------------------------------
struct World {
    std::uint32_t index = 0, entries = 0, flag_at = 0, pool = 0, message_buffer = 0;
    std::int32_t capacity = 0;
    std::uint32_t blocks[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    std::uint32_t arrays[4] = {0, 0, 0, 0};
};
World world_of(State& s) {
    World w;
    w.index = reg(s, 3);
    w.entries = r32(s, w.index + index::entries);
    w.capacity = std::int32_t(r32(s, w.index + index::capacity));
    w.flag_at = toc_cell(s, -0x7bac);
    w.pool = toc_cell(s, -0x5174);
    w.message_buffer = toc_cell(s, -0x7ba8);
    for (auto& block : w.blocks) block = heap_block(s, 0x600);
    for (auto& block : w.arrays) block = heap_block(s, 0x600, 0x107735f0);
    if (trace_enabled) std::cerr << "index world: r1 " << std::hex << reg(s, 1) << "; ";
    if (trace_enabled) std::cerr << "index world: index " << std::hex << w.index << " entries " << w.entries << " capacity " << std::dec << w.capacity << " count "
                                 << std::int32_t(r32(s, w.index + index::count)) << " cursors " << r32(s, w.index + 8) << ' ' << r32(s, w.index + 12) << ' '
                                 << r32(s, w.index + 16) << ' ' << r32(s, w.index + 20) << " saved word " << r32(s, w.index + 0x18) << '\n';
    return w;
}
Memory flag_set(const World& w) { return {w8(w.flag_at, 1)}; }

// ---- the slot query 0x1029eb20 ---------------------------------------------------------------------------------------------------------
void slot_cases(const World& w, std::vector<Case>& out) {
    if (w.capacity < 4) return;
    Rng rng{7};
    const auto cap0 = w.capacity;
    // The slots around the index's ends and a few inside, with the capacity as it is and poked to the cut values (a slot beyond the real entries stays
    // out of the cases that read it).
    const std::int32_t slots[] = {std::int32_t(0x80000000), -0x7fffffff, -3, -2, -1, 0, 1, 2, cap0 / 2, cap0 - 2, cap0 - 1, cap0, cap0 + 1, 0x7ffffffe, 0x7fffffff};
    const std::optional<std::int32_t> capacities[] = {std::nullopt, 0, 1, 2, -1, std::int32_t(0x80000000), std::int32_t(0x80000001), 0x7fffffff, cap0 - 1, cap0 + 1, 5};
    for (const auto capacity : capacities)
        for (const auto n : slots) {
            const std::int32_t cap = capacity ? *capacity : cap0;
            const bool in_range = n >= -1 && n <= std::int32_t(std::uint32_t(cap) - 1);
            // A slot that is read must lie inside the real entries.
            if (in_range && n >= 0 && n >= cap0) continue;
            for (unsigned variant = 0; variant < (in_range && n >= 0 ? 12u : 1u); ++variant) {
                const std::uint32_t entry = w.entries + std::uint32_t(n) * IndexEntry::size;
                const std::uint32_t a = 0x11110000u + rng.below(0x10000), b = 0x22220000u + rng.below(0x10000), db = rng.below(0x10000), da = rng.below(0x10000);
                Memory memory;
                if (capacity) memory.push_back(w32(w.index + index::capacity, std::uint32_t(cap)));
                memory.push_back(w8(w.flag_at, 1));
                std::uint32_t qa = a, qb = b, q7 = db, q8 = da;
                unsigned outcome = 0;
                bool expected = false;
                if (in_range && n >= 0) {
                    memory.push_back(w32(entry, a)); memory.push_back(w32(entry + 4, b)); memory.push_back(w16(entry + 8, db)); memory.push_back(w16(entry + 10, da));
                    // The query: the entry's clubs in either order, then dates equal in their low halves (the high halves of r7 and r8 are free), or one thing off.
                    switch (variant) {
                    case 0: break;                                                     // held
                    case 1: std::swap(qa, qb); break;                                  // held, the clubs the other way
                    case 2: q7 |= 0xabcd0000u; q8 |= 0x12340000u; break;               // held: the high halves are not compared
                    case 3: qa = a + 1; outcome = 1; break;
                    case 4: qb = b + 1; outcome = 1; break;
                    case 5: qa = b; qb = b; outcome = 1; break;                        // the second club twice
                    case 6: q7 = db ^ 1; outcome = 2; break;
                    case 7: q8 = da ^ 0x8000; outcome = 2; break;
                    case 8: qa = b; qb = a + 1; outcome = 1; break;                    // the first matches the entry's second only
                    case 9: q7 = db + 0x10000; q8 = da + 0x20000; break;               // held
                    case 10: qa = b; qb = a; q7 = db ^ 0x100; outcome = 2; break;      // the other order with a date off
                    default: qa = a; qb = a; outcome = 1; break;                       // the first club twice
                    }
                    expected = outcome == 0;
                } else {
                    outcome = n == -1 && in_range ? 3 : 4;
                }
                Case item{.entry = 0x1029eb20, .registers = {{3, w.index}, {4, std::uint32_t(n)}, {5, qa}, {6, qb}, {7, q7}, {8, q8}}, .memory = memory,
                          .label = "slot " + num(n) + " capacity " + num(cap) + " variant " + num(variant)};
                if (outcome == 4) item.answers = answer_assertion;
                item.verify = [=](State& s) {
                    count_outcome(outcome_slot + outcome);
                    if (reg(s, 3) != (expected ? 1u : 0u)) return false;
                    return (r8(s, w.flag_at) == 0) == (outcome == 4);
                };
                out.push_back(std::move(item));
            }
        }
}

// ---- the record reader 0x1029ec40 ------------------------------------------------------------------------------------------------------
void read_cases(const World& w, std::vector<Case>& out) {
    if (w.capacity < 4) return;
    const auto cap0 = w.capacity;
    const std::int32_t slots[] = {std::int32_t(0x80000000), -2, -1, 0, 1, cap0 - 1, cap0, cap0 + 1, 0x7fffffff};
    for (const auto n : slots)
        for (const std::optional<std::int32_t> capacity : {std::optional<std::int32_t>(), std::optional<std::int32_t>(0), std::optional<std::int32_t>(1),
                                                             std::optional<std::int32_t>(std::int32_t(0x80000000)), std::optional<std::int32_t>(0x7fffffff)})
            for (const bool buffer : {true, false})
                for (const bool open_ok : {true, false})
                    for (const std::uint32_t seek : {0u, 1u, 0xffffffffu, 0x100u})
                        for (const std::uint32_t read : {1u, 0u, 2u, 0xffffffffu, 0x10000u}) {
                            if (!open_ok && (seek != 0 || read != 1)) continue;
                            if (seek != 0 && read != 1) continue;
                            const std::int32_t cap = capacity ? *capacity : cap0;
                            const bool in_range = n >= 0 && n <= std::int32_t(std::uint32_t(cap) - 1);
                            Harness h;
                            h.script->open_ok = open_ok;
                            h.script->seek = seek;
                            h.script->read = read;
                            Memory memory = flag_set(w);
                            if (capacity) memory.push_back(w32(w.index + index::capacity, std::uint32_t(cap)));
                            Case item{.entry = 0x1029ec40, .registers = {{3, w.index}, {4, std::uint32_t(n)}, {5, buffer ? record_buffer : 0}}, .memory = memory,
                                      .label = "read " + num(n) + " capacity " + num(cap) + (buffer ? "" : " no buffer") + (open_ok ? "" : " open fails") +
                                                                           " seek " + num(seek) + " read " + num(read)};
                            h.install(item);
                            std::vector<std::string> expected;
                            unsigned outcome;
                            bool ok = false, report = true;
                            if (n == -1) { outcome = 1; report = false; }
                            else if (!in_range) outcome = 2;
                            else if (!buffer) outcome = 3;
                            else {
                                expected = {"path", "open"};
                                if (!open_ok) outcome = 4;
                                else {
                                    expected.push_back("seek " + num(std::uint32_t(n) * 0xdfc));
                                    if (seek != 0) { outcome = 5; expected.push_back("close"); }
                                    else {
                                        expected.push_back("read");
                                        expected.push_back("close");
                                        if (read != 1) outcome = 6; else { outcome = 0; ok = true; report = false; }
                                    }
                                }
                            }
                            auto run = h.run;
                            const auto pool = w.pool;
                            item.verify = [=](State& s) {
                                count_outcome(outcome_read + outcome);
                                if (reg(s, 3) != (ok ? 1u : 0u)) return false;
                                if ((r8(s, w.flag_at) == 0) != report) return false;
                                if (!expect_log("read", *run, expected)) return false;
                                if (expected.size() >= 2 && (run->path_args[0] != pool + text::folder || run->path_args[1] != pool + text::name || run->mode != "rb")) return false;
                                if (expected.size() >= 3 && expected[2].starts_with("seek") && run->seek_args[2] != 0) return false;
                                if (expected.size() >= 3 && expected[2].starts_with("seek") && run->seek_args[0] != file_handle) return false;
                                if (!expected.empty() && expected.back() == "close" && run->close_arg != file_handle) return false;
                                return true;
                            };
                            out.push_back(std::move(item));
                        }
}

// ---- the fixture lookup 0x1029f600 ------------------------------------------------------------------------------------------------------
void find_cases(const World& w, std::vector<Case>& out) {
    if (w.capacity < 4) return;
    Rng rng{11};
    const auto cap0 = w.capacity;
    // The lookup's rows: 0x60 bytes of random content each in a block of the array allocator (what a list node owns), the clubs' ids at +0xc and +0x10;
    // the nodes (0x10 bytes) are blocks of operator new, as the node constructor 0x10738b20 makes them.
    constexpr unsigned row_count = 3;
    if (!w.arrays[row_count - 1] || !w.blocks[row_count - 1]) return;
    for (const std::int32_t n : {std::int32_t(0x80000000), -2, -1, 0, 1, cap0 - 1, cap0, 0x7fffffff})
        for (const std::optional<std::int32_t> capacity : {std::optional<std::int32_t>(), std::optional<std::int32_t>(0), std::optional<std::int32_t>(std::int32_t(0x80000000))})
            for (const bool out_given : {true, false})
                for (unsigned layout = 0; layout < 10; ++layout) {
                    const std::int32_t cap = capacity ? *capacity : cap0;
                    const bool in_range = n >= 0 && n <= std::int32_t(std::uint32_t(cap) - 1);
                    if (in_range && n >= cap0) continue;
                    if (!(in_range && out_given) && layout != 0) continue;
                    const std::uint32_t entry = w.entries + std::uint32_t(n) * IndexEntry::size;
                    const std::uint32_t first = 0x31000000u + rng.below(0x1000), second = 0x32000000u + rng.below(0x1000), db = rng.below(0x10000), da = rng.below(0x10000);
                    Memory memory = flag_set(w);
                    if (capacity) memory.push_back(w32(w.index + index::capacity, std::uint32_t(cap)));
                    if (in_range) { memory.push_back(w32(entry, first)); memory.push_back(w32(entry + 4, second)); memory.push_back(w16(entry + 8, db)); memory.push_back(w16(entry + 10, da)); }
                    // The walk: which of the rows hold the slot's second club (as their first or second club) and where the walk ends.
                    std::vector<std::uint32_t> nodes;
                    std::vector<int> matching;  // 0 none, 1 first, 2 second
                    switch (layout) {
                    case 0: matching = {1}; break;
                    case 1: matching = {2}; break;
                    case 2: matching = {0, 1}; break;
                    case 3: matching = {0, 0, 2}; break;
                    case 4: matching = {0, 0, 0}; break;
                    case 5: matching = {}; break;
                    case 6: matching = {1, 2}; break;
                    case 7: matching = {0, 2, 1}; break;
                    case 8: matching = {3}; break;  // both clubs equal the second club
                    default: matching = {0}; break;
                    }
                    std::vector<std::uint8_t> expected_copy;
                    std::int32_t found = -1;
                    for (std::size_t k = 0; k < matching.size() && k < row_count; ++k) {
                        const auto row = w.arrays[k], node = w.blocks[k];
                        nodes.push_back(node);
                        std::uint8_t bytes[0x60];
                        for (auto& byte : bytes) byte = std::uint8_t(rng.next());
                        std::uint32_t id_a = 0x41000000u + std::uint32_t(k) * 7 + rng.below(100), id_b = 0x42000000u + std::uint32_t(k) * 7 + rng.below(100);
                        if (matching[k] == 1 || matching[k] == 3) id_a = second;
                        if (matching[k] == 2 || matching[k] == 3) id_b = second;
                        for (unsigned b = 0; b < 4; ++b) { bytes[0xc + b] = std::uint8_t(id_a >> (24 - 8 * b)); bytes[0x10 + b] = std::uint8_t(id_b >> (24 - 8 * b)); }
                        for (unsigned b = 0; b < 0x60; ++b) memory.push_back(w8(row + b, bytes[b]));
                        memory.push_back(w32(node, row));
                        memory.push_back(w16(node + 4, 0x50));
                        memory.push_back(w32(node + 8, k + 1 < matching.size() && k + 1 < row_count ? w.blocks[k + 1] : 0));
                        memory.push_back(w32(node + 12, 0));
                        if (matching[k] != 0 && found < 0) { found = std::int32_t(k); expected_copy.assign(bytes, bytes + 0x50); }
                    }
                    for (unsigned b = 0; b < 0x60; ++b) memory.push_back(w8(out_buffer + b, 0xee));
                    Harness h;
                    h.script->nodes = nodes;
                    Case item{.entry = 0x1029f600, .registers = {{3, w.index}, {4, std::uint32_t(n)}, {5, out_given ? out_buffer : 0}}, .memory = memory,
                              .label = "find " + num(n) + " capacity " + num(cap) + (out_given ? "" : " no out") + " layout " + num(layout)};
                    h.install(item);
                    std::vector<std::string> expected;
                    unsigned outcome;
                    bool ok = false, report = true;
                    if (!in_range) outcome = 3;
                    else if (!out_given) outcome = 4;
                    else {
                        report = false;
                        expected.push_back("lookup");
                        ok = found >= 0;
                        outcome = found == 0 ? 0 : found > 0 ? 1 : 2;
                    }
                    auto run = h.run;
                    item.verify = [=](State& s) {
                        count_outcome(outcome_find + outcome);
                        if (reg(s, 3) != (ok ? 1u : 0u)) return false;
                        if ((r8(s, w.flag_at) == 0) != report) return false;
                        if (!expect_log("find", *run, expected) || !run->iterator_ok) return false;
                        for (unsigned b = 0; b < 0x60; ++b) {
                            const std::uint32_t want = ok && b < 0x50 ? expected_copy[b] : 0xeeu;
                            if (r8(s, out_buffer + b) != want) return false;
                        }
                        if (in_range && out_given) {
                            // FIX_MAN's call: the dates twice, the first club, the iterator, -1; and -2, -1 on the stack for the ninth and tenth arguments.
                            const auto fix_man = r32(s, toc_cell(s, -0x7a60));
                            const std::uint32_t* r = run->lookup_regs;
                            if (r[0] != fix_man || r[1] != db || r[2] != da || r[3] != db || r[4] != da || r[5] != first || r[7] != 0xffffffffu) return false;
                            if (run->lookup_stack[0] != 0xfffffffeu || run->lookup_stack[1] != 0xffffffffu) return false;
                        }
                        return true;
                    };
                    out.push_back(std::move(item));
                }
}

// ---- the destructor 0x1029e970 -------------------------------------------------------------------------------------------------------------
void destroy_cases(const World& w, std::vector<Case>& out) {
    if (!w.blocks[0] || !w.arrays[0]) return;
    for (const bool null_object : {false, true})
        for (const bool has_entries : {true, false})
            for (const std::uint32_t flags : {0u, 1u, 0xffffffffu, 0x7fffu, 0x8000u, 0xffffu, 0x10000u, 0x10001u, 0x2u, 0xffff0001u})
                for (const bool at_real : {false, true}) {
                    if (null_object && (!has_entries || at_real)) continue;
                    // The object: a block of the game's allocator (so the free reaches real heap structures), or the real index (its entries are the real ones).
                    const std::uint32_t object = null_object ? 0 : at_real ? w.index : w.blocks[0];
                    Memory memory;
                    if (!null_object && !at_real) {
                        memory.push_back(w32(object + index::entries, has_entries ? w.arrays[0] : 0));
                        memory.push_back(w32(object + index::count, 12));
                    }
                    if (!null_object && at_real && !has_entries) continue;
                    Case item{.entry = 0x1029e970, .registers = {{3, object}, {4, flags}}, .memory = memory,
                              .label = std::string("destroy ") + (null_object ? "null" : at_real ? "real index" : "block") + (has_entries ? "" : " no entries") + " flags " + num(flags)};
                    const bool deletes = !null_object && std::int16_t(flags) > 0;
                    const unsigned outcome = null_object ? 0 : !has_entries ? 3 : deletes ? 1 : 2;
                    item.verify = [=](State& s) {
                        count_outcome(outcome_destroy + outcome);
                        if (reg(s, 3) != object) return false;
                        // The entries pointer and the count are cleared (a freed object is left alone: its block belongs to the allocator again).
                        if (!null_object && has_entries && !deletes && (r32(s, object + index::entries) != 0 || r32(s, object + index::count) != 0)) return false;
                        return true;
                    };
                    out.push_back(std::move(item));
                }
}

// ---- the index's serialization, the independent model --------------------------------------------------------------------------------------
void put_be(std::vector<std::uint8_t>& bytes, std::uint32_t value) { for (int shift = 24; shift >= 0; shift -= 8) bytes.push_back(std::uint8_t(value >> shift)); }
struct Image {
    std::uint32_t count = 0, capacity = 0, saved = 0, cursors[4] = {0, 0, 0, 0};
    std::vector<std::uint8_t> entries;
    std::vector<std::uint8_t> bytes() const {
        std::vector<std::uint8_t> out;
        put_be(out, count);
        out.insert(out.end(), entries.begin(), entries.end());
        for (const auto cursor : cursors) put_be(out, cursor);
        put_be(out, capacity);
        put_be(out, saved);
        return out;
    }
};
Image random_image(Rng& rng, std::uint32_t count) {
    Image image;
    image.count = count;
    for (std::uint32_t n = 0; n < count * IndexEntry::size; ++n) image.entries.push_back(std::uint8_t(rng.next()));
    image.capacity = rng.next();
    image.saved = rng.next();
    for (auto& cursor : image.cursors) cursor = rng.next();
    return image;
}
// The transfers' (size, count) in order, and the step each one is (count, entries, cursors, capacity, saved word).
std::vector<std::pair<std::uint32_t, std::uint32_t>> transfers_of(std::uint32_t count) { return {{4, 1}, {12, count}, {4, 4}, {4, 1}, {4, 1}}; }
std::string transfers_text(const std::string& verb, std::size_t steps, std::uint32_t count) {
    std::string text;
    const auto list = transfers_of(count);
    for (std::size_t n = 0; n < steps && n < list.size(); ++n) text += ", " + verb + " " + std::to_string(list[n].first) + "x" + std::to_string(list[n].second);
    return text;
}

// ---- the index's save 0x102a0bd0 ---------------------------------------------------------------------------------------------------------
// The bytes a transfer step moved: `moved` of the step's `count` items when it is the short one (count - 1 for the default answer).
std::uint32_t moved_items(std::uint32_t count, std::uint32_t short_answer) { return short_answer == 0xffffffffu ? count - 1 : std::min(short_answer, count); }
void save_cases(const World& w, std::vector<Case>& out) {
    Rng rng{23};
    // A synthetic index: the entries in the scratch area, random bytes, the count and the words random.
    for (const std::uint32_t count : {0u, 1u, 2u, 5u, 16u, 40u})
        for (int failure = -2; failure <= 5; ++failure)  // -2 null file, -1 no member (the game exits), 0 ok, 1..5 the step that is short
            for (const std::uint32_t short_answer : {0xffffffffu, 0u, 0x7fffffffu}) {
                if (failure < 1 && short_answer != 0xffffffffu) continue;
                if (failure == 1 && count != 2 && short_answer != 0xffffffffu) continue;
                if (failure == 2 && count == 0) continue;  // a count of 0 moves nothing, so the short answer 0 is the count itself
                const auto image = random_image(rng, count);
                Memory memory = flag_set(w);
                memory.push_back(w32(synthetic_index + index::entries, synthetic_entries));
                memory.push_back(w32(synthetic_index + index::count, image.count));
                for (unsigned k = 0; k < 4; ++k) memory.push_back(w32(synthetic_index + index::cursors + 4 * k, image.cursors[k]));
                memory.push_back(w32(synthetic_index + index::capacity, image.capacity));
                memory.push_back(w32(synthetic_index + index::saved_word, image.saved));
                for (std::size_t n = 0; n < image.entries.size(); ++n) memory.push_back(w8(synthetic_entries + std::uint32_t(n), image.entries[n]));
                Harness h;
                h.script->zip_open = failure == -1 ? 0 : zip_stream;
                if (failure >= 1) { h.script->zip_fails_at = unsigned(failure); h.script->zip_short = short_answer; }
                Case item{.entry = 0x102a0bd0, .registers = {{3, synthetic_index}, {4, failure == -2 ? 0u : zip_file_object}}, .memory = memory,
                          .label = "save count " + num(count) + " failure " + num(failure) + " short " + num(short_answer)};
                h.install(item);
                const unsigned outcome = failure == -2 ? 1 : failure == -1 ? 2 : failure == 0 ? 0 : 2 + unsigned(failure);
                // The member that cannot be opened ends in the game's exit: the run stops there (the harness compares the memory and the calls up to it), so
                // the expectation below never runs for it.
                if (failure == -1) count_outcome(outcome_save + outcome);
                auto run = h.run;
                const auto pool = w.pool;
                item.verify = [=](State& s) {
                    count_outcome(outcome_save + outcome);
                    const bool ok = failure == 0;
                    if (reg(s, 3) != (ok ? 1u : 0u)) return false;
                    if ((r8(s, w.flag_at) == 0) != !ok) return false;
                    std::string want;
                    if (failure >= 0) want = "zopen";
                    if (failure == 0) want += transfers_text("zwrite", 5, count) + ", zclose";
                    else if (failure >= 1) want += transfers_text("zwrite", std::size_t(failure), count) + ", zclose";
                    if (join(run->log) != want) { if (trace_enabled) std::cerr << "save log [" << join(run->log) << "] want [" << want << "]\n"; return false; }
                    if (failure >= 0) {
                        if (run->zip_open_args[0] != zip_file_object || run->zip_open_args[1] != pool + text::member || run->zip_open_args[2] != 1 || run->zip_open_args[3] != 0x16 ||
                            run->zip_open_args[4] != 4) return false;
                        // The bytes written are the model's serialization: whole for a save that went through, up to the short step for the others (which moved
                        // what the service said: count - 1 items by default, the answer's worth otherwise).
                        const auto expected = image.bytes();
                        const auto list = transfers_of(count);
                        const std::size_t steps = failure == 0 ? 5 : std::size_t(failure);
                        std::size_t whole = 0;
                        for (std::size_t k = 0; k < steps; ++k)
                            whole += std::size_t(list[k].first) * (failure != 0 && k + 1 == steps ? moved_items(list[k].second, short_answer) : list[k].second);
                        if (run->written.size() != whole) return false;
                        // The entries' prefix follows the count's four bytes; the cursors, capacity and word come after the whole entries: a short entries
                        // transfer ends the stream, so what was written is a prefix of the model whatever the step.
                        if (!std::equal(run->written.begin(), run->written.end(), expected.begin())) return false;
                    }
                    return true;
                };
                out.push_back(std::move(item));
            }
}

// ---- the index's load 0x102a07b0 ---------------------------------------------------------------------------------------------------------
void load_cases(const World& w, std::vector<Case>& out) {
    if (!w.blocks[0]) return;
    Rng rng{29};
    for (const std::uint32_t count : {1u, 3u, 8u, 30u})
        for (int failure = -2; failure <= 6; ++failure)  // -2 null file, -1 no member, 0 ok, 1 count, 2 entries, 3 cursors, 4 capacity, 5 saved word, 6 allocation fails
            for (const std::uint32_t short_answer : {0xffffffffu, 0u, 0x7fffffffu}) {
                if ((failure < 1 || failure == 6) && short_answer != 0xffffffffu) continue;
                if (failure >= 1 && failure <= 5 && count != 3 && short_answer != 0xffffffffu) continue;
                const auto image = random_image(rng, count);
                Harness h;
                h.script->zip_open = failure == -1 ? 0 : zip_stream;
                h.script->zip_input = image.bytes();
                if (failure >= 1 && failure <= 5) { h.script->zip_fails_at = unsigned(failure); h.script->zip_short = short_answer; }
                Memory memory = flag_set(w);
                for (unsigned k = 0; k < 0x20; k += 4) memory.push_back(w32(synthetic_index + k, 0xdead0000u + k));
                Case item{.entry = 0x102a07b0, .registers = {{3, synthetic_index}, {4, failure == -2 ? 0u : zip_file_object}}, .memory = memory,
                          .label = "load count " + num(count) + " failure " + num(failure) + " short " + num(short_answer)};
                if (failure == 6) item.nth_answers = {{0x107735f0, 1, 0}};
                h.install(item);
                auto run = h.run;
                const auto pool = w.pool;
                item.verify = [=](State& s) {
                    const unsigned outcome = failure == -2 ? 1 : failure == -1 ? 2 : failure == 0 ? 0 : failure == 6 ? 8 : 2 + unsigned(failure);
                    count_outcome(outcome_load + outcome);
                    const bool ok = failure == 0;
                    if (reg(s, 3) != (ok ? 1u : 0u)) return false;
                    if ((r8(s, w.flag_at) == 0) != !ok) return false;
                    std::string want;
                    if (failure >= -1) want = "zopen";
                    if (failure == 0) want += transfers_text("zread", 5, count) + ", zclose";
                    // The entries' read (the second transfer) follows the allocation, which the zip log does not show; a failed allocation ends after the count.
                    else if (failure >= 1 && failure <= 5) want += transfers_text("zread", std::size_t(failure), count) + ", zclose";
                    else if (failure == 6) want += transfers_text("zread", 1, count) + ", zclose";
                    if (failure == -2) want = "";
                    if (join(run->log) != want) { if (trace_enabled) std::cerr << "load log [" << join(run->log) << "] want [" << want << "]\n"; return false; }
                    if (failure >= -1) {
                        if (run->zip_open_args[0] != zip_file_object || run->zip_open_args[1] != pool + text::member || run->zip_open_args[2] != 0 || run->zip_open_args[3] != 0x16 ||
                            run->zip_open_args[4] != 4) return false;
                    }
                    if (failure == 0) {
                        // Everything the model serialized is back in the object: the entries in a block the allocator gave, the cursors, the capacity, the word.
                        const auto entries = r32(s, synthetic_index + index::entries);
                        if (entries == 0 || r32(s, synthetic_index + index::count) != count) return false;
                        for (std::size_t n = 0; n < image.entries.size(); ++n) if (r8(s, entries + std::uint32_t(n)) != image.entries[n]) return false;
                        for (unsigned k = 0; k < 4; ++k) if (r32(s, synthetic_index + index::cursors + 4 * k) != image.cursors[k]) return false;
                        if (r32(s, synthetic_index + index::capacity) != image.capacity || r32(s, synthetic_index + index::saved_word) != image.saved) return false;
                    }
                    if (failure == 6 && r32(s, synthetic_index + index::entries) != 0) return false;
                    return true;
                };
                out.push_back(std::move(item));
            }
}

// ---- the constructor 0x1029e610 ----------------------------------------------------------------------------------------------------------
// The scratch file's name: the two pascal strings interleaved (the model reads the pool's bytes, not the rewrite's).
std::vector<std::uint8_t> model_name(State& s) {
    const auto odd = toc_cell(s, -0x516c), even = toc_cell(s, -0x5170);
    const auto length = r8(s, odd) + r8(s, even);
    std::vector<std::uint8_t> name{std::uint8_t(length)};
    for (std::uint32_t n = 0; name.size() <= length; ++n) {
        name.push_back(std::uint8_t(r8(s, odd + 1 + n)));
        if (name.size() <= length) name.push_back(std::uint8_t(r8(s, even + 1 + n)));
    }
    return name;
}
std::int32_t quarter(std::uint32_t value) { return std::int32_t(value) / 4; }
void construct_cases(State& s, const World& w, std::vector<Case>& out) {
    if (!w.blocks[0] || !w.blocks[1]) return;
    Rng rng{31};
    const auto name = model_name(s);
    const std::uint32_t this_object = synthetic_index;
    const auto fresh = [&] {
        Memory memory = flag_set(w);
        for (unsigned k = 0; k < 0x20; k += 4) memory.push_back(w32(this_object + k, 0xdead0000u + k));
        return memory;
    };
    // A. The new index (no archive): capacities around every remainder and sign, the CD missing a few times, the file's failures.
    for (const std::int32_t capacity : {0, 1, 2, 3, 4, 5, 7, 8, 40, 100, -1, -4, -5, std::int32_t(0x80000000)})
        for (const std::uint32_t spec_misses : {0u, 1u, 3u})
            for (const unsigned failure : {0u, 1u, 2u, 3u, 4u, 5u})  // 0 ok, 1 allocation null, 2 open fails, 3 first write short, 4 last write short, 5 a write answers 2
              for (const unsigned stale : {0u, 1u, 2u, 3u}) {
                // The stack's leftover the name's walk reads (sp + 0xd1 and on, and the second copy's 17th byte at sp + 0x61): only with a plain success.
                if (stale != 0 && (failure != 0 || spec_misses != 0 || capacity != 4)) continue;
                if (spec_misses != 0 && (failure != 0 || (capacity != 4 && capacity != 7))) continue;
                if (failure >= 3 && capacity <= 0) continue;
                if (failure != 0 && capacity != 4 && capacity != 7 && capacity != 1 && capacity != -4) continue;
                Harness h;
                h.script->spec.assign(spec_misses, 1u);
                h.script->spec.push_back(0);
                h.script->open_ok = failure != 2;
                if (failure == 3) { h.script->write_fails_at = 1u; h.script->write = 0; }
                if (failure == 4) { h.script->write_fails_at = unsigned(capacity); h.script->write = 0xffffffffu; }
                if (failure == 5) { h.script->write_fails_at = 1u; h.script->write = 2; }
                auto memory = fresh();
                const auto frame_base = reg(s, 1) - 0x11d0;
                if (stale == 1) { memory.push_back(w8(frame_base + 0xd1, 0x41)); memory.push_back(w8(frame_base + 0xd2, 0)); }
                if (stale == 2) { for (unsigned k = 1; k <= 3; ++k) memory.push_back(w8(frame_base + 0xd0 + k, k)); memory.push_back(w8(frame_base + 0xd4, 0)); }
                if (stale == 3) {
                    memory.push_back(w8(frame_base + 0xd1, 0x41)); memory.push_back(w8(frame_base + 0xd2, 0));
                    for (unsigned k = 0x60; k < 0x70; ++k) memory.push_back(w8(frame_base + k, 0x55));
                }
                Case item{.entry = 0x1029e610, .registers = {{3, this_object}, {4, 0}, {5, std::uint32_t(capacity)}}, .memory = memory,
                          .label = "construct new capacity " + num(capacity) + " spec misses " + num(spec_misses) + " failure " + num(failure) + " stale " + num(stale)};
                // A negative capacity asks the allocator for a size that wraps: the case answers with a block of its own.
                if (failure == 1) item.nth_answers = {{0x107735f0, 1, 0}};
                else if (capacity < 0 || capacity == 0) item.nth_answers = {{0x107735f0, 1, w.arrays[0]}};
                h.install(item);
                // A failed allocation ends in the game's exit: the run stops there, compared on memory and calls, and the expectation below never runs.
                if (failure == 1) count_outcome(outcome_construct + 4);
                auto run = h.run;
                const auto pool = w.pool;
                const auto answered_block = w.arrays[0];
                item.verify = [=](State& s2) {
                    unsigned outcome = 0;
                    if (spec_misses) outcome = 3;
                    if (failure == 1) outcome = 4; else if (failure == 2) outcome = 5; else if (failure >= 3) outcome = 6;
                    count_outcome(outcome_construct + outcome);
                    count_outcome(outcome_construct + 0);
                    if (reg(s2, 3) != this_object) return false;
                    // The file spec: asked for until found, each time with the model's name.
                    if (run->spec_calls != spec_misses + 1 || run->names.size() != run->spec_calls) return false;
                    for (const auto& bytes : run->names) if (bytes != name) return false;
                    // The log: the spec asks, then the file's path, open, the records, the close.
                    std::vector<std::string> expected(spec_misses + 1, "spec");
                    // The fields: count and capacity, the cursors by quarters.
                    const auto cap = std::uint32_t(capacity);
                    if (r32(s2, this_object + index::count) != cap || r32(s2, this_object + index::capacity) != cap) return false;
                    const std::uint32_t quarters[4] = {0, std::uint32_t(quarter(cap)), std::uint32_t(quarter(cap << 1)), std::uint32_t(quarter(cap * 3))};
                    for (unsigned k = 0; k < 4; ++k) if (r32(s2, this_object + index::cursors + 4 * k) != quarters[k]) return false;
                    const auto entries = r32(s2, this_object + index::entries);
                    if (entries == 0 || (capacity <= 0 && entries != answered_block)) return false;
                    expected.push_back("path");
                    expected.push_back("open");
                    if (failure == 2) return expect_log("construct", *run, expected) && r8(s2, w.flag_at) == 0 && r32(s2, this_object + index::saved_word) == 0xdead0018u;
                    const std::uint32_t wanted = failure == 3 || failure == 5 ? 1u : failure == 4 ? unsigned(capacity) : capacity > 0 ? unsigned(capacity) : 0u;
                    for (std::uint32_t n = 0; n < wanted; ++n) expected.push_back("write");
                    expected.push_back("close");
                    if (!expect_log("construct", *run, expected)) return false;
                    if (run->mode != "wb" || run->path_args[0] != pool + text::folder || run->path_args[1] != pool + text::name) return false;
                    if (capacity > 0 && failure == 0 && (run->write_args[1] != 0xdfc || run->write_args[2] != 1 || run->write_args[3] != file_handle)) return false;
                    if (run->close_arg != file_handle) return false;
                    if (failure == 0) return r32(s2, this_object + index::saved_word) == 0 && r8(s2, w.flag_at) == 1;
                    return r32(s2, this_object + index::saved_word) == 0xdead0018u && r8(s2, w.flag_at) == 0;
                };
                out.push_back(std::move(item));
            }
    // B. With an archive: the load succeeds (the end), or fails at each step and the index is made anew.
    for (const std::uint32_t count : {0u, 2u, 9u})
        for (int failure = 0; failure <= 5; ++failure) {  // 0 ok, 1..5 the transfer that is short
            if (failure != 0 && count != 2) continue;
            const auto image = random_image(rng, count);
            Harness h;
            h.script->zip_input = image.bytes();
            if (failure >= 1) h.script->zip_fails_at = unsigned(failure);
            const std::int32_t capacity = 6;
            Case item{.entry = 0x1029e610, .registers = {{3, this_object}, {4, zip_file_object}, {5, std::uint32_t(capacity)}}, .memory = fresh(),
                      .label = "construct with archive count " + num(count) + " failure " + num(failure)};
            if (failure != 0) item.nth_answers = {};
            h.install(item);
            auto run = h.run;
            item.verify = [=](State& s2) {
                count_outcome(outcome_construct + (failure == 0 ? 1 : 2));
                if (reg(s2, 3) != this_object) return false;
                std::string want = "spec, zopen";
                if (failure == 0) {
                    want += transfers_text("zread", 5, count) + ", zclose";
                    if (join(run->log) != want) return false;
                    const auto entries = r32(s2, this_object + index::entries);
                    for (std::size_t n = 0; n < image.entries.size(); ++n) if (r8(s2, entries + std::uint32_t(n)) != image.entries[n]) return false;
                    return r32(s2, this_object + index::count) == count && r32(s2, this_object + index::capacity) == image.capacity && r8(s2, w.flag_at) == 1;
                }
                // The load failed: the index is new, with the capacity the caller gave.
                want += transfers_text("zread", std::size_t(failure), count) + ", zclose";
                std::string tail = ", path, open";
                for (int n = 0; n < capacity; ++n) tail += ", write";
                tail += ", close";
                if (join(run->log) != want + tail) { if (trace_enabled) std::cerr << "construct archive log [" << join(run->log) << "]\n"; return false; }
                return r32(s2, this_object + index::count) == std::uint32_t(capacity) && r32(s2, this_object + index::capacity) == std::uint32_t(capacity) &&
                       r32(s2, this_object + index::saved_word) == 0 && r8(s2, w.flag_at) == 0;
            };
            out.push_back(std::move(item));
        }
    // C. The archive's member missing and a null archive handled as no archive; the allocation failing inside the load (the second allocation of the run).
    for (const bool missing : {true, false}) {
        Harness h;
        h.script->zip_open = missing ? 0 : zip_stream;
        h.script->zip_input = random_image(rng, 2).bytes();
        Case item{.entry = 0x1029e610, .registers = {{3, this_object}, {4, zip_file_object}, {5, 6}}, .memory = fresh(),
                  .label = std::string("construct with archive ") + (missing ? "member missing" : "load allocation fails")};
        if (!missing) item.nth_answers = {{0x107735f0, 1, 0}};
        h.install(item);
        auto run = h.run;
        item.verify = [=](State& s2) {
            count_outcome(outcome_construct + 2);
            std::string want = missing ? "spec, zopen" : "spec, zopen, zread 4x1, zclose";
            want += ", path, open";
            for (int n = 0; n < 6; ++n) want += ", write";
            want += ", close";
            return reg(s2, 3) == this_object && join(run->log) == want && r32(s2, this_object + index::count) == 6 && r8(s2, w.flag_at) == 0;
        };
        out.push_back(std::move(item));
    }
}

void index_cases(State& s, std::vector<Case>& out) {
    if (s.pc != 0x1029e9e0) return;
    const auto w = world_of(s);
    slot_cases(w, out);
    read_cases(w, out);
    find_cases(w, out);
    destroy_cases(w, out);
    save_cases(w, out);
    load_cases(w, out);
    construct_cases(s, w, out);
}
const bool registered = [] {
    registry().blocks.emplace_back("match stats lifecycle", index_cases);
    return true;
}();
}

void print_index_outcomes() {
    const auto line = [](const char* what, unsigned base, unsigned count) {
        std::cout << what;
        for (unsigned n = 0; n < count; ++n) std::cout << ' ' << outcome_count(base + n);
        std::cout << '\n';
    };
    line("stats slot query (held, clubs differ, date differs, no slot, assertion):", outcome_slot, 5);
    line("stats record reader (ok, no slot, out of range, no buffer, open, seek, read):", outcome_read, 7);
    line("stats fixture lookup (first row, later row, none, out of range, no out):", outcome_find, 5);
    line("stats destructor (null, entries and object, entries only, no entries):", outcome_destroy, 4);
    line("stats constructor (new file, loaded, load failed, CD retried, allocation, open, write):", outcome_construct, 7);
    line("stats load (ok, no file, no member, short at count entries cursors capacity saved, allocation):", outcome_load, 9);
    line("stats save (ok, no file, no member (exits), short at count entries cursors capacity saved):", outcome_save, 8);
}
}
