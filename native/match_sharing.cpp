#include "match_sharing.hpp"
#include "allocator_adapter.hpp"
#include "aot_runtime.hpp"
#include "match_day_driver.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <ostream>
#include <sstream>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace cm::aot {
namespace {
constexpr std::uint32_t stack_low = 0x70000000, stack_high = 0x70100000;
constexpr std::uint32_t data_low = 0x108b3a90, data_high = 0x10bf7e30, heap_low = 0x20000000, heap_high = 0x30000000;
// Match routines (MATCH_DAY/MATCH_ENG): the day's driver, the two callers
// that own a match around the engine, and the match object's own routines.
constexpr std::uint32_t day_driver = 0x101cb9d0, scheduled = 0x101cd5c0, watched = 0x101ccdb0, statistics = 0x10370e10,
                        construct = 0x101d16a0, set_up = 0x101d1760, destroy = 0x101d3e50, advance = 0x101d3f60;
constexpr std::uint32_t match_object_size = 0xdfc;
constexpr std::uint32_t small_data_low = 0x108bba90 - 0x8000, small_data_high = 0x108bba90 + 0x8000;
// What a play on a worker reaches through its own copies (match_play.cpp): the small data around the TOC, DATE's
// static buffers and MATCH_ENG's word at 0x1091e154.
bool copied_for_play(std::uint32_t address) {
    return (address >= small_data_low && address < small_data_high) || (address >= 0x1098db80 && address < 0x1098dbd8) || (address & ~3u) == 0x1091e154;
}
// The calls a play holds back for the post-match phase (match_play.hpp), by entry and by the return address of
// their call in the engine: TACTICS record_result, INJURY note_entry, OFFICIALS_MANAGER's grade.
constexpr std::array<std::pair<std::uint32_t, std::uint32_t>, 3> held_back{{{0x101d4948, 0x103af130}, {0x101f69e8, 0x10186cd0}, {0x101fdb04, 0x102d4590}}};
// The match RNG's words are reached through four TOC slots (seed, table begin, table end, cursor); the C runtime's state is fixed.
constexpr std::uint32_t rng_slots = 0x108b3f00, crt_rng = 0x108b85cc;
// Return addresses of the calls of those routines (the instruction after each `bl`), sorted.
constexpr std::array<std::pair<std::uint32_t, std::uint32_t>, 34> call_sites{{
    {0x10119170, day_driver}, {0x101196b8, day_driver}, {0x10119940, statistics}, {0x10131df8, watched},
    {0x101cb838, destroy}, {0x101cbfac, advance}, {0x101cc008, destroy}, {0x101cc1a8, scheduled}, {0x101cc1e4, construct},
    {0x101cc268, set_up}, {0x101cc284, advance}, {0x101cc368, destroy}, {0x101cc620, scheduled}, {0x101ccb28, construct},
    {0x101ccba4, set_up}, {0x101ccbc0, advance}, {0x101cccac, destroy}, {0x101ccdd8, scheduled}, {0x101ccf1c, advance},
    {0x101cd1ec, scheduled}, {0x101cd4d8, construct}, {0x101cd55c, set_up}, {0x101cd6fc, advance}, {0x101cd748, advance},
    {0x101cd838, destroy}, {0x101cebc0, construct}, {0x101cec38, set_up}, {0x101cec4c, advance}, {0x101ced58, destroy},
    {0x1028df54, watched}, {0x10371bfc, construct}, {0x10371c74, set_up}, {0x10371c88, advance}, {0x10371d10, destroy}}};
// Owners of an access. Matches start at first_match.
enum : std::uint32_t { nobody = 0, other = 1, driver = 2, statistics_caller = 3, scheduled_caller = 4, watched_caller = 5, first_match = 8 };
// A write by other code made after a match finished on the same day carries that match.
constexpr std::uint32_t after_match = 0x40000000;
const char* owner_name(std::uint32_t owner) {
    switch (owner) {
        case nobody: return "before-run"; case other: return "other-code"; case driver: return "day-driver";
        case statistics_caller: return "statistics-caller"; case scheduled_caller: return "scheduled-caller";
        case watched_caller: return "watched-caller";
    }
    return owner & after_match ? "code-after-match" : "match";
}
struct Hex { std::uint32_t value; };
std::ostream& operator<<(std::ostream& out, Hex h);
std::string hex_text(std::uint32_t value) { std::ostringstream text; text << Hex{value}; return text.str(); }
std::ostream& operator<<(std::ostream& out, Hex h) {
    const auto flags = out.flags();
    out << "0x" << std::hex << h.value;
    out.flags(flags);
    return out;
}
}

struct MatchSharing::Impl final : MemoryObserver, AllocatorBoundaryObserver {
    State& s;
    struct Shadow {
        std::uint32_t low, words;
        std::uint32_t *writer, *writer_pc, *reader, *birth;   // per 4-byte word; calloc keeps untouched pages unmapped
        // The play phase alone (inside advance): the match that last wrote and last read the word there, with
        // the code that did, and the match whose call allocated the block the word is in.
        std::uint32_t *play_writer, *play_writer_pc, *play_reader, *play_reader_pc, *block_owner, *play_live;
        // Set-up vs play: the stretch (serial from 1) in which a play last wrote and last read the word, with the code.
        // Stamps: stretch << 8 | the play's index in the stretch. The value the play last read there.
        std::uint32_t *stretch_writer, *stretch_writer_pc, *stretch_reader, *stretch_reader_pc, *stretch_read_value;
        Shadow(std::uint32_t l, std::uint32_t h) : low(l), words((h - l + 3) / 4),
            writer(static_cast<std::uint32_t*>(std::calloc(words, 4))), writer_pc(static_cast<std::uint32_t*>(std::calloc(words, 4))),
            reader(static_cast<std::uint32_t*>(std::calloc(words, 4))), birth(static_cast<std::uint32_t*>(std::calloc(words, 4))),
            play_writer(static_cast<std::uint32_t*>(std::calloc(words, 4))), play_writer_pc(static_cast<std::uint32_t*>(std::calloc(words, 4))),
            play_reader(static_cast<std::uint32_t*>(std::calloc(words, 4))), play_reader_pc(static_cast<std::uint32_t*>(std::calloc(words, 4))),
            block_owner(static_cast<std::uint32_t*>(std::calloc(words, 4))), play_live(static_cast<std::uint32_t*>(std::calloc(words, 4))),
            stretch_writer(static_cast<std::uint32_t*>(std::calloc(words, 4))), stretch_writer_pc(static_cast<std::uint32_t*>(std::calloc(words, 4))),
            stretch_reader(static_cast<std::uint32_t*>(std::calloc(words, 4))), stretch_reader_pc(static_cast<std::uint32_t*>(std::calloc(words, 4))),
            stretch_read_value(static_cast<std::uint32_t*>(std::calloc(words, 4))) {}
        ~Shadow() {
            for (auto* table : {writer, writer_pc, reader, birth, play_writer, play_writer_pc, play_reader, play_reader_pc, block_owner, play_live,
                                stretch_writer, stretch_writer_pc, stretch_reader, stretch_reader_pc, stretch_read_value}) std::free(table);
        }
    };
    Shadow data{data_low, data_high}, heap{heap_low, heap_high};
    // `held`: a call a play holds back (held_back); it keeps its caller's owner.
    struct Span { std::uint32_t entry, owner, sp; bool below; std::uint64_t executed; bool held = false; };
    std::vector<Span> spans;
    struct Match {
        std::uint32_t object = 0, caller = other, advances = 0, day = 0;
        bool advanced = false, finished = false;
        std::uint64_t instructions = 0, stack_reads = 0, stack_writes = 0, own_reads = 0, own_writes = 0;
        std::uint64_t reads = 0, writes = 0;                       // outside the stack and the match object
        std::uint64_t new_words_written = 0;                       // words outside it this match had not written last
        std::uint64_t draws = 0, crt_draws = 0, allocator_calls = 0;
        std::uint64_t reads_from_match = 0, reads_from_later_driver = 0;   // distinct words another match (or the driver after one) wrote
        std::uint64_t overwrites_of_match = 0;                     // distinct words another match wrote, overwritten unread
    };
    std::vector<Match> matches;
    std::unordered_map<std::uint32_t, std::uint32_t> current;     // match object -> owner
    std::uint32_t last_finished = 0;                              // on the current day
    std::uint32_t last_finished_ever = first_match - 1;          // for the birth of allocated blocks
    std::uint64_t pending_size = 0, sized_allocations = 0, unsized_allocator_calls = 0, days = 0;
    unsigned allocator_depth = 0;
    std::uint64_t driver_calls = 0, events_logged = 0;
    std::map<std::uint32_t, std::uint64_t> entries, draws_by_owner_class, allocator_by_owner_class;
    // Flows between owners: (class of flow, writer PC, reader PC) -> uses.
    struct Flow { std::uint64_t accesses = 0, words = 0; std::uint32_t sample = 0; std::map<std::uint32_t, std::uint64_t> allocations; };
    std::map<std::tuple<int, bool, std::uint32_t, std::uint32_t>, Flow> flows;   // class: kind + 10 (through other code) + 100 (block born after the writer's match)
    // What other owners read of what matches wrote (the matches' outputs), distinct words by reader class.
    std::map<std::uint32_t, std::uint64_t> outputs_read_by;
    std::vector<std::string> log;
    // Conflicts between the play phases of two matches of one game day: what would race, or depend on the
    // order of threads, if those phases ran at once. Outside each match's stack, object and own blocks, the
    // RNG and the allocator. 0: a play reads what another play wrote; 1: both write; 2: a play writes what
    // another play read. Key: (class, the other play's PC, this PC).
    struct Conflict { std::uint64_t accesses = 0; std::uint32_t sample = 0; std::unordered_set<std::uint32_t> words; std::string block; };
    // Live blocks of the C facades: size, the owner whose call allocated them and that call's return address.
    struct Live { std::uint32_t size, owner, link; };
    std::map<std::uint32_t, Live> live;
    std::uint32_t pending_link = 0;
    std::string block_of(std::uint32_t address) {
        auto after = live.upper_bound(address);
        if (after == live.begin() || address - std::prev(after)->first >= std::prev(after)->second.size) {
            if (address < heap_low) return "static data";
            // The host's records hold every live block, also those allocated before the observation.
            const auto record = s.allocated.upper_bound(address);
            if (record != s.allocated.begin() && address - std::prev(record)->first < std::prev(record)->second)
                return "heap, block " + hex_text(std::prev(record)->first) + "+" + hex_text(address - std::prev(record)->first) + " of " +
                       std::to_string(std::prev(record)->second) + " bytes, not dated";
            return "heap, no dated block";
        }
        const auto& [start, block] = *std::prev(after);
        return "block+" + hex_text(address - start) + " of " + std::to_string(block.size) + " bytes allocated by " +
               (block.owner >= first_match ? "match " + std::to_string(block.owner - first_match) : owner_name(block.owner)) + " at " + hex_text(block.link);
    }
    std::map<std::tuple<int, std::uint32_t, std::uint32_t>, Conflict> conflicts;
    std::uint64_t play_accesses = 0;
    void conflict(int kind_of, std::uint32_t other_pc, std::uint32_t address) {
        auto& entry = conflicts[{kind_of, other_pc, s.pc}];
        ++entry.accesses;
        if (!entry.sample) { entry.sample = address; entry.block = block_of(address) + ", this match " + std::to_string(owner() - first_match); }
        if (entry.words.size() < 200000) entry.words.insert(address);
    }
    void play_access(Shadow& map, std::uint32_t word, std::uint32_t address, bool write, std::uint32_t o) {
        ++play_accesses;
        const auto other_today = [&](std::uint32_t match) { return match && match != o && matches[match - first_match].day == days; };
        if (write) {
            if (other_today(map.play_writer[word])) conflict(1, map.play_writer_pc[word], address);
            else if (map.play_writer[word] != o && other_today(map.play_reader[word])) conflict(2, map.play_reader_pc[word], address);
            map.play_writer[word] = o; map.play_writer_pc[word] = s.pc;
        } else {
            if (other_today(map.play_writer[word])) conflict(0, map.play_writer_pc[word], address);
            if (map.play_reader[word] != o) { map.play_reader[word] = o; map.play_reader_pc[word] = s.pc; }
        }
    }
    // Blocks allocated while a match's advance runs: where each one is freed. A play phase on its own thread
    // must hand the survivors over to the code that frees them.
    struct Born { std::uint32_t owner, size; };
    std::unordered_map<std::uint32_t, Born> born;
    std::uint64_t born_total = 0, freed_same_advance = 0, freed_same_match = 0, freed_other_match = 0, freed_outside = 0,
                  foreign_frees = 0, born_bytes = 0, surviving_bytes = 0;
    std::map<std::uint32_t, std::uint64_t> survivor_sizes, survivor_freers;
    bool in_advance() const {
        for (auto span = spans.rbegin(); span != spans.rend(); ++span) if (!span->held) return span->entry == advance;
        return false;
    }
    // Set-up vs play. The in_order driver marks (match_day_mark_hook) where a parallel stretch would set up a
    // match while the plays of the stretch's earlier matches run beside it, where a play runs and where the
    // post-match work (after the stretch's plays) runs. Within a stretch every play the replay saw before a
    // set-up belongs to an earlier match, so a set-up access to a word such a play wrote, or a set-up write of
    // a word it read, is a race once set-up and play overlap. Left out as in the play conflicts: stacks, the
    // play's match object and blocks, RNG words, the allocator, and the calls a play holds back.
    enum class Phase { outside, set_up, play, finish } phase = Phase::outside;
    std::uint32_t stretch = 0, plays_in_stretch = 0;
    bool stretch_open = false;
    // Per conflicting (stretch, play index, set-up index): words, and of the set-up writes after a play's read,
    // how many left the word as the play had read it.
    struct Pair { std::uint64_t words = 0, unchanged = 0; std::string block; };
    std::map<std::tuple<int, std::uint32_t, std::uint32_t, std::uint32_t>, Pair> set_up_pairs;
    std::uint32_t word_now(std::uint32_t address) { const auto bytes = s.memory.copy_out(address & ~3u, 4); return std::uint32_t(read_be<4>(bytes.data())); }
    unsigned held_depth = 0;
    std::uint64_t stretches = 0, marked_set_ups = 0, marked_plays = 0, set_up_accesses = 0, play_recorded = 0, held_accesses = 0;
    std::map<std::uint32_t, std::uint64_t> held_calls;
    // 5: set-up reads what a play wrote; 6: set-up writes what a play read; 7: both write; 8-10 the same in
    // memory a play reaches through its own copies (copied_for_play). Key: (kind, play PC, set-up PC).
    std::map<std::tuple<int, std::uint32_t, std::uint32_t>, Conflict> set_up_conflicts;
    void mark(MatchDayMark kind) {
        track();
        switch (kind) {
            case MatchDayMark::set_up:
                if (!stretch_open) { stretch_open = true; ++stretch; ++stretches; plays_in_stretch = 0; }
                phase = Phase::set_up; ++marked_set_ups; break;
            case MatchDayMark::play: phase = Phase::play; ++marked_plays; ++plays_in_stretch; break;
            case MatchDayMark::finish: phase = Phase::finish; break;
            case MatchDayMark::stretch_end: phase = Phase::outside; stretch_open = false; break;
        }
    }
    void set_up_conflict(int kind_of, std::uint32_t play_pc, std::uint32_t address, std::uint32_t stamp, int unchanged = -1) {
        kind_of += copied_for_play(address) ? 3 : 0;
        auto& entry = set_up_conflicts[{kind_of, play_pc, s.pc}];
        ++entry.accesses;
        if (!entry.sample) { entry.sample = address; entry.block = block_of(address); }
        if (entry.words.size() < 200000 && entry.words.insert(address).second) {
            auto& pair = set_up_pairs[{kind_of, stamp >> 8, stamp & 0xff, plays_in_stretch}];
            if (!pair.words++) pair.block = block_of(address);
            if (unchanged == 1) ++pair.unchanged;
        }
    }
    void set_up_vs_play(Shadow& map, std::uint32_t word, std::uint32_t address, bool write, const Match* match, std::uint32_t o) {
        if (phase == Phase::play) {
            if (!match || !in_advance() || (address >= match->object && address < match->object + 0xe0bc) || map.block_owner[word] == o) return;
            if (held_depth) { ++held_accesses; return; }
            ++play_recorded;
            const auto stamp = stretch << 8 | (plays_in_stretch - 1);
            if (write) { map.stretch_writer[word] = stamp; map.stretch_writer_pc[word] = s.pc; }
            else { map.stretch_reader[word] = stamp; map.stretch_reader_pc[word] = s.pc; map.stretch_read_value[word] = word_now(address); }
        } else if (phase == Phase::set_up) {
            ++set_up_accesses;
            if (map.stretch_writer[word] >> 8 == stretch) set_up_conflict(write ? 7 : 5, map.stretch_writer_pc[word], address, map.stretch_writer[word]);
            else if (write && map.stretch_reader[word] >> 8 == stretch)
                set_up_conflict(6, map.stretch_reader_pc[word], address, map.stretch_reader[word], word_now(address) == map.stretch_read_value[word]);
        }
    }
    std::uint32_t pending_serial = 0;
    void freed(std::uint32_t block) {
        const auto found = born.find(block);
        if (found == born.end()) { if (in_advance() && block >= heap_low) ++foreign_frees; return; }
        const auto o = owner();
        if (o == found->second.owner && in_advance() && advance_serial == found->second.size >> 24) ++freed_same_advance;
        else {
            if (o == found->second.owner) ++freed_same_match; else if (match_of(o)) ++freed_other_match; else ++freed_outside;
            surviving_bytes += found->second.size & 0xffffff;
            ++survivor_sizes[found->second.size & 0xffffff];
            ++survivor_freers[s.pc];
        }
        born.erase(found);
    }
    std::uint32_t advance_serial = 0;   // low 8 bits tag the advance call a block was born in
    std::uint64_t unowned_draws = 0, draw_samples = 0;
    std::map<std::uint32_t, std::uint64_t> draw_callers;
    std::vector<std::uint8_t> stack_copy;
    const std::uint8_t* stack_bytes(std::uint32_t address) { stack_copy = s.memory.copy_out(address, 4); return stack_copy.data(); }

    std::array<std::uint32_t, 4> rng_words{};
    std::uint32_t rng_cursor = 0, date_word = 0, today = 0;
    explicit Impl(State& state) : s(state) {
        for (unsigned n = 0; n < 4; ++n) rng_words[n] = std::uint32_t(state.memory.read<4>(rng_slots + n * 4)) & ~3u;
        rng_cursor = rng_words[3];
        date_word = std::uint32_t(state.memory.read<4>(0x108b3f10));
        today = std::uint32_t(state.memory.read<2>(date_word));
    }
    std::uint32_t sp() const { return std::uint32_t(s.r<4>(4)); }
    std::uint32_t owner() const { return spans.empty() ? other : spans.back().owner; }
    Match* match_of(std::uint32_t o) { return o >= first_match && !(o & after_match) ? &matches[o - first_match] : nullptr; }
    static std::uint32_t owner_class(std::uint32_t o) { return o & after_match ? driver : std::min(o, std::uint32_t(first_match)); }

    // Spans whose stack pointer is back at (or above) its entry value have returned.
    void track() {
        const auto now = sp();
        while (!spans.empty()) {
            auto& top = spans.back();
            if (now < top.sp) { top.below = true; return; }
            if (!top.below) return;
            if (top.held) --held_depth; else close(top);
            spans.pop_back();
        }
    }
    void close(const Span& span) {
        if (auto* match = match_of(span.owner)) {
            match->instructions += s.executed - span.executed;
            if (span.entry == advance) { match->advanced = true; last_finished = last_finished_ever = span.owner; }
            if (span.entry == destroy) match->finished = true;
        }
    }
    std::uint32_t match_for(std::uint32_t object, bool fresh_allowed) {
        const auto found = current.find(object);
        if (found != current.end()) {
            const auto& match = matches[found->second - first_match];
            if (!fresh_allowed || !(match.advanced || match.finished)) return found->second;
        }
        matches.push_back({});
        matches.back().object = object;
        matches.back().day = std::uint32_t(days);
        for (auto span = spans.rbegin(); span != spans.rend(); ++span)
            if (span->owner < first_match) { matches.back().caller = span->owner; break; }
        return current[object] = first_match + std::uint32_t(matches.size() - 1);
    }
    void probe() { track(); open(s.pc, sp()); }
    // A call of a match routine: seen by the dispatcher's probe, or (the app calls C++ owners in place, past the
    // probe) by the callee's prologue saving one of the known return addresses in its caller's frame.
    void open(std::uint32_t pc, std::uint32_t at) {
        if (!spans.empty() && spans.back().entry == pc && spans.back().sp == at) return;
        std::uint32_t o;
        switch (pc) {
            case day_driver: o = driver; ++driver_calls; break;
            case scheduled: o = scheduled_caller; break;
            case watched: o = watched_caller; break;
            case statistics: o = statistics_caller; break;
            case 0x103af130: case 0x10186cd0: case 0x102d4590: open_held(pc, at); return;
            case construct: case set_up: o = match_for(std::uint32_t(s.r<4>(12)), true); break;
            case destroy: o = match_for(std::uint32_t(s.r<4>(12)), false); break;
            case advance: {
                // The day's driver reuses one object: an advance after its destroy starts the next match.
                const auto found = current.find(std::uint32_t(s.r<4>(12)));
                o = match_for(std::uint32_t(s.r<4>(12)), found != current.end() && matches[found->second - first_match].finished);
                break;
            }
            default: return;
        }
        ++entries[pc];
        if (pc == advance) { ++matches[o - first_match].advances; advance_serial = (advance_serial + 1) & 0xff; }
        if (events_logged++ < 400) {
            std::ostringstream line;
            line << Hex{pc} << " r3=" << Hex{std::uint32_t(s.r<4>(12))} << " r4=" << Hex{std::uint32_t(s.r<4>(16))} << " sp=" << Hex{at}
                 << " depth=" << spans.size() << " owner=" << (o >= first_match ? "match " + std::to_string(o - first_match) : owner_name(o));
            log.push_back(line.str());
        }
        spans.push_back({pc, o, at, false, s.executed});
    }

    // A held-back call is keyed by its entry alone (none of the three recurses): the probe and the prologue's
    // save of the return address both open it, at the same entry.
    void open_held(std::uint32_t pc, std::uint32_t at) {
        if (!spans.empty() && spans.back().held && spans.back().entry == pc) return;
        if (phase == Phase::play && in_advance()) ++held_calls[pc];
        spans.push_back({pc, owner(), at, false, s.executed, true});
        ++held_depth;
    }
    Shadow* shadow(std::uint32_t address) {
        if (address >= heap_low && address < heap_high) return &heap;
        if (address >= data_low && address < data_high) return &data;
        return nullptr;
    }
    // 0: RNG words, 1: allocator (inside an allocator call), 2: everything else.
    int kind(std::uint32_t address) const {
        if (std::find(rng_words.begin(), rng_words.end(), address & ~3u) != rng_words.end() || (address & ~3u) == crt_rng) return 0;
        return allocator_depth ? 1 : 2;
    }
    void note(int flow, bool overwrite, std::uint32_t writer_pc, std::uint32_t address, bool distinct, std::uint32_t from) {
        if (address >= heap_low && heap.birth[(address - heap_low) / 4] >= from) flow += 100;
        auto& entry = flows[{flow, overwrite, writer_pc, s.pc}];
        ++entry.accesses;
        if (!distinct) return;
        ++entry.words;
        if (!entry.sample) entry.sample = address;
        if (address >= heap_low) {
            auto allocation = s.allocated.upper_bound(address);
            if (allocation != s.allocated.begin() && address - std::prev(allocation)->first < std::prev(allocation)->second)
                ++entry.allocations[std::prev(allocation)->second];
            else ++entry.allocations[0];
        }
    }
    void access(std::uint32_t start, std::uint64_t size, bool write) {
        track();
        const auto o = owner();
        auto* match = match_of(o);
        if (start >= stack_low && start < stack_high) {
            if (match) ++(write ? match->stack_writes : match->stack_reads);
            return;
        }
        if (write && start <= rng_cursor && start + size > rng_cursor) {
            ++draws_by_owner_class[owner_class(o)];
            // Where the draws outside any span come from: one in 1,024, every return address on the guest stack.
            if (!match && !(++unowned_draws & 1023)) {
                ++draw_samples;
                std::uint32_t frame = sp();
                for (unsigned depth = 0; depth < 96 && frame >= stack_low && frame + 12 <= stack_high; ++depth) {
                    const auto next = std::uint32_t(read_be<4>(stack_bytes(frame))), link = std::uint32_t(read_be<4>(stack_bytes(frame + 8)));
                    if (link >= 0x10000000 && link < 0x108b3a84) ++draw_callers[link];
                    if (next <= frame) break;
                    frame = next;
                }
            }
            if (match) ++match->draws;
        }
        if (write && start <= crt_rng && start + size > crt_rng && match) ++match->crt_draws;
        const bool own = match && start >= match->object && start < match->object + match_object_size;
        if (match) ++(own ? (write ? match->own_writes : match->own_reads) : (write ? match->writes : match->reads));
        auto* map = shadow(start);
        if (!map) return;
        // The driver's writes after a match carry that match, so a later match's read of them shows.
        const auto as_writer = !match && last_finished ? after_match | last_finished : o;
        for (auto word = (start - map->low) / 4, last = std::uint32_t((start + std::max<std::uint64_t>(size, 1) - 1 - map->low) / 4);
             word <= last && word < map->words; ++word) {
            const auto address = map->low + word * 4, previous = map->writer[word];
            if (stretch_open && kind(address) == 2) set_up_vs_play(*map, word, address, write, match, o);
            // The TOC and the small data around it (r2 - 0x8000 up): what a play phase writes there, and what
            // code outside the play phases then reads of it. A worker with a private copy of that area keeps
            // the first to itself and would hide the second. 3: read outside; 4: every word written.
            if (address >= small_data_low && address < small_data_high && kind(address) == 2) {
                const bool playing = match && in_advance();
                if (write) {
                    if (playing) { conflict(4, 0, address); map->play_live[word] = s.pc; } else map->play_live[word] = 0;
                } else if (!playing && map->play_live[word]) conflict(3, map->play_live[word], address);
            }
            // The whole match object (0xe0bc bytes; the original reuses one address, a phased day has one per match).
            if (match && in_advance() && !(address >= match->object && address < match->object + 0xe0bc) && map->block_owner[word] != o && kind(address) == 2)
                play_access(*map, word, address, write, o);
            const bool seen = map->reader[word] == o;
            if (write) {
                if (match && !own && previous != o) {
                    ++match->new_words_written;
                    if (match_of(previous) && !seen) { ++match->overwrites_of_match; note(kind(address), true, map->writer_pc[word], address, true, previous); }
                }
                map->writer[word] = as_writer;
                map->writer_pc[word] = s.pc;
                map->reader[word] = o;      // its own value from here on
                continue;
            }
            const auto from = previous & after_match ? (previous & ~after_match) : previous;
            if (match && previous != o && (match_of(previous) || (previous & after_match)) && from != o) {
                if (!seen) ++(previous & after_match ? match->reads_from_later_driver : match->reads_from_match);
                note(kind(address) + (previous & after_match ? 10 : 0), false, map->writer_pc[word], address, !seen, from);
            } else if (!match && match_of(previous) && !seen) {
                ++outputs_read_by[owner_class(o)];
            }
            map->reader[word] = o;
        }
    }
    void mapped(std::uint32_t, std::uint64_t) override {}
    void cleared(std::uint32_t start, std::uint64_t size) override { access(start, size, true); }
    void written(std::uint32_t start, const std::uint8_t* bytes, std::size_t size) override {
        // A new game date ends the day: matches of different days stay in order anyway.
        if (size == 4 && start >= stack_low && start < stack_high) {
            const auto value = std::uint32_t(read_be<4>(bytes));
            for (const auto& [link, entry] : held_back)
                if (value == link && start - 8 == sp()) { track(); open_held(entry, start - 8); }
            if (value >= 0x10119170 && value <= 0x10371d10)
                if (const auto found = std::lower_bound(call_sites.begin(), call_sites.end(), std::pair<std::uint32_t, std::uint32_t>{value, 0});
                    found != call_sites.end() && found->first == value && start - 8 == sp()) { track(); open(found->second, start - 8); }
        }
        if (start == date_word && size >= 2) {
            const auto day = std::uint32_t(bytes[0]) << 8 | bytes[1];
            if (day != today) { today = day; ++days; last_finished = 0; }
        }
        access(start, size, true);
    }
    void read(std::uint32_t start, const std::uint8_t*, unsigned size) override { access(start, size, false); }
    void enter(const State& state, std::uint32_t entry, bool) override {
        if (!allocator_depth++) {
            track();
            // The C facades give the size; blocks taken straight from a pool or arena routine are not dated.
            pending_size = entry == 0x10775130 ? state.r<4>(12) : entry == 0x107751b0 ? state.r<4>(16)
                         : entry == 0x10775200 ? state.r<4>(12) * state.r<4>(16) : 0;
            if (!pending_size && entry != 0x10775170) ++unsized_allocator_calls;
            if (entry == 0x10775170 || entry == 0x107751b0) { freed(std::uint32_t(state.r<4>(12))); live.erase(std::uint32_t(state.r<4>(12))); }
            pending_link = std::uint32_t(state.r<4>(4128));
            ++allocator_by_owner_class[owner_class(owner())];
            if (auto* match = match_of(owner())) ++match->allocator_calls;
        }
    }
    void leave(State& state, std::uint32_t, bool) override {
        if (!allocator_depth || --allocator_depth || !pending_size) return;
        const auto block = std::uint32_t(state.r<4>(12));
        if (block >= heap_low && block < heap_high && pending_size < 0x4000000) {
            ++sized_allocations;
            live[block] = {std::uint32_t(pending_size), owner(), pending_link};
            if (in_advance()) { ++born_total; born_bytes += pending_size; born[block] = {owner(), std::uint32_t(std::min<std::uint64_t>(pending_size, 0xffffff)) | advance_serial << 24}; }
            for (auto word = (block - heap_low) / 4, last = std::uint32_t((block + pending_size - 1 - heap_low) / 4); word <= last && word < heap.words; ++word) {
                heap.birth[word] = last_finished_ever; heap.block_owner[word] = match_of(owner()) ? owner() : 0;
                heap.stretch_writer[word] = heap.stretch_reader[word] = 0;   // a new block: what plays did there before is gone
            }
        }
        pending_size = 0;
    }
};

namespace { void* marked = nullptr; }   // the Impl the driver's marks go to
MatchSharing::MatchSharing(State& state) : impl(std::make_unique<Impl>(state)) {
    state.allocator_observer = impl.get();
    marked = impl.get();
    match_day_mark_hook = [](State&, MatchDayMark kind, std::uint32_t) { if (marked) static_cast<Impl*>(marked)->mark(kind); };
}
MatchSharing::~MatchSharing() {
    if (impl->s.allocator_observer == impl.get()) impl->s.allocator_observer = nullptr;
    if (marked == impl.get()) { marked = nullptr; match_day_mark_hook = nullptr; }
}
MemoryObserver* MatchSharing::observer() { return impl.get(); }
void MatchSharing::probe(State&) { impl->probe(); }

void MatchSharing::report(std::ostream& out) const {
    const auto& i = *impl;
    out << "== match sharing ==\nentries seen by the probe:";
    for (const auto& [pc, count] : i.entries) out << ' ' << Hex{pc} << '=' << count;
    out << "\ndays: " << i.days << "; dated allocations: " << i.sized_allocations << "; allocator calls without a size: " << i.unsized_allocator_calls;
    out << "\nmatches: " << i.matches.size() << "; open spans at the end: " << i.spans.size() << '\n';
    out << "first events:\n";
    for (std::size_t n = 0; n < std::min<std::size_t>(i.log.size(), 60); ++n) out << "  " << i.log[n] << '\n';
    out << "RNG draws (cursor writes) by owner:";
    for (const auto& [o, count] : i.draws_by_owner_class) out << ' ' << owner_name(o) << '=' << count;
    out << "\nreturn addresses under draws outside any match span (" << i.draw_samples << " samples):";
    {
        std::vector<std::pair<std::uint64_t, std::uint32_t>> rows;
        for (const auto& [link, count] : i.draw_callers) rows.push_back({count, link});
        std::sort(rows.rbegin(), rows.rend());
        for (std::size_t n = 0; n < std::min<std::size_t>(rows.size(), 70); ++n) out << ' ' << Hex{rows[n].second} << '=' << rows[n].first;
    }
    out << "\nblocks allocated inside advance: " << i.born_total << " (" << i.born_bytes << " bytes); freed in the same advance call "
        << i.freed_same_advance << ", later by the same match " << i.freed_same_match << ", by another match " << i.freed_other_match
        << ", by code outside matches " << i.freed_outside << ", never freed in the run " << i.born.size() << "; bytes of those freed later "
        << i.surviving_bytes << "; frees inside advance of blocks born elsewhere " << i.foreign_frees;
    out << "\n  sizes of blocks freed later:";
    { std::size_t n = 0; for (const auto& [size, count] : i.survivor_sizes) if (n++ < 24) out << ' ' << size << 'x' << count; }
    out << "\n  PCs freeing them:";
    { std::size_t n = 0; for (const auto& [pc, count] : i.survivor_freers) if (n++ < 24) out << ' ' << Hex{pc} << 'x' << count; }
    {
        std::map<std::uint32_t, std::uint64_t> sizes;
        for (const auto& [block, b] : i.born) ++sizes[b.size & 0xffffff];
        out << "\n  sizes of blocks never freed:";
        std::size_t n = 0; for (const auto& [size, count] : sizes) if (n++ < 24) out << ' ' << size << 'x' << count;
    }
    out << "\nallocator calls by owner:";
    for (const auto& [o, count] : i.allocator_by_owner_class) out << ' ' << owner_name(o) << '=' << count;
    out << "\nwords matches wrote that others then read, by reader:";
    for (const auto& [o, count] : i.outputs_read_by) out << ' ' << owner_name(o) << '=' << count;
    Impl::Match total;
    std::map<std::uint32_t, std::uint64_t> by_caller, unadvanced;
    for (const auto& m : i.matches) {
        ++by_caller[m.caller];
        if (!m.advanced) ++unadvanced[m.caller];
        total.instructions += m.instructions; total.stack_reads += m.stack_reads; total.stack_writes += m.stack_writes;
        total.own_reads += m.own_reads; total.own_writes += m.own_writes; total.reads += m.reads; total.writes += m.writes;
        total.new_words_written += m.new_words_written; total.draws += m.draws; total.crt_draws += m.crt_draws;
        total.allocator_calls += m.allocator_calls; total.reads_from_match += m.reads_from_match;
        total.reads_from_later_driver += m.reads_from_later_driver; total.overwrites_of_match += m.overwrites_of_match;
        total.advances += m.advances;
    }
    out << "\nmatches by caller:";
    for (const auto& [o, count] : by_caller) out << ' ' << owner_name(o) << '=' << count << " (never advanced: " << unadvanced[o] << ')';
    const auto row = [&](const char* name, const Impl::Match& m) {
        out << name << " instr=" << m.instructions << " advances=" << m.advances << " stack r/w=" << m.stack_reads << '/' << m.stack_writes
            << " object r/w=" << m.own_reads << '/' << m.own_writes << " outside r/w=" << m.reads << '/' << m.writes
            << " outside-words-written=" << m.new_words_written << " draws=" << m.draws << " crt-draws=" << m.crt_draws
            << " allocator=" << m.allocator_calls << " words-from-other-match=" << m.reads_from_match
            << " words-from-code-after-match=" << m.reads_from_later_driver << " overwrites-of-other-match=" << m.overwrites_of_match << '\n';
    };
    // Full matches (minute by minute) against quick ones, by caller: a quick one draws about 20,000 numbers.
    for (const auto& [o, count] : by_caller) {
        std::uint64_t full = 0, full_draws = 0, quick_draws = 0, slices = 0, full_allocator = 0;
        for (const auto& m : i.matches)
            if (m.caller == o) {
                if (m.draws >= 100000) { ++full; full_draws += m.draws; slices += m.advances; full_allocator += m.allocator_calls; }
                else quick_draws += m.draws;
            }
        out << "\n  " << owner_name(o) << ": full=" << full << " (draws " << full_draws << ", advance calls " << slices << ", allocator calls "
            << full_allocator << ") quick=" << count - full << " (draws " << quick_draws << ")";
    }
    out << "\n";
    row("TOTAL", total);
    for (std::size_t n = 0; n < i.matches.size(); ++n)
        if (n < 12 || n + 3 >= i.matches.size()) {
            const auto name = "match " + std::to_string(n) + " (" + owner_name(i.matches[n].caller) + ", object " +
                              hex_text(i.matches[n].object) + ")";
            row(name.c_str(), i.matches[n]);
        }
    static const char* const conflict_names[] = {"play conflicts, a play reads what another play of the day wrote",
        "play conflicts, two plays of the day write", "play conflicts, a play writes what another play of the day read",
        "small data, code outside the play phases reads what a play wrote", "small data, written by a play"};
    out << "\naccesses of play phases outside their stack, object, own blocks, RNG and allocator: " << i.play_accesses << '\n';
    for (int kind_of = 0; kind_of < 5; ++kind_of) {
        std::vector<std::pair<std::tuple<int, std::uint32_t, std::uint32_t>, const Impl::Conflict*>> rows;
        std::uint64_t words = 0, accesses = 0;
        for (const auto& [key, value] : i.conflicts)
            if (std::get<0>(key) == kind_of) { rows.push_back({key, &value}); words += value.words.size(); accesses += value.accesses; }
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second->words.size() > b.second->words.size(); });
        out << "\n-- " << conflict_names[kind_of] << ": " << words << " distinct words, " << accesses << " accesses, " << rows.size() << " PC pairs --\n";
        for (std::size_t n = 0; n < std::min<std::size_t>(rows.size(), 600); ++n)
            out << "  writer " << Hex{std::get<1>(rows[n].first)} << " -> " << (kind_of == 0 || kind_of == 3 ? "reader " : "writer ") << Hex{std::get<2>(rows[n].first)}
                << ": words=" << rows[n].second->words.size() << " accesses=" << rows[n].second->accesses << " sample=" << Hex{rows[n].second->sample}
                << " in " << rows[n].second->block << '\n';
    }
    {
        static const char* const names[] = {"set-up reads what an earlier play of the stretch wrote", "set-up writes what an earlier play of the stretch read",
            "set-up and an earlier play of the stretch both write"};
        out << "\n== set-up vs play (in_order marks) ==\nstretches " << i.stretches << ", set-up marks " << i.marked_set_ups << ", plays " << i.marked_plays
            << "; set-up side accesses " << i.set_up_accesses << "; play accesses recorded " << i.play_recorded << "; accesses inside held-back calls " << i.held_accesses
            << "; held-back calls in plays:";
        for (const auto& [pc, count] : i.held_calls) out << ' ' << Hex{pc} << '=' << count;
        out << '\n';
        for (int kind_of = 5; kind_of <= 10; ++kind_of) {
            std::vector<std::pair<std::tuple<int, std::uint32_t, std::uint32_t>, const Impl::Conflict*>> rows;
            std::uint64_t words = 0, accesses = 0;
            for (const auto& [key, value] : i.set_up_conflicts)
                if (std::get<0>(key) == kind_of) { rows.push_back({key, &value}); words += value.words.size(); accesses += value.accesses; }
            std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second->words.size() > b.second->words.size(); });
            out << "-- " << names[(kind_of - 5) % 3] << (kind_of >= 8 ? " (in memory the play reaches through its own copies)" : "") << ": " << words
                << " distinct words, " << accesses << " accesses, " << rows.size() << " PC pairs --\n";
            for (std::size_t n = 0; n < std::min<std::size_t>(rows.size(), 200); ++n)
                out << "  play " << Hex{std::get<1>(rows[n].first)} << " / set-up " << Hex{std::get<2>(rows[n].first)} << ": words=" << rows[n].second->words.size()
                    << " accesses=" << rows[n].second->accesses << " sample=" << Hex{rows[n].second->sample} << " in " << rows[n].second->block << '\n';
        }
        out << "-- by (kind, stretch, play index, set-up index): distinct words (of set-up writes after a play's read: left as read) --\n";
        for (const auto& [key, pair] : i.set_up_pairs)
            out << "  kind " << std::get<0>(key) << " stretch " << std::get<1>(key) << " play " << std::get<2>(key) << " set-up " << std::get<3>(key)
                << ": " << pair.words << " (" << pair.unchanged << "), first in " << pair.block << "\n";
    }
    static const char* const kinds[] = {"RNG words", "allocator", "game data"};
    for (const int flow : {2, 102, 12, 112, 1, 101, 11, 111, 0, 10})
        for (const bool overwrite : {false, true}) {
            std::vector<std::pair<std::tuple<int, bool, std::uint32_t, std::uint32_t>, const Impl::Flow*>> rows;
            std::uint64_t words = 0, accesses = 0;
            for (const auto& [key, value] : i.flows)
                if (std::get<0>(key) == flow && std::get<1>(key) == overwrite) { rows.push_back({key, &value}); words += value.words; accesses += value.accesses; }
            if (rows.empty()) continue;
            std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second->words > b.second->words; });
            out << "\n-- " << kinds[flow % 10] << ": a match " << (overwrite ? "overwrites unread" : "reads") << " what "
                << (flow % 100 >= 10 ? "other code wrote after another match" : "another match wrote")
                << (flow >= 100 ? ", in a block allocated after that match" : flow % 10 ? "" : "") << ": " << words << " distinct words, "
                << accesses << " accesses, " << rows.size() << " (writer PC, reader PC) pairs --\n";
            for (std::size_t n = 0; n < std::min<std::size_t>(rows.size(), flow == 12 || flow == 2 ? 400 : 12); ++n) {
                const auto& [key, value] = rows[n];
                out << "  writer " << Hex{std::get<2>(key)} << " -> " << (overwrite ? "writer " : "reader ") << Hex{std::get<3>(key)} << ": words="
                    << value->words << " accesses=" << value->accesses << " sample=" << Hex{value->sample} << " allocation sizes:";
                std::size_t shown = 0;
                for (const auto& [size, count] : value->allocations) if (shown++ < 4) out << ' ' << size << "x" << count;
                out << '\n';
            }
        }
}
}
