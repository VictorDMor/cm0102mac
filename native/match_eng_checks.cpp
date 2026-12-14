// Original-versus-C++ checks of MATCH_ENG.CPP from real match states. See
// match_eng_checks.hpp. Three kinds of evidence, reported separately:
//   live     every listed routine's real calls during a bounded match interval
//            (the first --all calls of each and then every --every-th);
//   cases    the listed calls from the blocks' case lists, at several real states;
//   mutated  a call repeated with changed input values the original really read,
//            so branches the match did not take run on both sides.
// A mutated call in which both sides fault alike is counted apart, never as a pass.
// --corrupt is the negative control: a check must then fail.
#include "match_eng_checks.hpp"
#include "application_exit.hpp"
#include "code_fragment_adapter.hpp"
#include "guest_abi.hpp"
#include "match_eng_adapter.hpp"
#include "match_replay.hpp"
#include "match_turbo.hpp"
#include "routine_check.hpp"
#include "../Tests/support/match_accesses.hpp"
#include "../Tests/support/production_routes.hpp"
#include <unistd.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <string_view>
#include <tuple>

#if defined(CM_MATCH_ENG_COVERAGE)
extern "C" int __llvm_profile_write_file(void);
extern "C" void __llvm_profile_set_filename(const char*);
#endif

using namespace cm::aot;
using namespace cm::aot::match_eng_checks;

namespace cm::aot::match_eng_checks {
namespace {
std::vector<std::pair<const char*, CaseList>>& blocks() {
    static std::vector<std::pair<const char*, CaseList>> list;
    return list;
}
}
CaseBlock::CaseBlock(const char* name, CaseList list) { blocks().emplace_back(name, std::move(list)); }
}

namespace {
struct Options {
    std::filesystem::path input;
    std::string block;
    bool world = false;
    unsigned advances = 600, all = 40, every = 400, mutate = 0, mutated_calls = 4, states = 3;
    std::uint32_t seed = 1;
    std::set<std::uint32_t> only;
    bool corrupt = false, live = true, cases = true, strict = false, require_all = false, show_faults = false, call_trace = false, corrupt_trace = false, production = false;
} options;

struct Tally { std::uint64_t returned = 0, faulted = 0, timed_out = 0, calls = 0; };
std::map<std::uint32_t, Tally> case_tally, mutated_tally;
std::map<std::uint32_t, std::uint64_t> observed_calls;
std::uint32_t match_address = 0;
unsigned clocks = 0;

struct Inputs final : CodeFragmentBoundaryObserver {
    void enter(const State&, std::uint32_t, bool) override {}
    void leave(State&, std::uint32_t, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        if (std::string_view(name) != "CarbonLib::Microseconds") return false;
        s.memory.write<8>(s.r<4>(12), 1000000000ULL + 1000000ULL * ++clocks);
        s.pc = s.r<4>(4128);
        return true;
    }
} inputs;

void flush_child() {
#if defined(CM_MATCH_ENG_COVERAGE)
    __llvm_profile_write_file();
#endif
}
const ChangeOnRead* case_change = nullptr;
// Change a real record on the selected read in each child. If one side
// collapsed the reads, it must fail even when rounding hides the difference.
struct ChangingRead final : MemoryObserver {
    Memory& memory;
    MemoryObserver* previous;
    unsigned reads = 0;
    explicit ChangingRead(Memory& m) : memory(m), previous(m.date_observer) { memory.date_observer = this; }
    ~ChangingRead() { memory.date_observer = previous; }
    void mapped(std::uint32_t at, std::uint64_t size) override { if (previous) previous->mapped(at, size); }
    void written(std::uint32_t at, const std::uint8_t* bytes, std::size_t size) override {
        if (previous) previous->written(at, bytes, size);
    }
    void cleared(std::uint32_t at, std::uint64_t size) override { if (previous) previous->cleared(at, size); }
    void read(std::uint32_t at, const std::uint8_t* bytes, unsigned size) override {
        if (previous) previous->read(at, bytes, size);
        const auto& w = case_change->write;
        if (w.address != at || w.size != size || ++reads != case_change->occurrence) return;
        if (size == 1) memory.write<1>(at, w.value);
        else if (size == 2) memory.write<2>(at, w.value);
        else throw std::runtime_error("Unsupported changed read size");
    }
};
void bounded(State& s, std::uint32_t entry, auto run) {
    // Mutated inputs can loop for a very long time on both sides.
    alarm(30);
    s.budget = s.executed + 4'000'000'000ULL;
    if (!case_change) return run(s, entry);
    ChangingRead change(s.memory);
    run(s, entry);
    if (change.reads < case_change->occurrence) throw std::runtime_error("Missing repeated read");
}
void bounded_original(State& s, std::uint32_t entry) { bounded(s, entry, match_eng_run_original); }
void bounded_rewrite(State& s, std::uint32_t entry) { bounded(s, entry, match_eng_run_rewrite); }
void corrupt_draw(State& s, std::uint32_t entry) {
    bounded_rewrite(s, entry);
    guest::Cpu c(s);
    c.set(3, c.r(3) ^ 1);
}

struct Read { std::uint32_t address; unsigned size; };
struct ReadTrace final : MemoryObserver {
    std::set<std::pair<std::uint32_t, unsigned>> seen;
    void mapped(std::uint32_t, std::uint64_t) override {}
    void written(std::uint32_t, const std::uint8_t*, std::size_t) override {}
    void cleared(std::uint32_t, std::uint64_t) override {}
    void read(std::uint32_t address, const std::uint8_t*, unsigned size) override {
        if (seen.size() < 200000) seen.emplace(address, size);
    }
};

// For a child that isn't comparing: the routing of the compared runs, with no nested checks.
RoutineChecker routed_like_compared_runs() {
    const auto* compared = routine_checker;
    return RoutineChecker([compared](std::uint32_t entry) { return compared && compared->wants(entry); }, 0, 0);
}

// What the original reads on this call, from a child running it.
std::vector<Read> reads_of(State& s, std::uint32_t entry) {
    return cm::checks::collect_observations<Read>("original read set " + hex_address(entry), [&](auto send) {
        ReadTrace trace;
        auto silent = routed_like_compared_runs();
        routine_checker = &silent;
        const auto previous = s.memory.date_observer;
        s.memory.date_observer = &trace;
        try { bounded_original(s, entry); }
        catch (const ApplicationExit&) {}
        catch (const std::runtime_error&) { if (options.world) throw; }
        s.memory.date_observer = previous;
        for (const auto& [address, size] : trace.seen) {
            const Read read{address, size};
            send(read);
        }
        flush_child();
    });
}

bool mapped(const State& s, std::uint32_t address) {
    for (const auto& [low, size] : s.memory.mapped_ranges())
        if (address >= low && std::uint64_t(address) < std::uint64_t(low) + size) return true;
    return false;
}

// Interesting replacements for a value the original read.
std::uint64_t replacement(const Read& read, std::uint64_t before, std::mt19937& random) {
    const auto pick = [&](std::initializer_list<std::int64_t> values) { return std::int64_t(*(values.begin() + random() % values.size())); };
    if (read.size == 1) {
        if (random() % 2) return std::uint64_t(pick({0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 15, 20, 50, 100, 127, -1, -2, -128}));
        return before + std::uint64_t(pick({1, -1, 2, -2, 4, -4}));
    }
    if (read.size == 2) {
        if (random() % 2) return std::uint64_t(pick({0, 1, 2, 3, 5, 10, 18, 30, 45, 54, 90, 100, 200, 255, 1000, 0x1ef, 0x3de, 5000, 10000, 32767, -1, -5, -100, -200, -32768}));
        return before + std::uint64_t(pick({1, -1, 10, -10, 100, -100}));
    }
    if (read.size == 4) {
        const float value = std::bit_cast<float>(std::uint32_t(before));
        const bool small = std::uint32_t(before) + 0x10000u < 0x20000u;
        if (small) return std::uint32_t(pick({0, 1, 2, 3, 4, 7, 10, 100, 1000, 0x10000, -1, -2, -100, INT32_MAX, INT32_MIN})) + 0ull;
        const auto bits = [](float f) { return std::uint64_t(std::bit_cast<std::uint32_t>(f)); };
        switch (random() % 9) {
            case 0: return bits(0.f);
            case 1: return bits(-value);
            case 2: return bits(value * 2);
            case 3: return bits(value / 2);
            case 4: return bits(1.f);
            case 5: return bits(-1.f);
            case 6: return bits(1e6f);
            case 7: return bits(std::numeric_limits<float>::quiet_NaN());
            default: return bits(value + 1);
        }
    }
    const double value = std::bit_cast<double>(before);
    const auto bits = [](double d) { return std::bit_cast<std::uint64_t>(d); };
    switch (random() % 8) {
        case 0: return bits(0.);
        case 1: return bits(-value);
        case 2: return bits(value * 2);
        case 3: return bits(value / 2);
        case 4: return bits(1.);
        case 5: return bits(-1.);
        case 6: return bits(1e9);
        default: return bits(std::numeric_limits<double>::quiet_NaN());
    }
}

std::string_view current_label;
const Case* active_case = nullptr;
struct Comparison {
    bool returned = false, timed_out = false;
    std::string fault;
    std::vector<std::string> differences;
};
bool result_control_checked = false;
cm::checks::MatchAccessChecks accesses;
Comparison compare_call(State& s, std::uint32_t entry, unsigned results, bool strict = false, bool corrupt_fault = false) {
    Comparison outcome;
    // Use the same declared result and per-reader contract as a live check.
    // Keep --strict available to diagnose differences in the full image.
    struct Restore {
        bool before = routine_check_native_contract;
        ~Restore() { routine_check_native_contract = before; }
    } restore;
    routine_check_native_contract = !strict && match_eng_native_first(entry);
    if (routine_check_native_contract) results = match_eng_result_flags(entry);
    const auto stop_rewrite = "the rewrite stopped: ", stop_original = "the original stopped: ";
    std::vector<std::string> found;
    try {
        found = compare_routine_call(s, entry, bounded_original, bounded_rewrite, results, corrupt_fault, strict);
        if (options.corrupt && !options.live && !result_control_checked && found.empty()) {
            if (entry == 0x101d3c90) {
                const auto value = compare_routine_call(s, entry, bounded_original, corrupt_draw, results, false, strict);
                if (value.size() != 1 || !value.front().starts_with("r3 "))
                    throw std::runtime_error("Missed a one-bit error in the draw result");
                std::cout << "Detected deliberate draw result corruption: " << value.front() << '\n';
            }
            const auto changed = compare_routine_call(s, entry, bounded_original, bounded_rewrite, results, true, strict);
            if (changed.empty() || !std::ranges::all_of(changed, [](std::string_view line) {
                    return line.starts_with("byte ") || line.starts_with("r31 ");
                })) throw std::runtime_error("Did not detect a corrupted byte or r31 at " + hex_address(entry));
            std::cout << "Detected deliberate result corruption at " << hex_address(entry) << ": " << changed.front() << '\n';
            result_control_checked = true;
        }
    } catch (const std::runtime_error& error) {
        if (std::string_view(error.what()).starts_with("Routine check child ended")) { outcome.timed_out = true; return outcome; }
        throw;
    }
    std::string rewrite_stop, original_stop;
    for (const auto& line : found) {
        if (line.starts_with(stop_rewrite)) rewrite_stop = line.substr(std::string_view(stop_rewrite).size());
        if (line.starts_with(stop_original)) original_stop = line.substr(std::string_view(stop_original).size());
    }
    // Exactly the two stop records. A differing byte, map, heap or import
    // still fails the comparison even when both sides fault at the same address.
    if (found.size() == 2 && !rewrite_stop.empty() && rewrite_stop == original_stop) {
        outcome.fault = rewrite_stop;
        if (options.show_faults) std::cerr << "both faulted at " << hex_address(entry) << " [" << current_label << "]: " << rewrite_stop << '\n';
    }
    else if (found.empty()) outcome.returned = true;
    else outcome.differences = std::move(found);
    return outcome;
}

// --call-trace: check registers a callee can save to the stack, including
// r30/r31 at spatial queries. See spatial_local for the audited exceptions.
// Each side runs in a child recording those registers at each `bl` the module makes through the
// dispatcher; a same-page call or an in-place owner shows on one side only and isn't paired. The
// k-th call from one site to one target on each side are compared, as are how many calls each
// site made and the order of the sites both sides show. A return address the rewrite alone uses
// that doesn't follow a `bl` to that target is wrong. Findings don't stop the run.
struct TracedCall {
    std::uint32_t back, target;
    bool after_bl;
    std::array<std::uint32_t, 19> gprs;
    std::array<std::uint64_t, 18> fprs;
    std::array<std::uint32_t, 8> arguments;
    std::uint32_t ninth = 0, tenth = 0;
    std::uint64_t f1 = 0;
};
// Bits 0-7 are r3-r10 in register_contract.py. The penalty takes a
// stack argument and lineup choice takes two. The work call reads r3, r5 and f1.
constexpr unsigned ninth_argument = 1u << 8, work_argument = 1u << 9, tenth_argument = 1u << 10;
constexpr std::uint32_t refill_return = 0x101d3ce4, rand_entry = 0x1077b770;
unsigned argument_mask(std::uint32_t back, std::uint32_t target) {
    switch (target) {
        case 0x101d3b60: return back >= 0x101d1764 && back <= 0x101d3ac0 ? 0x03 : 0;
        case 0x101d3bf0: return back == 0x101d3b8c ? 0x03 : 0;
        case 0x101d3c50: return back == 0x101d3b9c ? 0x03 : 0;
        case 0x101fef60: return back == 0x101d2c90 ? 0x03 : 0;
        case 0x101ff140: return back == 0x101d3e98 ? 0x03 : 0;
        case 0x102065f0: return back == 0x101d28ac || back == 0x101d2a60 ? 0xff | ninth_argument | tenth_argument : 0;
        case 0x10289560: return 0x01;
        case 0x1022e760: return 0x07;
        case 0x10239590: return back == 0x101df294 ? 0x05 | work_argument : 0;
        case 0x102875f0: return back == 0x101e01bc ? 0x03 : 0;
        case 0x10494d20: return back == 0x101e0f98 ? 0x03 : 0;
        case 0x1021c260: return back == 0x101f50a8 ? 0xff : 0;
        case 0x1021b860: return back == 0x101f5100 ? 0x1f : 0;
        case 0x10221e00: return back == 0x101f5170 ? 0xff | ninth_argument : 0;
        case 0x1021bec0: return back == 0x101f51d0 ? 0x7f : 0;
        case 0x10223100: return back == 0x101f5220 ? 0x1f : 0;
        case 0x10222290: return back == 0x101f5270 ? 0x1f : 0;
        default: return 0;
    }
}
std::vector<TracedCall>* traced_calls = nullptr;
bool (*scripted_services)(State&) = nullptr;
std::array<std::pair<std::uint32_t, std::uint32_t>, 24> recent_dispatches;
unsigned dispatches_seen = 0;
bool trace_probe(State& s) {
    recent_dispatches[dispatches_seen++ % recent_dispatches.size()] = {s.pc, std::uint32_t(s.r<4>(4128))};
    const auto back = std::uint32_t(s.r<4>(4128));
    if (back >= 0x101d16a4 && back <= 0x101fef60) {
        if (traced_calls->size() == 2'000'000) _exit(4); // a prefix cannot establish call order
        const auto word = std::uint32_t(s.memory.read<4>(back - 4));
        const auto offset = std::int32_t(word << 6) >> 6 & ~3;
        TracedCall call{back, s.pc, (word & 0xfc000003) == 0x48000001 && back - 4 + std::uint32_t(offset) == s.pc, {}, {}, {}};
        for (unsigned n = 13; n < 32; ++n) call.gprs[n - 13] = std::uint32_t(s.r<4>(guest::reg::gpr(n)));
        for (unsigned n = 14; n < 32; ++n) call.fprs[n - 14] = s.r<8>(guest::reg::fpr(n));
        const auto mask = argument_mask(back, s.pc);
        for (unsigned n = 0; n < 8; ++n)
            if (mask & (1u << n)) call.arguments[n] = std::uint32_t(s.r<4>(guest::reg::gpr(3 + n)));
        if (mask & work_argument) call.f1 = s.r<8>(guest::reg::fpr(1));
        if (mask & ninth_argument) {
            guest::Cpu c(s);
            call.ninth = c.u32(c.sp() + 0x38);
            if (mask & tenth_argument) call.tenth = c.u32(c.sp() + 0x3c);
        }
        traced_calls->push_back(call);
    }
    return scripted_services(s);
}
std::vector<TracedCall> trace_run(State& s, std::uint32_t entry, RoutineRunner runner) {
    return cm::checks::collect_observations<TracedCall>((runner == bounded_original ? "original trace " : "rewrite trace ") + hex_address(entry), [&](auto send) {
        static std::vector<TracedCall> calls;
        traced_calls = &calls;
        auto silent = routed_like_compared_runs();
        routine_checker = &silent;
        match_eng_call_observer = nullptr;
        dispatch_probe = trace_probe;
        try { runner(s, entry); } catch (const std::runtime_error& error) {
            // Each directed world case already returned cleanly on both sides.
            if (options.world) throw;
            if (options.show_faults) {
                std::cerr << "fault path of " << hex_address(entry) << " (pc " << hex_address(s.pc) << "): " << error.what() << '\n';
                for (unsigned n = dispatches_seen > recent_dispatches.size() ? dispatches_seen - unsigned(recent_dispatches.size()) : 0; n < dispatches_seen; ++n) {
                    const auto& [target, back] = recent_dispatches[n % recent_dispatches.size()];
                    std::cerr << "  " << hex_address(target) << " lr " << hex_address(back) << '\n';
                }
            }
        } catch (const ApplicationExit&) {}
        for (const auto& call : calls) send(call);
        flush_child();
    });
}

struct TraceFinding { std::uint64_t count = 0; std::uint64_t original = 0, rewrite = 0; };
constexpr unsigned wrong_return = 200, wrong_count = 201, wrong_order = 202, wrong_ninth = 203, wrong_tenth = 204;
bool trace_corrupted = false, spatial_corrupted = false, penalty_corrupted = false, work_corrupted = false;
bool refill_corrupted = false, lineup_corrupted = false, queue_corrupted = false;
std::map<std::tuple<std::uint32_t, std::uint32_t, unsigned>, TraceFinding> trace_findings;
std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint64_t> traced_sites;
std::uint64_t traced_pairs = 0;
std::uint64_t compared_arguments = 0, local_differences = 0;

// The native distance and count scans keep their loop state in locals.
// register_contract.py 0x10289560 0x1022e760 gives r3 and r3-r5 respectively.
// The role query also saves the caller's r30/r31 for the BlockMoveData reader.
// Audit only these four call sites. Keep all other non-volatile checks intact.
bool spatial_local(const TracedCall& call, unsigned reg) {
    if (options.strict) return false;
    const bool nearest = (call.back == 0x101e3f84 && call.target == 0x10289560) ||
                         (call.back == 0x101e3fc4 && call.target == 0x1022e760);
    const bool count = (call.back == 0x101e408c && call.target == 0x10289560) ||
                       (call.back == 0x101e40c8 && call.target == 0x1022e760);
    return ((nearest || count) && ((reg >= 27 && reg <= 29) || reg == 131)) || (nearest && reg == 130);
}

// These four callees take only the arguments above. The ref-week stack
// audit finds no reader of the side calculation's locals. Still compare
// r30/r31 at every site, including the role lookup that spills them.
bool tendency_local(std::uint32_t entry, const TracedCall& call, unsigned reg) {
    if (options.strict) return false;
    // rand is a leaf taking no arguments. Only the side caller has native
    // locals here. Keep the pool's r28-r30 and the caller's r31 checked.
    if (entry == 0x101df110 && call.back == refill_return && call.target == rand_entry)
        return reg == 15 || (reg >= 19 && reg <= 27) || (reg >= 124 && reg <= 131);
    const bool site = (call.back == 0x101df294 && call.target == 0x10239590) ||
                      (call.back == 0x101df29c && call.target == 0x10289560) ||
                      (call.back == 0x101e01bc && call.target == 0x102875f0) ||
                      (call.back == 0x101e0f98 && call.target == 0x10494d20);
    return site && (reg == 15 || (reg >= 19 && reg <= 29) || (reg >= 124 && reg <= 131));
}

void compare_traces(State& s, std::uint32_t entry) {
    const auto original = trace_run(s, entry, bounded_original);
    auto rewrite = trace_run(s, entry, bounded_rewrite);
    using Site = std::pair<std::uint32_t, std::uint32_t>;
    std::map<Site, std::size_t> original_calls;
    for (const auto& call : original) ++original_calls[{call.back, call.target}];
    if (options.corrupt_trace && !trace_corrupted) {
        // The control: out of order, one call too many, and one returning nowhere a bl does.
        const auto shown = [&](const TracedCall& call) { return original_calls.count({call.back, call.target}) != 0; };
        const auto first = std::ranges::find_if(rewrite, shown);
        const auto second = std::find_if(first, rewrite.end(), [&](const TracedCall& call) {
            return shown(call) && (call.back != first->back || call.target != first->target);
        });
        if (second != rewrite.end()) {
            std::iter_swap(first, second);
            auto extra = *first;
            rewrite.push_back(extra);
            extra.target += 4;
            extra.after_bl = false;
            rewrite.push_back(extra);
            trace_corrupted = true;
        }
    }
    std::map<Site, std::vector<const TracedCall*>> sites;
    for (const auto& call : rewrite) sites[{call.back, call.target}].push_back(&call);
    const auto record = [&](Site site, unsigned kind, std::uint64_t left, std::uint64_t right) {
        auto& finding = trace_findings[{site.first, site.second, kind}];
        if (!finding.count++) { finding.original = left; finding.rewrite = right; }
    };
    // A diagnostic dispatch probe forces the audited calls through the
    // dispatcher. Losing every occurrence must fail as well as losing one.
    const auto audited = [](Site site) {
        return argument_mask(site.first, site.second) || site == Site{refill_return, rand_entry};
    };
    for (const auto& [site, count] : original_calls)
        if (audited(site) && !sites.contains(site)) record(site, wrong_count, count, 0);
    for (const auto& [site, calls] : sites) {
        const auto seen = original_calls.find(site);
        if (seen == original_calls.end()) {
            if (!calls.front()->after_bl) record(site, wrong_return, 0, calls.size());
            else if (audited(site)) record(site, wrong_count, 0, calls.size());
        } else if (seen->second != calls.size()) {
            record(site, wrong_count, seen->second, calls.size());
        }
    }
    const auto next_shown = [&](const std::vector<TracedCall>& calls, std::size_t& at, const auto& shown) {
        while (at < calls.size() && !shown(Site{calls[at].back, calls[at].target})) ++at;
        return at < calls.size();
    };
    const auto both = [&](Site site) { return sites.count(site) != 0 && original_calls.count(site) != 0; };
    for (std::size_t a = 0, b = 0; next_shown(original, a, both) && next_shown(rewrite, b, both); ++a, ++b)
        if (original[a].back != rewrite[b].back || original[a].target != rewrite[b].target) {
            record({original[a].back, original[a].target}, wrong_order, rewrite[b].back, rewrite[b].target);
            break;
        }
    std::map<Site, std::size_t> next;
    for (const auto& call : original) {
        const auto key = std::make_pair(call.back, call.target);
        if (!call.after_bl) continue;
        const auto found = sites.find(key);
        if (found == sites.end()) continue;
        auto& k = next[key];
        if (k >= found->second.size()) continue;
        auto other = *found->second[k++];
        if (options.corrupt_trace && !traced_pairs) other.gprs[0] ^= 1;
        if (options.corrupt_trace && !spatial_corrupted && call.target == 0x10289560) {
            other.arguments[0] ^= 1;
            other.gprs[30 - 13] ^= 1;
            other.gprs[31 - 13] ^= 1;
            spatial_corrupted = true;
        }
        const auto mask = argument_mask(call.back, call.target);
        if (options.corrupt_trace && !refill_corrupted && key == Site{refill_return, rand_entry}) {
            for (unsigned reg = 28; reg <= 30; ++reg) other.gprs[reg - 13] ^= 1;
            refill_corrupted = true;
        }
        if (options.corrupt_trace && !work_corrupted && (mask & work_argument)) {
            other.arguments[2] ^= 1;
            other.f1 ^= 1;
            work_corrupted = true;
        }
        if (options.corrupt_trace && !lineup_corrupted && (mask & tenth_argument)) {
            other.arguments[2] ^= 1;
            other.arguments[3] ^= 1;
            other.ninth ^= 1;
            other.tenth ^= 1;
            lineup_corrupted = true;
        }
        if (options.corrupt_trace && !queue_corrupted && key == Site{0x101d2c90, 0x101fef60}) {
            other.arguments[0] ^= 1;
            other.arguments[1] ^= 1;
            queue_corrupted = true;
        }
        if (options.corrupt_trace && !penalty_corrupted && call.target == 0x10221e00 && (mask & ninth_argument)) {
            other.arguments.back() ^= 1;
            other.ninth ^= 1;
            penalty_corrupted = true;
        }
        ++traced_pairs; ++traced_sites[key];
        compared_arguments += std::popcount(mask);
        for (unsigned n = 0; n < 8; ++n) {
            if ((mask & (1u << n)) && call.arguments[n] != other.arguments[n]) record(key, 3 + n, call.arguments[n], other.arguments[n]);
        }
        if ((mask & work_argument) && call.f1 != other.f1) record(key, 101, call.f1, other.f1);
        if ((mask & ninth_argument) && call.ninth != other.ninth) record(key, wrong_ninth, call.ninth, other.ninth);
        if ((mask & tenth_argument) && call.tenth != other.tenth) record(key, wrong_tenth, call.tenth, other.tenth);
        for (unsigned n = 0; n < 19; ++n) if (call.gprs[n] != other.gprs[n]) {
            if (spatial_local(call, 13 + n) || tendency_local(entry, call, 13 + n)) { ++local_differences; continue; }
            auto& finding = trace_findings[{call.back, call.target, 13 + n}];
            if (!finding.count++) { finding.original = call.gprs[n]; finding.rewrite = other.gprs[n]; }
        }
        for (unsigned n = 0; n < 18; ++n) if (call.fprs[n] != other.fprs[n]) {
            if (spatial_local(call, 114 + n) || tendency_local(entry, call, 114 + n)) { ++local_differences; continue; }
            auto& finding = trace_findings[{call.back, call.target, 100 + 14 + n}];
            if (!finding.count++) { finding.original = call.fprs[n]; finding.rewrite = other.fprs[n]; }
        }
    }
}
void print_trace_findings() {
    std::cout << "call_trace_pairs=" << traced_pairs << " sites=" << traced_sites.size() << " findings=" << trace_findings.size()
              << " checked_arguments=" << compared_arguments << " native_local_differences=" << local_differences << '\n';
    for (const auto& [key, finding] : trace_findings) {
        const auto& [back, target, reg] = key;
        if (reg >= wrong_return) {
            std::cout << "call " << hex_address(back - 4) << " -> " << hex_address(target)
                      << (reg == wrong_return ? " returns where no bl of the original does" : reg == wrong_count ? " count" :
                          reg == wrong_ninth ? " ninth argument" : reg == wrong_tenth ? " tenth argument" : " out of order")
                      << " x" << finding.count << " original " << std::hex << finding.original << " rewrite " << finding.rewrite << std::dec << '\n';
            continue;
        }
        std::cout << "call " << hex_address(back - 4) << " -> " << hex_address(target) << (reg >= 100 ? " f" : " r") << (reg >= 100 ? reg - 100 : reg)
                  << " x" << finding.count << " original " << std::hex << finding.original << " rewrite " << finding.rewrite << std::dec << '\n';
    }
}

void report_difference(std::uint32_t entry, std::string_view kind, const std::vector<std::string>& lines, std::string_view detail = {}) {
    std::cerr << kind << " difference at " << hex_address(entry);
    if (!detail.empty()) std::cerr << " (" << detail << ")";
    std::cerr << ":\n";
    for (const auto& line : lines) std::cerr << "  " << line << '\n';
    throw std::runtime_error("MATCH_ENG.CPP routine differs from the original");
}

// Repeats the call now due with changed inputs; undoes them afterwards.
void mutate_call(State& s, std::uint32_t entry, unsigned results, std::mt19937& random) {
    if (!options.mutate) return;
    auto reads = reads_of(s, entry);
    std::vector<Read> candidates;
    for (const auto& read : reads) {
        if (read.address < 0x108b3a90 || !mapped(s, read.address)) continue;  // immutable code-segment constants
        if (read.size != 1 && read.size != 2 && read.size != 4 && read.size != 8) continue;
        if (read.size == 4) {
            const auto value = std::uint32_t(s.memory.read<4>(read.address));
            if (value >= 0x10000000 && mapped(s, value)) continue;  // a pointer: invalid ones prove nothing
        }
        candidates.push_back(read);
    }
    if (candidates.empty()) return;
    auto& tally = mutated_tally[entry];
    const auto saved_observer = s.memory.observer;
    s.memory.observer = nullptr;
    for (unsigned variant = 0; variant < options.mutate; ++variant) {
        std::vector<std::pair<Read, std::uint64_t>> undo;
        std::ostringstream detail;
        for (unsigned n = 0, count = 1 + random() % 3; n < count; ++n) {
            const auto read = candidates[random() % candidates.size()];
            const auto load = [&]() -> std::uint64_t {
                switch (read.size) { case 1: return s.memory.read<1>(read.address); case 2: return s.memory.read<2>(read.address);
                                     case 4: return s.memory.read<4>(read.address); default: return s.memory.read<8>(read.address); }
            };
            const auto store = [&](std::uint64_t value) {
                switch (read.size) { case 1: s.memory.write<1>(read.address, value & 0xff); break; case 2: s.memory.write<2>(read.address, value & 0xffff); break;
                                     case 4: s.memory.write<4>(read.address, std::uint32_t(value)); break; default: s.memory.write<8>(read.address, value); }
            };
            const auto before = load();
            undo.emplace_back(read, before);
            const auto value = replacement(read, before, random);
            store(value);
            detail << hex_address(read.address) << ":" << read.size << "=" << std::hex << value << std::dec << " ";
        }
        const auto outcome = compare_call(s, entry, results, options.strict);
        for (auto item = undo.rbegin(); item != undo.rend(); ++item) {
            const auto& [read, value] = *item;
            switch (read.size) { case 1: s.memory.write<1>(read.address, value & 0xff); break; case 2: s.memory.write<2>(read.address, value & 0xffff); break;
                                 case 4: s.memory.write<4>(read.address, std::uint32_t(value)); break; default: s.memory.write<8>(read.address, value); }
        }
        ++tally.calls;
        tally.returned += outcome.returned; tally.faulted += !outcome.fault.empty(); tally.timed_out += outcome.timed_out;
        if (!outcome.differences.empty()) {
            s.memory.observer = saved_observer;
            report_difference(entry, "Mutated", outcome.differences, detail.str());
        }
    }
    s.memory.observer = saved_observer;
}

std::mt19937 live_random;
void observe_call(State& s, std::uint32_t entry, unsigned results) {
    const auto call = ++observed_calls[entry];
    if (call > options.mutated_calls) return;
    const auto pc = s.pc;
    s.pc = entry;
    if (options.call_trace) compare_traces(s, entry);
    mutate_call(s, entry, results, live_random);
    s.pc = pc;
}

int production_proof(State& s) {
    const auto entries = match_eng_production_entries();
    if (entries.size() != 235) throw std::runtime_error("Missing MATCH_ENG entries");
    Scenario scenario{s, match_address};
    std::vector<Case> cases;
    for (const auto& [name, list] : blocks())
        if (options.block.empty() || name == options.block) list(scenario, cases);
    return cm::checks::check_routes(s, match_eng_declining, entries, options.only, cases);
}

void advance(State& s, unsigned count) {
    guest::Cpu c(s);
    const auto stack = c.sp();
    s.budget = UINT64_MAX;
    for (unsigned tick = 0; tick < count; ++tick) {
        c.set(3, match_address); c.set(4, 1); c.set_lr(return_sentinel);
        s.pc = 0x101d3f60;
        run_until(s, return_sentinel);
        if (s.pc != return_sentinel || c.sp() != stack) throw std::runtime_error("A match advance did not return");
        if (c.r(3) != 1 && c.r(3) != 4) { std::cout << "match ended at advance " << tick << " (r3 " << c.r(3) << ")\n"; break; }
    }
}

unsigned results_of(std::uint32_t) { return RoutineChecker::result_r3 | RoutineChecker::result_f1; }

void run_cases(State& s, std::mt19937& random) {
    Scenario scenario{s, match_address};
    std::vector<Case> cases;
    for (const auto& [name, list] : blocks())
        if (options.block.empty() || name == options.block) list(scenario, cases);
    guest::Cpu c(s);
    const auto saved = s.registers;
    const auto saved_observer = s.memory.observer;
    for (const auto& item : cases) {
        if (!options.only.empty() && !options.only.count(item.entry)) continue;
        if (item.run_lineup && !options.world) continue;
        s.registers = saved;
        for (const auto& [n, value] : item.registers) c.set(n, value);
        if (item.f1) c.set_f(1, *item.f1);
        c.set_lr(return_sentinel);
        s.pc = item.entry;
        std::vector<std::pair<Write, std::uint32_t>> undo;
        s.memory.observer = nullptr;
        for (const auto& write : item.memory) {
            const auto before = write.size == 1 ? s.memory.read<1>(write.address) : write.size == 2 ? s.memory.read<2>(write.address) : s.memory.read<4>(write.address);
            undo.emplace_back(write, std::uint32_t(before));
            if (write.size == 1) s.memory.write<1>(write.address, write.value & 0xff);
            else if (write.size == 2) s.memory.write<2>(write.address, write.value & 0xffff);
            else s.memory.write<4>(write.address, write.value);
        }
        s.memory.observer = saved_observer;
        current_label = item.label;
        active_case = &item;
        case_change = item.on_read ? &*item.on_read : nullptr;
        const auto outcome = compare_call(s, item.entry, results_of(item.entry), options.strict);
        case_change = nullptr;
        auto& tally = case_tally[item.entry];
        ++tally.calls; tally.returned += outcome.returned; tally.faulted += !outcome.fault.empty(); tally.timed_out += outcome.timed_out;
        if (!outcome.differences.empty()) report_difference(item.entry, "Case", outcome.differences, item.label);
        const auto expected = item.unmapped ? item.unmapped : outcome.returned ? std::nullopt : item.unmapped_if_selected;
        if (expected) {
            if (outcome.fault != "Unmapped data access at " + hex_address(*expected))
                throw std::runtime_error("Expected unmapped access at " + hex_address(*expected) + " (" + item.label + ")");
            if (options.corrupt) {
                const auto changed = compare_call(s, item.entry, results_of(item.entry), options.strict, true);
                const auto& lines = changed.differences;
                if (lines.size() != 3 || lines[0] != "the original stopped: " + outcome.fault ||
                    lines[1] != "the rewrite stopped: " + outcome.fault || !lines[2].starts_with("byte "))
                    throw std::runtime_error("Did not detect a changed byte alongside the expected fault");
                std::cout << "Detected deliberate memory corruption at the guest fault: " << lines[2] << '\n';
            }
        } else if (!outcome.returned && (options.world || outcome.timed_out))
            throw std::runtime_error("Incomplete MATCH_ENG case at " + hex_address(item.entry) + " (" + item.label + ")");
        if (options.world && options.call_trace && item.check_accesses) {
            if (!outcome.returned || !item.answers.empty() || item.on_read)
                throw std::runtime_error("Ordered access checks require a returning case without scripted answers");
            accesses.check(s, item.entry, bounded_original, bounded_rewrite, options.corrupt_trace, flush_child);
        }
        // One routine can have thousands of cases; a few of them seed its mutations.
        if (outcome.returned && !item.on_read && (tally.calls <= options.mutated_calls * 8 || tally.calls % 64 == 0)) {
            if (options.call_trace) compare_traces(s, item.entry);
            mutate_call(s, item.entry, results_of(item.entry), random);
        }
        s.memory.observer = nullptr;
        for (auto w = undo.rbegin(); w != undo.rend(); ++w) {
            if (w->first.size == 1) s.memory.write<1>(w->first.address, w->second & 0xff);
            else if (w->first.size == 2) s.memory.write<2>(w->first.address, w->second & 0xffff);
            else s.memory.write<4>(w->first.address, w->second);
        }
        s.memory.observer = saved_observer;
        active_case = nullptr;
    }
    s.registers = saved;
}

// Whether every routine in production returned from a comparison. A routine no case
// and no live call reached has no evidence, however clean the rest of the run is.
bool summary(const RoutineChecker* checker) {
    std::uint64_t live = 0, listed = 0, returned = 0, faulted = 0, timed = 0, cases = 0, case_faults = 0;
    std::set<std::uint32_t> reached;
    // The other modules' routines are checked on the way too; only this one's count.
    if (checker) for (const auto& [entry, totals] : checker->totals()) if (match_eng_lists(entry)) { live += totals.checked; if (totals.checked) reached.insert(entry); }
    for (const auto& [entry, tally] : mutated_tally) { returned += tally.returned; faulted += tally.faulted; timed += tally.timed_out; if (tally.returned) reached.insert(entry); }
    for (const auto& [entry, tally] : case_tally) { cases += tally.returned; case_faults += tally.faulted; if (tally.returned) reached.insert(entry); }
    listed = reached.size();
    std::cout << "live_comparisons=" << live << " case_returned=" << cases << " case_faults=" << case_faults
              << " mutated_returned=" << returned << " mutated_faults=" << faulted << " mutated_timeouts=" << timed
              << " entries_compared=" << listed << '\n';
    if (accesses.cases)
        std::cout << "access_cases=" << accesses.cases << " ordered_reads=" << accesses.loads
                  << " production_stores=" << accesses.stores << '\n';
    if (const char* file = std::getenv("CM_MATCH_ENG_REPORT")) {
        std::ofstream out(file);
        if (checker) for (const auto& [entry, totals] : checker->totals()) if (match_eng_lists(entry))
            out << "live " << hex_address(entry) << " calls=" << totals.calls << " checked=" << totals.checked << '\n';
        for (const auto& [entry, tally] : case_tally) out << "case " << hex_address(entry) << " returned=" << tally.returned << " faulted=" << tally.faulted << " timeout=" << tally.timed_out << '\n';
        for (const auto& [entry, tally] : mutated_tally) out << "mutated " << hex_address(entry) << " returned=" << tally.returned << " faulted=" << tally.faulted << " timeout=" << tally.timed_out << '\n';
    }
    bool complete = listed != 0 && timed == 0;
    const auto required = options.require_all ? match_eng_production_entries()
                                             : std::vector<std::uint32_t>(options.only.begin(), options.only.end());
    for (const auto entry : required)
        if (!reached.count(entry)) { std::cerr << "No comparison reached " << hex_address(entry) << '\n'; complete = false; }
    return complete;
}
}

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: cm-match-eng-checks (MATCH_DIR | --world PLAY_SNAPSHOT) [--block NAME] [--advances N] [--all N] [--every N] [--mutate K] [--mutated-calls N] [--states N] [--seed N] [--only 0x..,0x..] [--corrupt] [--no-live] [--no-cases] [--strict] [--require-all] [--show-faults] [--call-trace] [--corrupt-trace] [--production]\n"; return 2; }
    try {
        options.world = std::string_view(argv[1]) == "--world";
        if (options.world) {
            if (argc < 3) throw std::runtime_error("Missing play snapshot");
            options.live = false;
            options.states = 1;
        }
        options.input = argv[options.world ? 2 : 1];
        for (int n = options.world ? 3 : 2; n < argc; ++n) {
            const std::string_view option(argv[n]);
            const auto value = [&] { if (n + 1 >= argc) throw std::runtime_error("missing value"); return std::string(argv[++n]); };
            if (option == "--block") options.block = value();
            else if (option == "--advances") options.advances = unsigned(std::stoul(value()));
            else if (option == "--all") options.all = unsigned(std::stoul(value()));
            else if (option == "--every") options.every = unsigned(std::stoul(value()));
            else if (option == "--mutate") options.mutate = unsigned(std::stoul(value()));
            else if (option == "--mutated-calls") options.mutated_calls = unsigned(std::stoul(value()));
            else if (option == "--states") options.states = unsigned(std::stoul(value()));
            else if (option == "--seed") options.seed = std::uint32_t(std::stoul(value()));
            else if (option == "--only") cm::checks::select_entries(options.only, value(), "MATCH_ENG", match_eng_lists);
            else if (option == "--corrupt") options.corrupt = true;
            else if (option == "--no-live") options.live = false;
            else if (option == "--no-cases") options.cases = false;
            else if (option == "--strict") options.strict = true;
            else if (option == "--require-all") options.require_all = true;
            else if (option == "--show-faults") options.show_faults = true;
            else if (option == "--call-trace") options.call_trace = true;
            else if (option == "--corrupt-trace") options.call_trace = options.corrupt_trace = true;
            else if (option == "--production") options.production = true;
            else throw std::runtime_error("Unknown option " + std::string(option));
        }
        if (options.require_all && (!options.block.empty() || !options.only.empty()))
            throw std::runtime_error("--require-all cannot be filtered");
        if (options.corrupt && options.corrupt_trace)
            throw std::runtime_error("Run the result and trace controls separately");
        if (!options.block.empty() && std::ranges::none_of(blocks(), [](const auto& pair) { return pair.first == options.block; }))
            throw std::runtime_error("Unknown MATCH_ENG block: " + options.block);
        if (options.production && (options.corrupt || options.call_trace))
            throw std::runtime_error("Production checks select entries with --only and run without trace or corruption");
        auto state = std::make_unique<State>();
        if (options.world) {
            // The world snapshot is mid-call. Run directed cases at that
            // exact state without attempting to resume or advance the match.
            if (options.states != 1 || (options.only.empty() && !options.require_all) || (!options.production && !options.cases))
                throw std::runtime_error("A play snapshot needs --only or --require-all and a single state with cases or --production");
            load_match_snapshot(*state, options.input);
            if (state->pc != 0x1021b860) throw std::runtime_error("Expected the referee decision play snapshot");
            guest::Cpu c(*state);
            match_address = c.u32(c.r(3));
            if (!match_address || c.r(3) != match_address + 0xe030 || c.u32(c.r(4) + 0x1a4) != match_address)
                throw std::runtime_error("Actor and referee disagree on the match");
        } else {
            std::ifstream(options.input / "match.txt") >> match_address;
            if (!match_address) throw std::runtime_error("Missing original match identity");
            load_match_snapshot(*state, options.input / "initial.snapshot");
        }
        if (state->memory.read<4>(match_address + 0x311c + 0x1a4) != match_address)
            throw std::runtime_error("Captured match lacks its actual player records");
        state->code_fragment_observer = &inputs;
        set_match_turbo_enabled(false);
        routine_child_exit = flush_child;
        // The assertion's error dialog needs Toolbox imports a match snapshot has no
        // host for. Both sides answer it here, so what follows the assert is compared
        // instead of stopping at the first dialog import.
        scripted_services = [](State& target) {
            // exit(): nothing follows it in the game, so a run ends here and what it
            // wrote up to this call is compared.
            // Named: these only see dispatches, so production pages have nothing to isolate.
            constexpr std::uint32_t exit_entry = 0x1076f7d0, dialog_entry = 0x10769b60;
            if (target.pc == exit_entry) throw ApplicationExit{};
            // A match snapshot has no discipline manager (null global): setting up a
            // fixture asks it about suspensions. No ban on either side, so the setup goes on.
            constexpr std::uint32_t suspension_entry = 0x100e7920;
            if (target.pc == suspension_entry && target.r<4>(guest::reg::gpr(3)) == 0) {
                guest::Cpu(target).set(3, 0);
                target.pc = target.r<4>(4128);
                return true;
            }
            // A standalone match lacks transfers, loans and finances. Only
            // the selected world cases run the actual lineup on both sides.
            constexpr std::uint32_t choose_lineup_entry = 0x102065f0;
            if (active_case) for (const auto& [entry, answer] : active_case->answers) if (target.pc == entry) {
                guest::Cpu(target).set(3, answer);
                target.pc = target.r<4>(4128);
                return true;
            }
            if (target.pc == choose_lineup_entry && !(active_case && active_case->run_lineup)) guest::Cpu(target).set(3, 11);
            else if (target.pc != dialog_entry) return false;
            target.pc = target.r<4>(4128);
            return true;
        };
        dispatch_probe = scripted_services;
        live_random.seed(options.seed);
        std::mt19937 random(options.seed + 1);
        auto& s = *state;
        // Other modules' routines run as their originals on both sides: left out, their hooks
        // decline and calls reach the dispatcher, where exit() and a case's answers are given.
        if (options.production) return production_proof(s);
        const auto wanted = [](std::uint32_t entry) {
            // World cases invoke the requested root directly. Keep every
            // dependency on its original route on both sides so adding a
            // second case cannot change the first case's callee registers.
            if (options.world) return false;
            return match_eng_lists(entry) && (options.only.empty() || options.only.count(entry) != 0);
        };
        RoutineChecker checker(wanted, options.all, options.every);
        checker.corrupt_first = options.corrupt && options.live;
        checker.compare_f1 = true;
        checker.strict_volatile = options.strict;
        routine_checker = &checker;
        if (options.cases) {
            run_cases(s, random);
        }
        if (options.live) {
            match_eng_call_observer = observe_call;
            advance(s, options.advances);
            match_eng_call_observer = nullptr;
        } else if (options.cases) {
            for (unsigned n = 1; n < options.states; ++n) { routine_checker = nullptr; advance(s, 150); routine_checker = &checker; run_cases(s, random); }
        }
        const bool complete = summary(&checker);
        if (options.call_trace) print_trace_findings();
        if (options.corrupt_trace) {
            std::set<unsigned> kinds;
            for (const auto& [key, finding] : trace_findings) kinds.insert(std::get<2>(key));
            const bool spatial = spatial_corrupted && kinds.contains(3) && kinds.contains(30) && kinds.contains(31);
            const bool setup = lineup_corrupted && queue_corrupted &&
                trace_findings.contains({0x101d2c90, 0x101fef60, 3}) && trace_findings.contains({0x101d2c90, 0x101fef60, 4}) &&
                kinds.contains(5) && kinds.contains(6) && kinds.contains(wrong_ninth) && kinds.contains(wrong_tenth);
            const bool penalty = penalty_corrupted && kinds.contains(10) && kinds.contains(wrong_ninth);
            const bool refill = refill_corrupted && trace_findings.contains({refill_return, rand_entry, 28}) &&
                                trace_findings.contains({refill_return, rand_entry, 29}) &&
                                trace_findings.contains({refill_return, rand_entry, 30});
            const bool work = work_corrupted && kinds.contains(5) && kinds.contains(101) && refill &&
                              accesses.reordered && accesses.changed;
            return complete && !checker.differences() && trace_corrupted && kinds.contains(wrong_return) &&
                   kinds.contains(wrong_count) && kinds.contains(wrong_order) && kinds.contains(13) &&
                   (!options.world || (options.block == "setup" ? setup : spatial)) && (!options.only.contains(0x101f5110) || penalty) &&
                   (!options.only.contains(0x101df110) || work) ? 0 : 1;
        }
        if (options.corrupt && !result_control_checked) { std::cerr << "The negative control found no difference\n"; return 1; }
        return checker.differences() || !complete || !trace_findings.empty() ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        const std::string_view message(error.what());
        return options.corrupt && options.live && message.starts_with("Routine ") && message.ends_with(" differs from the original") ? 0 : 2;
    }
}
