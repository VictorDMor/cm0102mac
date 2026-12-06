#include "club_sharing.hpp"
#include "allocator_adapter.hpp"
#include "aot_runtime.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <map>
#include <unordered_map>
#include <ostream>
#include <sstream>
#include <string>
#include <tuple>
#include <unordered_set>
#include <vector>

namespace cm::aot {
namespace {
constexpr std::uint32_t stack_low = 0x70000000, stack_high = 0x70100000;
constexpr std::uint32_t data_low = 0x108b3a90, data_high = 0x10bf7e30, heap_low = 0x20000000, heap_high = 0x30000000;
constexpr std::uint32_t refresh = 0x10357cb0, approach = 0x1036d6e0;
constexpr std::uint32_t rng_slots = 0x108b3f00, crt_rng = 0x108b85cc;
std::string hex_text(std::uint32_t value) { std::ostringstream text; text << "0x" << std::hex << std::setw(8) << std::setfill('0') << value; return text.str(); }
}

struct ClubSharing::Impl final : MemoryObserver, AllocatorBoundaryObserver {
    State& s;
    struct Shadow {
        std::uint32_t low, words;
        // Per 4-byte word: the club span that last wrote and last read it (span serial), the code that did,
        // and the span whose call allocated the block the word is in.
        std::uint32_t *writer, *writer_pc, *reader, *reader_pc, *block_owner;
        Shadow(std::uint32_t l, std::uint32_t h) : low(l), words((h - l + 3) / 4) {
            for (auto** table : {&writer, &writer_pc, &reader, &reader_pc, &block_owner}) *table = static_cast<std::uint32_t*>(std::calloc(words, 4));
        }
        ~Shadow() { for (auto* table : {writer, writer_pc, reader, reader_pc, block_owner}) std::free(table); }
    };
    Shadow data{data_low, data_high}, heap{heap_low, heap_high};
    // A span: one call for a club. Its identity for conflicts is the club on a day: two calls for one club
    // (refresh then approach) do not conflict with each other.
    struct Span { std::uint32_t entry, sp, club; bool below; };
    std::vector<Span> spans;
    struct Club { std::uint32_t address, day; };
    std::vector<Club> clubs{{0, 0}};                    // index 0: nobody
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> club_today;   // (address, day) -> index
    std::uint64_t days = 1, calls[2]{}, draws_inside = 0, draws_outside = 0, accesses = 0, allocator_calls = 0;
    unsigned allocator_depth = 0;
    std::uint64_t pending_size = 0;
    std::uint32_t pending_link = 0;
    struct Live { std::uint32_t size, owner, link; std::uint64_t judge; };
    std::map<std::uint32_t, Live> live;
    struct Conflict { std::uint64_t accesses = 0; std::uint32_t sample = 0; std::unordered_set<std::uint32_t> words; std::string block; };
    std::map<std::tuple<int, std::uint32_t, std::uint32_t>, Conflict> conflicts;
    // Inside the candidate scan: what judging one list entry writes outside the stack, by the code that writes.
    bool judging = false, valuing = false;
    std::uint64_t valued = 0, eligibility_draws = 0;
    std::uint64_t judge_serial = 0, judge_blocks_total = 0, judge_survivors = 0, judge_foreign_frees = 0;
    std::vector<std::uint32_t> judge_blocks;
    std::map<std::uint32_t, std::uint64_t> survivor_sizes, survivor_links;
    // The block a word lies in was allocated by the judging that is running: its own, not shared.
    bool own_block(std::uint32_t address) {
        auto after = live.upper_bound(address);
        if (after == live.begin()) return false;
        const auto& [start, block] = *std::prev(after);
        return address - start < block.size && block.judge == judge_serial;
    }
    std::uint64_t scans = 0, judged = 0, most_judged = 0, judged_in_scan = 0, judge_draws = 0, judge_allocations = 0, scan_draws = 0;
    bool scanning = false;
    struct Written { std::uint64_t accesses = 0; std::unordered_set<std::uint32_t> words; std::uint32_t sample = 0; std::string block; };
    std::map<std::uint32_t, Written> judge_writes, value_writes;   // while eligibility is judged; during the valuation
    // The staff score (0x101ad080) inside the valuation, phases 5 and 6: whether it could run ahead of the walk.
    // What it writes outside the stack, its draws and allocations, and what it reads that the scan wrote outside
    // a staff score since the scan began (by the reading PC and the PC that wrote it).
    // The player score (0x10361490), phases 7 (the best is still the scan's minimum) or 9 (it has moved) and 8: the
    // same, as kind 1. A draw inside it is counted once per call in score_drawing.
    bool scoring = false;
    unsigned kind = 0;
    bool drew = false;
    std::uint64_t scores[2]{}, score_draws[2]{}, score_drawing[2]{}, score_allocations[2]{}, score_reads[2]{}, unmoved = 0;
    // Per player score, what its writes outside the stack touch: 1 the contract scratch word or DATE's buffers
    // (per worker already), 2 KEY_NATION's words, 4 the condition record refresh (0x10187a40-0x10188480), 8 the
    // allocator, 16 anything else; 32 an RNG draw. Counted by combination, for all calls and for unmoved ones.
    unsigned touched = 0;
    bool unmoved_call = false, predicted_unsafe = false;
    std::uint64_t prediction[2][2]{}, prediction_unmoved[2][2]{};
    // Per safe player score: stack writes and the deepest stack byte below the scan it reached; reads of words
    // written earlier in the scan by anything, earlier scores included (not this call's own, not the scratch words).
    std::uint64_t safe_stack_writes = 0, safe_calls = 0, deepest = 0, safe_stale = 0;
    std::uint32_t score_sp = 0;
    std::unordered_set<std::uint32_t> call_written;
    std::unordered_map<std::uint32_t, std::uint32_t> any_written;   // word -> last writer PC in this scan
    // and the context of that write: 0 eligibility, 1 valuation outside a score, 2 a player score, 3 a staff score,
    // 4 the scan outside both; with the entry it belonged to (judged_in_scan).
    std::unordered_map<std::uint32_t, std::pair<unsigned, std::uint64_t>> written_context;
    std::uint64_t stale_calls = 0, stale_same_entry = 0;
    std::map<unsigned, std::uint64_t> stale_contexts;
    bool call_stale = false, call_same = false;
    // The person each score was for (r22 at the hook), the writer's person per word, and whether a stale read lay
    // in the reading call's own person's condition record.
    std::uint32_t call_person = 0, record_low = 0;
    std::unordered_map<std::uint32_t, std::uint32_t> written_person;
    std::uint64_t stale_own_record = 0, stale_writer_same_person = 0, stale_reads_total = 0;
    std::unordered_set<std::uint32_t> refreshed_records_in_call;
    std::uint64_t unsafe_writing_calls = 0, records_refreshed = 0, refreshed_own = 0;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint64_t> safe_stale_pairs;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::map<std::uint32_t, std::uint64_t>> safe_stale_words;
    bool scratch(std::uint32_t address) const { return (address & ~3u) == 0x1091e154; }
    // Words last written by a safe player score, read outside scores before anything writes them again (by reader).
    std::unordered_set<std::uint32_t> score_left;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint64_t> leftover_reads;   // (word, reader) -> count
    bool last_unsafe = false;   // [predicted unsafe][wrote beyond the scratch words]
    std::map<unsigned, std::uint64_t> combinations[2];
    std::map<std::uint32_t, std::uint64_t> other_writers;
    void classify(std::uint32_t address) {
        if (allocator_depth || (s.pc >= 0x10775000 && s.pc < 0x10778000)) { touched |= 8; return; }
        if ((address & ~3u) == 0x1091e154 || (address >= 0x1098dba0 && address < 0x1098dbd0)) { touched |= 1; return; }
        if (address >= 0x10973ed8 && address < 0x10973ef0) { touched |= 2; return; }
        if (s.pc >= 0x10187a40 && s.pc < 0x10188480) { touched |= 4; return; }
        touched |= 16;
        ++other_writers[s.pc];
    }
    std::map<std::uint32_t, Written> score_writes[2];
    std::unordered_map<std::uint32_t, std::uint32_t> scan_written;   // word -> last writer PC in this scan, outside scoring
    std::map<std::pair<std::uint32_t, std::uint32_t>, Written> score_stale[2];   // (writer, reader) -> words
    // Streaming verdicts (the workers' judging beside the walk's valuations): within a scan, what a later entry's
    // eligibility reads or writes that an earlier entry's valuation wrote (kinds 0 and 2), and what it writes that
    // an earlier valuation read (kind 1). `own` counts accesses to words the access's own judging or valuation
    // had written first.
    struct WordUse { std::uint32_t pc; std::uint64_t entry; };
    std::unordered_map<std::uint32_t, WordUse> stream_wrote, stream_read;
    std::unordered_set<std::uint32_t> stream_own;
    struct StreamConflict { std::uint64_t accesses = 0, own = 0; std::uint32_t sample = 0; std::unordered_set<std::uint32_t> words; std::string block; };
    std::map<std::tuple<int, std::uint32_t, std::uint32_t>, StreamConflict> stream_conflicts;
    void stream_conflict(int kind, std::uint32_t earlier, std::uint32_t word, bool own) {
        auto& entry = stream_conflicts[{kind, earlier, s.pc}];
        ++entry.accesses;
        if (own) ++entry.own;
        if (!entry.sample) { entry.sample = word; entry.block = block_of(word); }
        if (entry.words.size() < 100000) entry.words.insert(word);
    }
    void stream_access(std::uint32_t start, std::uint64_t size, bool write) {
        if (!scanning || !judging || allocator_depth || (start >= stack_low && start < stack_high) || rng(start)) return;
        // The staff score inside the valuation (phases 5/6) runs on the workers with the eligibility.
        const bool value_side = valuing && !scoring;
        if (!value_side && own_block(start)) return;
        for (auto word = start & ~3u; word < start + std::max<std::uint64_t>(size, 1); word += 4) {
            const bool own = stream_own.count(word);
            if (value_side) {
                if (write) { stream_wrote[word] = {s.pc, judged_in_scan}; stream_own.insert(word); }
                else if (!own) stream_read.try_emplace(word, WordUse{s.pc, judged_in_scan});
                continue;
            }
            const auto wrote = stream_wrote.find(word);
            const bool earlier_wrote = wrote != stream_wrote.end() && wrote->second.entry < judged_in_scan;
            if (write) {
                const auto read = stream_read.find(word);
                if (read != stream_read.end() && read->second.entry < judged_in_scan) stream_conflict(1, read->second.pc, word, own);
                if (earlier_wrote) stream_conflict(2, wrote->second.pc, word, own);
                stream_own.insert(word);
            } else if (earlier_wrote) stream_conflict(0, wrote->second.pc, word, own);
        }
    }
    void candidate(int phase) {
        if (phase == 1 || phase == 4) stream_own.clear();
        if (phase == 0) { stream_wrote.clear(); stream_read.clear(); }
        predicted_unsafe = phase == 17 || phase == 19;
        if (predicted_unsafe) phase -= 10;
        if (phase == 5 || phase == 7 || phase == 9) {
            last_unsafe = predicted_unsafe;
            kind = phase == 5 ? 0 : 1;
            call_written.clear(); call_stale = call_same = false;
            refreshed_records_in_call.clear();
            call_person = std::uint32_t(s.r<4>(22 * 4));
            record_low = 0;
            if (call_person && kind == 1) {
                try {
                    const auto base = std::uint32_t(s.memory.read<4>(std::uint32_t(s.memory.read<4>(std::uint32_t(s.memory.read<4>(0x108bba90 - 0x7ba0))))));
                    record_low = base + std::uint32_t(s.memory.read<4>(call_person)) * 0x24;
                } catch (...) { static int said = 0; if (said++ < 3) std::fprintf(stderr, "record of r22 %08x failed\n", call_person); }
            }
            score_sp = sp();
            if (phase != 5 && !predicted_unsafe) ++safe_calls;
            scoring = true; drew = false; ++scores[kind]; touched = 0; unmoved_call = phase == 7;
            if (phase == 7) ++unmoved;
            return;
        }
        if (phase == 6 || phase == 8) {
            if (phase == 8 && !refreshed_records_in_call.empty()) {
                ++unsafe_writing_calls; records_refreshed += refreshed_records_in_call.size();
                if (refreshed_records_in_call.count(record_low)) ++refreshed_own;
            }
            if (phase == 8 && unmoved_call) ++prediction_unmoved[last_unsafe][(touched & ~1u) != 0 || drew];
            if (phase == 8) { ++prediction[last_unsafe][(touched & ~1u) != 0 || drew]; ++combinations[0][touched | (drew ? 32 : 0)]; if (unmoved_call) ++combinations[1][touched | (drew ? 32 : 0)]; }
            scoring = false; return;
        }
        scoring = false;
        if (phase == 0) { scanning = true; ++scans; judged_in_scan = 0; scan_written.clear(); any_written.clear(); score_left.clear(); }
        else if (phase == 3) { scanning = false; most_judged = std::max(most_judged, judged_in_scan); }
        else if (phase == 1) { judging = true; valuing = false; ++judged; ++judged_in_scan; ++judge_serial; }
        else if (phase == 4) { valuing = true; ++valued; }
        else {
            judging = false;
            // Blocks this judging allocated and did not release: they outlive it.
            for (const auto block : judge_blocks) if (live.count(block)) { ++judge_survivors; ++survivor_sizes[live[block].size]; ++survivor_links[live[block].link]; }
            judge_blocks.clear();
        }
    }
    std::array<std::uint32_t, 4> rng_words{};
    std::uint32_t rng_cursor = 0, date_word = 0, today = 0;

    explicit Impl(State& state) : s(state) {
        for (unsigned n = 0; n < 4; ++n) rng_words[n] = std::uint32_t(state.memory.read<4>(rng_slots + n * 4)) & ~3u;
        rng_cursor = rng_words[3];
        date_word = std::uint32_t(state.memory.read<4>(0x108b3f10));
        today = std::uint32_t(state.memory.read<2>(date_word));
    }
    std::uint32_t sp() const { return std::uint32_t(s.r<4>(4)); }
    std::uint32_t current() const { return spans.empty() ? 0 : spans.back().club; }
    void track() {
        const auto now = sp();
        while (!spans.empty()) {
            auto& top = spans.back();
            if (now < top.sp) { top.below = true; return; }
            if (!top.below) return;
            spans.pop_back();
        }
    }
    void probe() { track(); open(s.pc, sp()); }
    // A call is seen by the dispatcher's probe or, where the world loop calls the C++ owner in place, by the
    // callee's prologue saving one of the loop's return addresses in the caller's frame.
    void open(std::uint32_t pc, std::uint32_t at) {
        if (pc != refresh && pc != approach) return;
        if (!spans.empty() && spans.back().entry == pc && spans.back().sp == at) return;
        ++calls[pc == approach];
        const auto address = std::uint32_t(s.r<4>(16));
        auto [found, fresh] = club_today.try_emplace({address, std::uint32_t(days)}, std::uint32_t(clubs.size()));
        if (fresh) clubs.push_back({address, std::uint32_t(days)});
        spans.push_back({pc, at, found->second, false});
    }
    Shadow* shadow(std::uint32_t address) {
        if (address >= heap_low && address < heap_high) return &heap;
        if (address >= data_low && address < data_high) return &data;
        return nullptr;
    }
    bool rng(std::uint32_t address) const {
        return std::find(rng_words.begin(), rng_words.end(), address & ~3u) != rng_words.end() || (address & ~3u) == crt_rng;
    }
    std::string block_of(std::uint32_t address) {
        auto after = live.upper_bound(address);
        if (after == live.begin() || address - std::prev(after)->first >= std::prev(after)->second.size) return address >= heap_low ? "heap, no dated block" : "static data";
        const auto& [start, block] = *std::prev(after);
        return "block+" + hex_text(address - start) + " of " + std::to_string(block.size) + " bytes allocated " +
               (block.owner ? "by a club span" : "outside the spans") + " at " + hex_text(block.link);
    }
    void conflict(int kind, std::uint32_t other_pc, std::uint32_t address) {
        auto& entry = conflicts[{kind, other_pc, s.pc}];
        ++entry.accesses;
        if (!entry.sample) { entry.sample = address; entry.block = block_of(address); }
        if (entry.words.size() < 200000) entry.words.insert(address);
    }
    void access(std::uint32_t start, std::uint64_t size, bool write) {
        track();
        if (scanning) {
            const bool stack = start >= stack_low && start < stack_high;
            const bool safe = scoring && kind == 1 && !last_unsafe;
            if (safe && stack && write && start < score_sp) {
                ++safe_stack_writes;
                deepest = std::max<std::uint64_t>(deepest, score_sp - start);
            }
            if (!stack && !allocator_depth && !rng(start))
                for (auto word = start & ~3u; word < start + std::max<std::uint64_t>(size, 1); word += 4) {
                    if (write && !scoring) score_left.erase(word);
                    if (write && safe) score_left.insert(word);
                    if (!write && !scoring && score_left.count(word)) ++leftover_reads[{word, s.pc}];
                    if (write) {
                        any_written[word] = s.pc;
                        written_context[word] = {scoring ? (kind ? 2u : 3u) : judging ? (valuing ? 1u : 0u) : 4u, judged_in_scan};
                        written_person[word] = scoring ? call_person : 0;
                        if (scoring && kind == 1 && s.pc >= 0x10187a40 && s.pc < 0x10188480 && word >= 0x108b3a90 && word < 0x10bf7e30) {
                            try {
                                const auto base = std::uint32_t(s.memory.read<4>(std::uint32_t(s.memory.read<4>(std::uint32_t(s.memory.read<4>(0x108bba90 - 0x7ba0))))));
                                if (word >= base) refreshed_records_in_call.insert(base + (word - base) / 0x24 * 0x24);
                            } catch (...) { static int said = 0; if (said++ < 3) std::fprintf(stderr, "refresh base failed\n"); }
                        }
                        if (safe) call_written.insert(word);
                    }
                    else if (safe && !scratch(word) && !call_written.count(word)) {
                        const auto found = any_written.find(word);
                        if (found != any_written.end()) {
                            ++safe_stale; ++safe_stale_pairs[{found->second, s.pc}];
                            if (!(word >= record_low && word < record_low + 0x24)) {
                                auto& words = safe_stale_words[{found->second, s.pc}];
                                if (words.size() < 12 || words.count(word)) ++words[word];
                            }
                            const auto [context, entry] = written_context[word];
                            if (!call_stale) { call_stale = true; ++stale_calls; ++stale_contexts[context]; }
                            if (entry == judged_in_scan && !call_same) { call_same = true; ++stale_same_entry; }
                            ++stale_reads_total;
                            if (word >= record_low && word < record_low + 0x24) ++stale_own_record;
                            if (written_person[word] == call_person) ++stale_writer_same_person;
                        }
                    }
                }
        }
        stream_access(start, size, write);
        const auto club = current();
        if (write && start <= rng_cursor && start + size > rng_cursor) {
            ++(club ? draws_inside : draws_outside);
            if (judging) { ++judge_draws; if (!valuing) ++eligibility_draws; } else if (scanning) ++scan_draws;
        }
        if (scoring) {
            if (write && start <= rng_cursor && start + size > rng_cursor) { ++score_draws[kind]; if (!drew) { drew = true; ++score_drawing[kind]; } }
            if (!(start >= stack_low && start < stack_high) && !rng(start)) {
                if (write && kind == 1) classify(start);
                if (write) {
                    if (allocator_depth) ++score_allocations[kind];
                    else {
                        auto& entry = score_writes[kind][s.pc];
                        ++entry.accesses;
                        if (!entry.sample) { entry.sample = start; entry.block = block_of(start); }
                        if (entry.words.size() < 100000) entry.words.insert(start & ~3u);
                    }
                } else {
                    ++score_reads[kind];
                    for (auto word = start & ~3u; word < start + std::max<std::uint64_t>(size, 1); word += 4) {
                        const auto found = scan_written.find(word);
                        if (found == scan_written.end()) continue;
                        auto& entry = score_stale[kind][{found->second, s.pc}];
                        ++entry.accesses;
                        if (!entry.sample) { entry.sample = word; entry.block = block_of(word); }
                        if (entry.words.size() < 100000) entry.words.insert(word);
                    }
                }
            }
        } else if (scanning && write && !allocator_depth && !(start >= stack_low && start < stack_high) && !rng(start)) {
            for (auto word = start & ~3u; word < start + std::max<std::uint64_t>(size, 1); word += 4) scan_written[word] = s.pc;
        }
        if (judging && write && !(start >= stack_low && start < stack_high) && !rng(start)) {
            if (allocator_depth) ++judge_allocations;
            else if (!own_block(start)) {
                auto& entry = (valuing ? value_writes : judge_writes)[s.pc];
                ++entry.accesses;
                if (!entry.sample) { entry.sample = start; entry.block = block_of(start); }
                if (entry.words.size() < 100000) entry.words.insert(start & ~3u);
            }
        }
        if (start >= stack_low && start < stack_high) return;
        auto* map = shadow(start);
        if (!map) return;
        const auto other_today = [&](std::uint32_t owner) { return owner && owner != club && clubs[owner].day == days; };
        for (auto word = (start - map->low) / 4, last = std::uint32_t((start + std::max<std::uint64_t>(size, 1) - 1 - map->low) / 4);
             word <= last && word < map->words; ++word) {
            const auto address = map->low + word * 4;
            if (!club) {
                // Code between the clubs' calls: what it writes is everyone's again.
                if (write) { map->writer[word] = 0; map->reader[word] = 0; }
                continue;
            }
            if (allocator_depth || rng(address) || (map->block_owner[word] && clubs[map->block_owner[word]].address == clubs[club].address &&
                                                  clubs[map->block_owner[word]].day == days)) continue;
            ++accesses;
            if (write) {
                if (other_today(map->writer[word])) conflict(1, map->writer_pc[word], address);
                else if (map->writer[word] != club && other_today(map->reader[word])) conflict(2, map->reader_pc[word], address);
                map->writer[word] = club; map->writer_pc[word] = s.pc;
            } else {
                if (other_today(map->writer[word])) conflict(0, map->writer_pc[word], address);
                if (map->reader[word] != club) { map->reader[word] = club; map->reader_pc[word] = s.pc; }
            }
        }
    }
    void mapped(std::uint32_t, std::uint64_t) override {}
    void cleared(std::uint32_t start, std::uint64_t size) override { access(start, size, true); }
    void written(std::uint32_t start, const std::uint8_t* bytes, std::size_t size) override {
        if (size == 4 && start >= stack_low && start < stack_high && start - 8 == sp()) {
            const auto value = std::uint32_t(read_be<4>(bytes));
            if (value == 0x10119c80 || value == 0x10119d58) { track(); open(refresh, start - 8); }
            else if (value == 0x10119dac || value == 0x10119ddc || value == 0x10119e18) { track(); open(approach, start - 8); }
        }
        if (start == date_word && size >= 2) {
            const auto day = std::uint32_t(bytes[0]) << 8 | bytes[1];
            if (day != today) { today = day; ++days; }
        }
        access(start, size, true);
    }
    void read(std::uint32_t start, const std::uint8_t*, unsigned size) override { access(start, size, false); }
    void enter(const State& state, std::uint32_t entry, bool) override {
        if (!allocator_depth++) {
            track();
            pending_size = entry == 0x10775130 ? state.r<4>(12) : entry == 0x107751b0 ? state.r<4>(16)
                         : entry == 0x10775200 ? state.r<4>(12) * state.r<4>(16) : 0;
            if (entry == 0x10775170 || entry == 0x107751b0) {
                const auto found = live.find(std::uint32_t(state.r<4>(12)));
                if (found != live.end()) {
                    if (judging && found->second.judge != judge_serial) ++judge_foreign_frees;
                    live.erase(found);
                }
            }
            pending_link = std::uint32_t(state.r<4>(4128));
            if (current()) ++allocator_calls;
        }
    }
    void leave(State& state, std::uint32_t, bool) override {
        if (!allocator_depth || --allocator_depth || !pending_size) return;
        const auto block = std::uint32_t(state.r<4>(12));
        if (block >= heap_low && block < heap_high && pending_size < 0x4000000) {
            live[block] = {std::uint32_t(pending_size), current(), pending_link, judging ? judge_serial : 0};
            if (judging) { ++judge_blocks_total; judge_blocks.push_back(block); }
            for (auto word = (block - heap_low) / 4, last = std::uint32_t((block + pending_size - 1 - heap_low) / 4); word <= last && word < heap.words; ++word)
                heap.block_owner[word] = current();
        }
        pending_size = 0;
    }
};

ClubSharing::ClubSharing(State& state) : impl(std::make_unique<Impl>(state)) { state.allocator_observer = impl.get(); }
ClubSharing::~ClubSharing() { if (impl->s.allocator_observer == impl.get()) impl->s.allocator_observer = nullptr; }
MemoryObserver* ClubSharing::observer() { return impl.get(); }
void ClubSharing::probe(State&) { impl->probe(); }
void ClubSharing::candidate(int phase) { impl->candidate(phase); }

void ClubSharing::report(std::ostream& out) const {
    const auto& i = *impl;
    out << "club sharing: " << i.days << " game days, " << i.calls[0] << " refresh calls, " << i.calls[1] << " approach calls, "
        << i.clubs.size() - 1 << " (club, day) pairs\n"
        << "RNG draws inside the clubs' calls: " << i.draws_inside << ", outside: " << i.draws_outside
        << "; allocator calls inside: " << i.allocator_calls << "\n"
        << "accesses of the clubs' calls outside stack, own blocks, RNG and allocator: " << i.accesses << '\n';
    out << "candidate scans: " << i.scans << ", entries judged: " << i.judged << " (most in one scan: " << i.most_judged
        << "); RNG draws while judging: " << i.judge_draws << ", in the scans outside judging: " << i.scan_draws
        << "; allocator writes while judging: " << i.judge_allocations << '\n'
        << "blocks allocated while judging: " << i.judge_blocks_total << ", still allocated when that judging ends: " << i.judge_survivors
        << "; blocks from elsewhere released while judging: " << i.judge_foreign_frees << '\n';
    for (const auto& [size, count] : i.survivor_sizes) out << "  surviving block of " << size << " bytes x" << count << '\n';
    for (const auto& [link, count] : i.survivor_links) out << "  surviving block allocated at " << hex_text(link) << " x" << count << '\n';
    out << "";
    out << "entries that passed eligibility: " << i.valued << "; RNG draws during eligibility: " << i.eligibility_draws << '\n';
    for (const bool valuation : {false, true}) {
        const auto& writes = valuation ? i.value_writes : i.judge_writes;
        std::vector<std::pair<std::uint32_t, const Impl::Written*>> rows;
        std::uint64_t accesses = 0;
        for (const auto& [pc, value] : writes) { rows.push_back({pc, &value}); accesses += value.accesses; }
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second->accesses > b.second->accesses; });
        out << "\n-- " << (valuation ? "valuing writes, outside the stack during one candidate's valuation: " : "judging writes, outside the stack while one candidate's eligibility is judged: ") << rows.size() << " distinct words, " << accesses << " accesses, " << rows.size() << " PCs --\n";
        for (std::size_t n = 0; n < std::min<std::size_t>(rows.size(), 400); ++n)
            out << "  writer " << hex_text(rows[n].first) << " -> writer " << hex_text(rows[n].first) << ": words=" << rows[n].second->words.size()
                << " accesses=" << rows[n].second->accesses << " sample=" << hex_text(rows[n].second->sample) << " in " << rows[n].second->block << ", this match 0\n";
    }
    for (unsigned k = 0; k < 2; ++k) {
        const char* const what = k ? "player score" : "staff score";
        out << "\n-- " << what << "s (" << (k ? "0x10361490" : "0x101ad080") << "): " << i.scores[k] << " calls";
        if (k) {
            out << " (" << i.unmoved << " with the best still the scan's minimum)";
            for (unsigned which = 0; which < 2; ++which) {
                out << "\n  " << (which ? "unmoved" : "all") << " calls by what they write (1 scratch, 2 KEY_NATION, 4 record refresh, 8 allocator, 16 other, 32 draw):";
                for (const auto& [mask, count] : i.combinations[which]) out << " [" << mask << "]=" << count;
            }
            out << "\n  condition_current() said safe: " << i.prediction[0][0] << " clean, " << i.prediction[0][1]
                << " wrote; unsafe: " << i.prediction[1][0] << " clean, " << i.prediction[1][1] << " wrote; of the unmoved: safe "
                << i.prediction_unmoved[0][0] << " clean, " << i.prediction_unmoved[0][1] << " wrote; unsafe " << i.prediction_unmoved[1][0]
                << " clean, " << i.prediction_unmoved[1][1] << " wrote";
            out << "\n  safe calls " << i.safe_calls << ": stack writes below the scan " << i.safe_stack_writes << ", deepest "
                << i.deepest << " bytes; reads of words written earlier in the scan " << i.safe_stale;
            out << "; of the stale reads " << i.stale_own_record << " in the own record, " << i.stale_writer_same_person
                << " written by a score for the same person (of " << i.stale_reads_total << "); scores that refreshed records: "
                << i.unsafe_writing_calls << ", records refreshed " << i.records_refreshed << ", own among them " << i.refreshed_own;
            out << "; in " << i.stale_calls << " calls (" << i.stale_same_entry << " written for the same entry), by context of the first:";
            for (const auto& [context, count] : i.stale_contexts) out << " [" << context << "]=" << count;
            for (const auto& [pair, count] : i.safe_stale_pairs) out << ' ' << hex_text(pair.first) << "->" << hex_text(pair.second) << " x" << count;
            for (const auto& [pair, words] : i.safe_stale_words) {
                out << "\n    outside the own record " << hex_text(pair.first) << "->" << hex_text(pair.second) << ":";
                for (const auto& [word, count] : words) out << ' ' << hex_text(word) << " x" << count;
            }
            out << "\n  words a safe score left, read outside scores before rewritten:";
            for (const auto& [pair, count] : i.leftover_reads) out << ' ' << hex_text(pair.first) << " by " << hex_text(pair.second) << " x" << count;
            out << "\n  other writers:";
            for (const auto& [pc, count] : i.other_writers) out << ' ' << hex_text(pc) << " x" << count;
            out << "\n ";
        }
        out << ", " << i.score_draws[k] << " RNG draws in " << i.score_drawing[k] << " calls, " << i.score_allocations[k]
            << " allocator writes, " << i.score_reads[k] << " reads outside the stack --\n";
        std::vector<std::pair<std::uint32_t, const Impl::Written*>> rows;
        for (const auto& [pc, value] : i.score_writes[k]) rows.push_back({pc, &value});
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second->accesses > b.second->accesses; });
        out << what << " writes outside the stack: " << rows.size() << " PCs\n";
        for (std::size_t n = 0; n < std::min<std::size_t>(rows.size(), 200); ++n)
            out << "  writer " << hex_text(rows[n].first) << ": words=" << rows[n].second->words.size() << " accesses=" << rows[n].second->accesses
                << " sample=" << hex_text(rows[n].second->sample) << " in " << rows[n].second->block << '\n';
        std::vector<std::pair<std::pair<std::uint32_t, std::uint32_t>, const Impl::Written*>> stale;
        for (const auto& [key, value] : i.score_stale[k]) stale.push_back({key, &value});
        std::sort(stale.begin(), stale.end(), [](const auto& a, const auto& b) { return a.second->accesses > b.second->accesses; });
        out << what << " reads of words the scan wrote earlier outside a score: " << stale.size() << " (writer, reader) pairs\n";
        for (std::size_t n = 0; n < std::min<std::size_t>(stale.size(), 200); ++n)
            out << "  writer " << hex_text(stale[n].first.first) << " -> reader " << hex_text(stale[n].first.second) << ": words="
                << stale[n].second->words.size() << " accesses=" << stale[n].second->accesses << " sample=" << hex_text(stale[n].second->sample)
                << " in " << stale[n].second->block << '\n';
    }
    {
        static const char* const kinds[] = {"a later entry's eligibility reads what an earlier valuation wrote",
            "a later entry's eligibility writes what an earlier valuation read", "a later entry's eligibility writes what an earlier valuation wrote"};
        for (int kind = 0; kind < 3; ++kind) {
            std::vector<std::pair<std::tuple<int, std::uint32_t, std::uint32_t>, const Impl::StreamConflict*>> rows;
            std::uint64_t accesses = 0;
            for (const auto& [key, value] : i.stream_conflicts)
                if (std::get<0>(key) == kind) { rows.push_back({key, &value}); accesses += value.accesses; }
            std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second->accesses > b.second->accesses; });
            out << "\n-- streaming verdicts, " << kinds[kind] << ": " << accesses << " accesses, " << rows.size() << " PC pairs --\n";
            for (std::size_t n = 0; n < std::min<std::size_t>(rows.size(), 200); ++n)
                out << "  valuation " << hex_text(std::get<1>(rows[n].first)) << " -> eligibility " << hex_text(std::get<2>(rows[n].first))
                    << ": words=" << rows[n].second->words.size() << " accesses=" << rows[n].second->accesses << " own-first=" << rows[n].second->own
                    << " sample=" << hex_text(rows[n].second->sample) << " in " << rows[n].second->block << '\n';
        }
    }
    static const char* const names[] = {"club conflicts, a club reads what another club of the day wrote",
        "club conflicts, two clubs of the day write", "club conflicts, a club writes what another club of the day read"};
    for (int kind = 0; kind < 3; ++kind) {
        std::vector<std::pair<std::tuple<int, std::uint32_t, std::uint32_t>, const Impl::Conflict*>> rows;
        std::uint64_t words = 0, accesses = 0;
        for (const auto& [key, value] : i.conflicts)
            if (std::get<0>(key) == kind) { rows.push_back({key, &value}); words += value.words.size(); accesses += value.accesses; }
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second->words.size() > b.second->words.size(); });
        out << "\n-- " << names[kind] << ": " << words << " distinct words, " << accesses << " accesses, " << rows.size() << " PC pairs --\n";
        for (std::size_t n = 0; n < std::min<std::size_t>(rows.size(), 800); ++n)
            out << "  writer " << hex_text(std::get<1>(rows[n].first)) << " -> " << (kind == 0 ? "reader " : "writer ") << hex_text(std::get<2>(rows[n].first))
                << ": words=" << rows[n].second->words.size() << " accesses=" << rows[n].second->accesses << " sample=" << hex_text(rows[n].second->sample)
                << " in " << rows[n].second->block << ", this match 0\n";
    }
}
}
