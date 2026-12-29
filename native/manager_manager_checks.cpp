// Original-versus-C++ checks of MANAGER_MANAGER.CPP from real states. See
// manager_manager_checks.hpp. Four kinds of evidence, reported separately:
//   cases    the listed calls from the blocks' case lists, on a real career (--world)
//            and on a real match at several states (--match);
//   live     every listed routine's real calls during a bounded match interval
//            (the first --all calls of each and then every --every-th);
//   mutated  a call repeated with changed input values the original really read,
//            so branches the state did not take run on both sides;
//   nested   the module's routines a case or a live call reaches, checked on the way.
// Real world calls also come from the capture replays (cm-world-replay --check-routines).
// A mutated call in which both sides fault alike is counted apart, never as a pass.
// --corrupt is the negative control: a check must then fail.
#include "manager_manager_checks.hpp"
#include "check_shards.hpp"
#include "application_exit.hpp"
#include "code_fragment_adapter.hpp"
#include "guest_abi.hpp"
#include "manager_manager_adapter.hpp"
#include "match_replay.hpp"
#include "match_turbo.hpp"
#include "routine_check.hpp"
#include "guest_context_transfer.hpp"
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

#if defined(CM_MANAGER_MANAGER_COVERAGE)
extern "C" int __llvm_profile_write_file(void);
extern "C" void __llvm_profile_set_filename(const char*);
#endif

using namespace cm::aot;
using namespace cm::aot::manager_manager_checks;

namespace cm::aot::manager_manager_checks {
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
    std::filesystem::path world, match;
    unsigned advances = 600, all = 40, every = 400, mutate = 0, mutated_calls = 4, states = 3;
    std::uint32_t seed = 1;
    std::set<std::uint32_t> only;
    bool corrupt = false, null_page = false, live = true, cases = true, strict = false, require_all = false, show_faults = false, call_trace = false, corrupt_trace = false, production = false;
    check_shards::Options shards;  // --shard i/N, --reached FILE, --require-reached DIR (check_shards.hpp)
} options;

struct Tally { std::uint64_t returned = 0, faulted = 0, timed_out = 0, calls = 0; };
std::map<std::uint32_t, Tally> case_tally, mutated_tally;
std::map<std::uint32_t, std::uint64_t> observed_calls;
std::uint32_t match_address = 0;
bool in_match_state = false;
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
#if defined(CM_MANAGER_MANAGER_COVERAGE)
    __llvm_profile_write_file();
#endif
}
// Mutated inputs can loop for a very long time on both sides.
void bounded_original(State& s, std::uint32_t entry) { alarm(60); s.budget = s.executed + 4'000'000'000ULL; manager_manager_run_original(s, entry); }
void bounded_rewrite(State& s, std::uint32_t entry) {
    alarm(60);
    s.budget = s.executed + 4'000'000'000ULL;
    manager_manager_run_rewrite(s, entry);
    if (options.corrupt) {
        guest::Cpu c(s);
        c.set(3, c.r(3) ^ 1);
        // A review has no r3 result even under the full register contract.
        // Flip an observed byte for every routine that leaves r3 unspecified.
        if (manager_manager_native(entry) || !(manager_manager_results(entry) & RoutineChecker::result_r3))
            s.memory.write<1>(scratch_base, std::uint8_t(s.memory.read<1>(scratch_base) ^ 1));
    }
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

const std::vector<std::pair<std::uint32_t, std::uint32_t>>* case_answers = nullptr;

std::array<std::pair<std::uint32_t, std::uint32_t>, 24> recent_dispatches;
unsigned dispatches_seen = 0;

// Directed observations must reach the same stop as the preceding
// comparison. Otherwise a short call trace could hide a missing call.
void observe_run(State& s, std::uint32_t entry, RoutineRunner runner) {
    const auto& expected = routine_check_stop_message[runner == bounded_original ? 0 : 1];
    try { runner(s, entry); }
    catch (const GuestContextTransfer&) {}
    catch (const ApplicationExit&) {}
    catch (const std::runtime_error& error) {
        if (options.show_faults) {
            std::cerr << "fault path of " << hex_address(entry) << " (pc " << hex_address(s.pc) << "): " << error.what() << '\n';
            const auto count = std::min(dispatches_seen, unsigned(recent_dispatches.size()));
            for (unsigned n = dispatches_seen - count; n < dispatches_seen; ++n) {
                const auto& [target, back] = recent_dispatches[n % recent_dispatches.size()];
                std::cerr << "  " << hex_address(target) << " lr " << hex_address(back) << '\n';
            }
        }
        if (!case_answers || expected.empty() || expected != error.what()) throw;
        return;
    }
    if (case_answers && !expected.empty()) throw std::runtime_error("Missing directed stop: " + expected);
}

// What the original reads on this call, from a child running it.
std::vector<Read> reads_of(State& s, std::uint32_t entry) {
    return cm::checks::collect_observations<Read>("original read set " + hex_address(entry), [&](auto send) {
        ReadTrace trace;
        auto silent = routed_like_compared_runs();
        routine_checker = &silent;
        const auto previous = s.memory.date_observer;
        s.memory.date_observer = &trace;
        observe_run(s, entry, bounded_original);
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

std::string current_label;
const std::vector<Case::Poke>* case_pokes = nullptr;
void store(State& s, const Write& write, std::uint32_t value) {
    if (write.size == 1) s.memory.write<1>(write.address, value & 0xff);
    else if (write.size == 2) s.memory.write<2>(write.address, value & 0xffff);
    else s.memory.write<4>(write.address, value);
}
// 0x101aaa90's offer record, as it starts (manager_manager_record_probe): the bytes it copies to the heap without
// writing on some paths (the score word on the club-slot path, B15, and the padding between fields) are what earlier
// callees left on the stack, and native-first callees leave other bytes there. Both sides get the same bytes, which
// change from one comparison to the next (chosen here, before the fork); everything the routine writes or decides
// after them stays compared.
std::uint8_t record_fill = 0;
void fill_offer_record(State& s) {
    const auto sp = guest::Cpu(s).sp();
    for (std::uint32_t at = 0; at < 0x28; ++at) s.memory.write<1>(sp - 0x90 + at, std::uint8_t(record_fill + at * 37));
}
// Used only by the second, deliberately corrupted fork of a fault case.
std::uint32_t fault_byte;
void corrupt_before_stop(State& s, std::uint32_t entry) {
    try { bounded_rewrite(s, entry); }
    catch (const std::runtime_error&) {
        s.memory.write<1>(fault_byte, s.memory.read<1>(fault_byte) ^ 1);
        throw;
    }
}
struct Comparison { bool returned = false, faulted = false, timed_out = false; std::vector<std::string> differences; };
Comparison compare_call(State& s, std::uint32_t entry, unsigned results, bool strict = false,
                        RoutineRunner rewrite = bounded_rewrite) {
    Comparison outcome;
    // A repeated corruption control must start with the same offer bytes.
    if (rewrite == bounded_rewrite) record_fill = std::uint8_t(record_fill * 5 + 17);
    const auto stop_rewrite = "the rewrite stopped: ", stop_original = "the original stopped: ";
    std::vector<std::string> found;
    routine_check_native_contract = manager_manager_native(entry);
    routine_check_dead_stack_free = manager_manager_dead_stack_free(entry);
    routine_check_dead_stack_depth = manager_manager_dead_stack_depth(entry);
    routine_check_volatile_mask = manager_manager_volatile_mask(entry);
    routine_check_native_callees = true;  // the full-image routines call native-first ones (routine_check.hpp)
    try {
        found = compare_routine_call(s, entry, bounded_original, rewrite, results, false, strict);
    } catch (const std::runtime_error& error) {
        if (std::string_view(error.what()).starts_with("Routine check child ended")) { outcome.timed_out = true; return outcome; }
        throw;
    }
    std::string rewrite_stop, original_stop;
    for (const auto& line : found) {
        if (line.starts_with(stop_rewrite)) rewrite_stop = line.substr(std::string_view(stop_rewrite).size());
        if (line.starts_with(stop_original)) original_stop = line.substr(std::string_view(stop_original).size());
    }
    // Only generated instructions consume this budget. Even two matching
    // budget stops are incomplete comparisons, never matching guest faults.
    constexpr std::string_view exhausted = "Native instruction budget exhausted";
    if (original_stop.starts_with(exhausted) || rewrite_stop.starts_with(exhausted)) {
        outcome.timed_out = true;
        return outcome;
    }
    // A matching stop does not cancel earlier memory or import differences.
    if (found.size() == 2 && !rewrite_stop.empty() && rewrite_stop == original_stop) {
        outcome.faulted = true;
        if (options.show_faults) std::cerr << "both faulted at " << hex_address(entry) << " [" << current_label << "]: " << rewrite_stop << '\n';
    }
    else if (found.empty()) outcome.returned = true;
    else outcome.differences = std::move(found);
    return outcome;
}

// --call-trace: what the end state can't show. A callee saves r13-r31 and f14-f31 into the
// stack image, so they must match at every call, also where no callee on this path saved them.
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
    std::array<std::uint32_t, 8> arguments;  // r3-r10
};
// --argument-masks FILE (tools/call_arguments.py): which of r3-r10 each target reads. Those are
// compared at each call too: a callee a case answers shows nothing else of what it was given.
std::map<std::uint32_t, unsigned> argument_masks;
// A run records at most this many calls; past it a side's counts and order are unknown.
constexpr std::size_t trace_limit = 2'000'000;
std::vector<TracedCall>* traced_calls = nullptr;
bool (*scripted_services)(State&) = nullptr;
bool trace_probe(State& s) {
    const auto back = std::uint32_t(s.r<4>(4128));
    if (options.show_faults) recent_dispatches[dispatches_seen++ % recent_dispatches.size()] = {s.pc, back};
    if (back > module_start && back <= module_end) {
        if (traced_calls->size() == trace_limit) throw std::runtime_error("Incomplete call trace");
        const auto word = std::uint32_t(s.memory.read<4>(back - 4));
        const auto offset = std::int32_t(word << 6) >> 6 & ~3;
        TracedCall call{back, s.pc, (word & 0xfc000003) == 0x48000001 && back - 4 + std::uint32_t(offset) == s.pc, {}, {}, {}};
        for (unsigned n = 13; n < 32; ++n) call.gprs[n - 13] = std::uint32_t(s.r<4>(guest::reg::gpr(n)));
        for (unsigned n = 14; n < 32; ++n) call.fprs[n - 14] = s.r<8>(guest::reg::fpr(n));
        for (unsigned n = 3; n <= 10; ++n) call.arguments[n - 3] = std::uint32_t(s.r<4>(guest::reg::gpr(n)));
        traced_calls->push_back(call);
    }
    return scripted_services(s);
}
std::vector<TracedCall> trace_run(State& s, std::uint32_t entry, RoutineRunner runner) {
    const auto label = (runner == bounded_original ? "original trace " : "rewrite trace ") + hex_address(entry);
    return cm::checks::collect_observations<TracedCall>(label, [&](auto send) {
        static std::vector<TracedCall> calls;
        traced_calls = &calls;
        auto silent = routed_like_compared_runs();
        routine_checker = &silent;
        manager_manager_call_observer = nullptr;
        dispatch_probe = trace_probe;
        observe_run(s, entry, runner);
        for (const auto& call : calls) send(call);
        flush_child();
    });
}
struct TraceFinding { std::uint64_t count = 0; std::uint64_t original = 0, rewrite = 0; };
// Argument findings accepted with evidence for native-first entries (manager_manager_trace_accepted.inc).
struct AcceptedFinding { std::uint32_t back, target; unsigned reg; const char* reason; };  // back: the bl's address
#define MANAGER_MANAGER_TRACE_ACCEPTED(back, target, reg, reason) AcceptedFinding{back, target, reg, reason},
constexpr AcceptedFinding accepted_findings[] = {
#include "manager_manager_trace_accepted.inc"
};
#undef MANAGER_MANAGER_TRACE_ACCEPTED
bool accepted_finding(std::uint32_t back, std::uint32_t target, unsigned reg) {
    return std::ranges::any_of(accepted_findings, [&](const AcceptedFinding& a) {
        return a.back == back - 4 && a.target == target && a.reg == reg;
    });
}
std::uint64_t accepted_seen = 0;
constexpr unsigned wrong_return = 200, wrong_count = 201, wrong_order = 202, poke_missed = 203;
bool trace_corrupted = false, arguments_corrupted = false;
std::map<std::tuple<std::uint32_t, std::uint32_t, unsigned>, TraceFinding> trace_findings;
std::uint64_t pokes_fired = 0, pokes_unfired = 0;
std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint64_t> traced_sites;
std::uint64_t traced_pairs = 0;
void compare_traces(State& s, std::uint32_t entry) {
    const auto original = trace_run(s, entry, bounded_original);
    auto rewrite = trace_run(s, entry, bounded_rewrite);
    using Site = std::pair<std::uint32_t, std::uint32_t>;
    std::map<Site, std::size_t> original_calls;
    for (const auto& call : original) ++original_calls[{call.back, call.target}];
    if (std::getenv("CM_MANAGER_MANAGER_DUMP_SITES")) {
        std::map<Site, std::size_t> rewrite_calls;
        for (const auto& call : rewrite) ++rewrite_calls[{call.back, call.target}];
        for (const auto& [site, n] : original_calls) std::cerr << "original " << hex_address(site.first) << " -> " << hex_address(site.second) << " x" << n << '\n';
        for (const auto& [site, n] : rewrite_calls) std::cerr << "rewrite " << hex_address(site.first) << " -> " << hex_address(site.second) << " x" << n << '\n';
    }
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
    // A case's poke must fire as often on each side: on one side only, the two bodies ran from
    // different states. One that fires on neither (the path ended before its call) is counted and
    // printed: that case passes without testing what its label says. Only the calls the routine
    // makes itself are traced, which is where a poke belongs.
    if (case_pokes) for (const auto& poke : *case_pokes) {
        // A poke on a routine under check writes nothing on either side (scripted_services), and the module's
        // own routines call each other directly, untraced: nothing to count.
        if (routine_checker && routine_checker->wants(poke.entry)) {
            if (poke.required_calls) throw std::runtime_error("Required poke targets a routine under check");
            continue;
        }
        // Calls the case's routine makes itself: the original's trace also holds its callees' calls (0x101b1620's
        // walk calls 0x10738e00 too), which the rewrite makes natively, untraced.
        const auto end = manager_manager_routine_end(entry);
        const auto fired = [&](const std::vector<TracedCall>& calls) {
            return std::uint64_t(std::ranges::count_if(calls, [&](const TracedCall& call) {
                return call.target == poke.entry && call.back > entry && call.back <= end;
            }));
        };
        const auto left = fired(original), right = fired(rewrite);
        if (left != right || (poke.required_calls && left != *poke.required_calls)) {
            std::cerr << "poke of " << hex_address(poke.entry) << " fired " << left << " and " << right << " times";
            if (poke.required_calls) std::cerr << ", expected " << *poke.required_calls;
            std::cerr << " [" << current_label << "]\n";
            record({0, poke.entry}, poke_missed, left, right);
        }
        else if (left == 0) ++pokes_unfired;
        else ++pokes_fired;
    }
    for (const auto& [site, calls] : sites) {
        const auto seen = original_calls.find(site);
        if (seen == original_calls.end()) {
            if (!calls.front()->after_bl && !accepted_finding(site.first, site.second, wrong_return)) record(site, wrong_return, 0, calls.size());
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
        // The control for the arguments: the first call to a target known to read r3.
        const auto read_by_target = argument_masks.find(call.target);
        if (options.corrupt_trace && !arguments_corrupted && read_by_target != argument_masks.end() && (read_by_target->second & 1)) {
            other.arguments[0] ^= 1;
            arguments_corrupted = true;
        }
        ++traced_pairs; ++traced_sites[key];
        if (read_by_target != argument_masks.end()) for (unsigned n = 0; n < 8; ++n)
            if ((read_by_target->second >> n & 1) && call.arguments[n] != other.arguments[n]) {
                // An accepted line says the callee doesn't read that register: true whoever calls it (a full-image
                // routine passes on what its native-first callees left).
                if (accepted_finding(call.back, call.target, 3 + n)) { ++accepted_seen; continue; }
                auto& finding = trace_findings[{call.back, call.target, 3 + n}];
                if (!finding.count++) { finding.original = call.arguments[n]; finding.rewrite = other.arguments[n]; }
            }
        // Club construction, loading and saving reach OS file calls that
        // expose their kept registers even on the native path.
        const bool club_file = (call.back > 0x10193630 && call.back < 0x10193a20) ||
                               (call.back > 0x10193b10 && call.back <= 0x10194da4);
        if (!club_file && (manager_manager_native(entry) || manager_manager_native_code(call.back - 4))) continue;
        for (unsigned n = 0; n < 19; ++n) if (call.gprs[n] != other.gprs[n]) {
            auto& finding = trace_findings[{call.back, call.target, 13 + n}];
            if (!finding.count++) { finding.original = call.gprs[n]; finding.rewrite = other.gprs[n]; }
        }
        for (unsigned n = 0; n < 18; ++n) if (call.fprs[n] != other.fprs[n]) {
            auto& finding = trace_findings[{call.back, call.target, 100 + 14 + n}];
            if (!finding.count++) { finding.original = call.fprs[n]; finding.rewrite = other.fprs[n]; }
        }
    }
}
void print_trace_findings() {
    std::cout << "call_trace_pairs=" << traced_pairs << " sites=" << traced_sites.size() << " findings=" << trace_findings.size()
              << " accepted_argument_differences=" << accepted_seen << '\n';
    if (pokes_fired || pokes_unfired)
        std::cout << "pokes_fired=" << pokes_fired << " pokes_unfired=" << pokes_unfired << " (unfired: the case's path ended before the poked call)\n";
    for (const auto& [key, finding] : trace_findings) {
        const auto& [back, target, reg] = key;
        if (reg >= wrong_return) {
            std::cout << "call " << hex_address(back - 4) << " -> " << hex_address(target)
                      << (reg == wrong_return ? " returns where no bl of the original does" : reg == wrong_count ? " count"
                          : reg == poke_missed ? " a case's poke did not fire alike on both sides: times fired" : " out of order")
                      << " x" << finding.count << " original " << std::hex << finding.original << " rewrite " << finding.rewrite << std::dec << '\n';
            continue;
        }
        std::cout << "call " << hex_address(back - 4) << " -> " << hex_address(target) << (reg >= 100 ? " f" : " r") << (reg >= 100 ? reg - 100 : reg)
                  << " x" << finding.count << " original " << std::hex << finding.original << " rewrite " << finding.rewrite << std::dec << '\n';
    }
}

// CM_MANAGER_MANAGER_KEEP_GOING=1: report every difference and fail at the end, instead of stopping at the first.
const bool keep_going = std::getenv("CM_MANAGER_MANAGER_KEEP_GOING") != nullptr;
unsigned kept_differences = 0;
void report_difference(std::uint32_t entry, std::string_view kind, const std::vector<std::string>& lines, std::string_view detail = {}) {
    std::cerr << kind << " difference at " << hex_address(entry);
    if (!current_label.empty()) std::cerr << " [" << current_label << "]";
    if (!detail.empty()) std::cerr << " (" << detail << ")";
    std::cerr << ":\n";
    for (const auto& line : lines) std::cerr << "  " << line << '\n';
    if (keep_going && !options.corrupt) { ++kept_differences; return; }
    throw std::runtime_error("MANAGER_MANAGER.CPP routine differs from the original");
}

// Repeats the call now due with changed inputs; undoes them afterwards.
void mutate_call(State& s, std::uint32_t entry, unsigned results, std::mt19937& random,
                 std::optional<Case::Table> table = {}) {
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
            auto value = replacement(read, before, random);
            if (table && read.address == table->count_cell && read.size == 4 &&
                std::int32_t(value) > std::int32_t(table->capacity))
                value = table->capacity;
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
        tally.returned += outcome.returned; tally.faulted += outcome.faulted; tally.timed_out += outcome.timed_out;
        if (outcome.timed_out)
            throw std::runtime_error("Incomplete mutated comparison at " + hex_address(entry) + " " + detail.str());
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

// A native-first routine leaves only the results its line declares; `tools/register_contract.py
// --after ENTRY` shows what its callers read. A routine written to the full image leaves f1 as the
// original does on every path, and r3 too unless its line declares no result: there r3 is what its
// last callee left, and once that callee is native-first it differs (the daily update 0x10196390
// ends with a call of 0x101c0fc0). r3 is never spilled as a leftover: every call sets it.
unsigned results_of(std::uint32_t entry) {
    const auto declared = manager_manager_results(entry);
    if (manager_manager_native(entry)) return declared;
    // A full-image routine's f1 is a leftover, compared where a caller reads it (manager_manager_after_reads.inc).
    const bool f1_read = manager_manager_volatile_mask(entry) >> 16 & 1;
    return (declared & RoutineChecker::result_r3) | (f1_read || (declared & RoutineChecker::result_f1) ? RoutineChecker::result_f1 : 0u);
}

// The rematch cases walk the offer list of the transfer-news object (TOC-0x79f0, +8) and borrow it as the queue at
// +4. The season-day career they were written on had 53 offers in it; ref-week and multi-week have none. On a career
// whose list is empty, 53 offers are filed through the game's own append (0x10738d10, the call 0x101aaa90 makes):
// odd clubs 1..105, so the first clubs alternate offered and not; the people, flags, scores and dates are chosen.
void prepare_offer_list(State& s) {
    Scenario sc{s, 0};
    const auto list = sc.r32(sc.global(-0x79f0) + 8);
    if (!list || std::int16_t(s.memory.read<2>(list)) != 0) return;
    guest::Cpu c(s);
    const auto saved = s.registers;
    const auto saved_observer = s.memory.observer;
    const auto saved_checker = routine_checker;
    routine_checker = nullptr;
    s.memory.observer = nullptr;
    const auto saved_budget = s.budget;
    s.budget = UINT64_MAX;
    constexpr std::uint32_t record = scratch_base + 0xf0000;
    const auto today = sc.toc(-0x7b80);
    for (unsigned k = 0; k < 53; ++k) {
        for (unsigned at = 0; at < 0x28; at += 4) s.memory.write<4>(record + at, 0);
        s.memory.write<1>(record + 0, k % 4 == 0);
        s.memory.write<1>(record + 1, k % 3 == 0);
        // The people are ids (a record's first word), 0xffffffff for none.
        s.memory.write<4>(record + 4, k % 5 == 0 ? sc.r32(sc.person(200 + k)) : 0xffffffffu);
        s.memory.write<4>(record + 8, sc.r32(sc.person(100 + k)));
        s.memory.write<4>(record + 0xc, k % 2 ? sc.r32(sc.person(300 + k)) : 0xffffffffu);
        s.memory.write<4>(record + 0x10, sc.r32(sc.club(2 * k + 1)));
        s.memory.write<4>(record + 0x14, 10 * k);
        for (unsigned at = 0; at < 8; at += 4) {
            s.memory.write<4>(record + 0x18 + at, sc.r32(today + at));
            s.memory.write<4>(record + 0x20 + at, sc.r32(today + at));
        }
        s.memory.write<2>(record + 0x20, (s.memory.read<2>(today) + 30 + k) % 365);
        c.set(2, 0x108bba90);
        c.set(3, list); c.set(4, record); c.set(5, 0x28);
        c.set_lr(return_sentinel);
        s.pc = 0x10738d10;
        run_until(s, return_sentinel);
        if (s.pc != return_sentinel) throw std::runtime_error("Filing the fixture's offers did not return");
    }
    s.budget = saved_budget;
    s.registers = saved;
    s.memory.observer = saved_observer;
    routine_checker = saved_checker;
    std::cerr << "fixture: 53 offers filed in the empty offer list (prepare_offer_list)\n";
}

int production_proof(State& s) {
    const auto entries = manager_manager_production_entries();
    if (entries.size() != module_routines) throw std::runtime_error("Missing MANAGER_MANAGER entries");
    manager_manager_record_probe = nullptr;
    prepare_offer_list(s);
    Scenario scenario{s, 0};
    // The first directed cases at these entries need scripted answers
    // or intentionally fault. Use a real buffer, an empty setup pass and
    // a matching primary contract instead. No dependency is intercepted.
    const auto object = scenario.global(-0x79f0);
    const auto person = scenario.person(0), club = scenario.club(0);
    const auto index = scenario.global(-0x7b9c) + scenario.r32(person) * 100;
    const auto contract = scenario.r32(scenario.global(-0x7b7c));
    std::vector<Case> cases{
        {.entry = 0x10194dc0, .registers = {{3, object}},
         .memory = {{4, scenario.toc(-0x7be4), 0}, {4, scenario.toc(-0x7b50), 0}}, .label = "empty setup"},
        {.entry = 0x1019c590, .registers = {{3, object}, {4, scratch_base}, {5, 0}, {6, 0}},
         .label = "text without club"},
        {.entry = 0x101a2480, .registers = {{3, object}, {4, person}, {5, club}},
         .memory = {{4, index, 0}, {4, contract + 4, scenario.r32(club)}, {1, contract + 0x38, 4}},
         .label = "primary contract"},
    };
    for (const auto& [name, list] : blocks()) list(scenario, cases);
    guest::Cpu(s).set(2, 0x108bba90);  // the game's TOC, as in run_cases
    return cm::checks::check_routes(s, manager_manager_declining, entries, options.only, cases);
}

unsigned case_round = 0;
void run_cases(State& s, std::uint32_t match) {
    const auto round = case_round++;
    if (!match) prepare_offer_list(s);
    Scenario scenario{s, match};
    std::vector<Case> cases;
    // While writing cases: CM_MANAGER_MANAGER_BLOCK=name runs one block of them, and
    // CM_MANAGER_MANAGER_LABEL=text keeps the cases whose label contains it. A filtered run says
    // so, and one that selects nothing is an error: it would read as a pass.
    const char* only_block = std::getenv("CM_MANAGER_MANAGER_BLOCK");
    const char* only_label = std::getenv("CM_MANAGER_MANAGER_LABEL");
    for (const auto& [name, list] : blocks())
        if (!only_block || std::string_view(only_block) == name) {
            try { list(scenario, cases); }
            catch (const std::exception& error) { throw std::runtime_error("Building the cases of block " + std::string(name) + ": " + error.what()); }
        }
    // A case's ordinal, its seed and whether it is traced and mutated depend on the case alone: a shard or a label
    // filter tests each of its cases exactly as the whole run does, and the shards together are the whole run.
    {
        std::map<std::uint32_t, unsigned> next;
        for (auto& item : cases) item.ordinal = next[item.entry]++;
    }
    if (only_label) std::erase_if(cases, [&](const Case& item) { return item.label.find(only_label) == std::string::npos; });
    if (options.shards.sharded()) std::erase_if(cases, [&](const Case& item) { return !options.shards.runs(check_shards::case_key(item.entry, item.ordinal)); });
    if (only_block || only_label) {
        std::cerr << "FILTERED RUN: " << cases.size() << " cases (CM_MANAGER_MANAGER_BLOCK/LABEL); not a full check\n";
        if (cases.empty()) throw std::runtime_error("The case filter selects no case");
    }
    guest::Cpu c(s);
    const auto saved = s.registers;
    const auto saved_observer = s.memory.observer;
    for (const auto& item : cases) {
        if (!options.only.empty() && !options.only.count(item.entry)) continue;
        s.registers = saved;
        // The callers' non-volatile registers, distinct and nonzero, as in a real call: a
        // rewrite that clobbers one before the original would shows at its first call or return.
        for (unsigned n = 13; n < 32; ++n) c.set(n, 0x5a000000u + n * 0x10101u);
        for (unsigned n = 14; n < 32; ++n) c.set_f(n, 1000.0 + n * 3.25);
        // Every caller in this module runs with the game's TOC in r2; a snapshot taken inside an import (ref-week)
        // holds another value there, and the original then faults at its first TOC load.
        c.set(2, 0x108bba90);
        for (const auto& [n, value] : item.registers) c.set(n, value);
        if (item.f1) c.set_f(1, *item.f1);
        c.set_lr(return_sentinel);
        s.pc = item.entry;
        std::vector<std::pair<Write, std::uint32_t>> undo;
        current_label = item.label;
        s.memory.observer = nullptr;
        for (const auto& write : item.memory) {
            const auto before = write.size == 1 ? s.memory.read<1>(write.address) : write.size == 2 ? s.memory.read<2>(write.address) : s.memory.read<4>(write.address);
            undo.emplace_back(write, std::uint32_t(before));
            try { store(s, write, write.value); }
            catch (const std::exception& error) { throw std::runtime_error("The case's own write to " + hex_address(write.address) + ": " + error.what()); }
        }
        s.memory.observer = saved_observer;
        case_answers = &item.answers;
        case_pokes = &item.pokes;
        auto random = check_shards::case_random(options.seed, item.entry, item.ordinal, round);
        record_fill = std::uint8_t(random());
        const auto outcome = compare_call(s, item.entry, results_of(item.entry), options.strict);
        auto& tally = case_tally[item.entry];
        ++tally.calls; tally.returned += outcome.returned; tally.faulted += outcome.faulted; tally.timed_out += outcome.timed_out;
        if (outcome.timed_out) throw std::runtime_error("Incomplete directed comparison at " + hex_address(item.entry));
        if (!outcome.differences.empty()) report_difference(item.entry, "Case", outcome.differences, item.label);
        if (item.fault_control && !options.null_page && options.only.empty()) {
            const auto stop = "Unmapped data access at " + hex_address(item.fault_control->address);
            if (!outcome.faulted || routine_check_stop_message[0] != stop)
                throw std::runtime_error("Missing expected guest fault: " + stop);
            fault_byte = item.fault_control->stored_byte;
            const auto changed = compare_call(s, item.entry, results_of(item.entry), options.strict, corrupt_before_stop);
            const auto& lines = changed.differences;
            if (lines.size() != 3 || lines[0] != "the original stopped: " + stop ||
                lines[1] != "the rewrite stopped: " + stop ||
                !lines[2].starts_with("byte " + hex_address(fault_byte).substr(2) + " original "))
                throw std::runtime_error("Fault comparison did not isolate the deliberately changed byte");
            std::cout << "Detected deliberate pre-fault corruption: " << lines[2] << '\n';
        }
        // Every case with a poke is traced: the trace is what shows that the poke fired.
        const bool sampled = item.ordinal < options.mutated_calls * 8 || item.ordinal % 64 == 63;
        if (options.call_trace && (sampled || !item.pokes.empty())) compare_traces(s, item.entry);
        // One routine can have thousands of cases; a few of them seed its mutations.
        if (sampled) mutate_call(s, item.entry, results_of(item.entry), random, item.table);
        s.memory.observer = nullptr;
        for (auto w = undo.rbegin(); w != undo.rend(); ++w) {
            store(s, w->first, w->second);
        }
        s.memory.observer = saved_observer;
        case_answers = nullptr;
        case_pokes = nullptr;
    }
    s.registers = saved;
}

// Whether every routine in production returned from a comparison. A routine no case
// and no live call reached has no evidence, however clean the rest of the run is.
bool summary(const RoutineChecker* checker) {
    std::uint64_t live = 0, listed = 0, returned = 0, faulted = 0, timed = 0, cases = 0, case_faults = 0;
    std::set<std::uint32_t> reached;
    // The other modules' routines are checked on the way too; only this one's count.
    if (checker) for (const auto& [entry, totals] : checker->totals()) if (manager_manager_lists(entry)) { live += totals.checked; if (totals.checked) reached.insert(entry); }
    for (const auto& [entry, tally] : mutated_tally) { returned += tally.returned; faulted += tally.faulted; timed += tally.timed_out; if (tally.returned) reached.insert(entry); }
    for (const auto& [entry, tally] : case_tally) { cases += tally.returned; case_faults += tally.faulted; if (tally.returned) reached.insert(entry); }
    listed = reached.size();
    std::cout << "live_comparisons=" << live << " case_returned=" << cases << " case_faults=" << case_faults
              << " mutated_returned=" << returned << " mutated_faults=" << faulted << " mutated_timeouts=" << timed
              << " entries_compared=" << listed << '\n';
    if (const char* file = std::getenv("CM_MANAGER_MANAGER_REPORT")) {
        std::ofstream out(file);
        if (checker) for (const auto& [entry, totals] : checker->totals()) if (manager_manager_lists(entry))
            out << "live " << hex_address(entry) << " calls=" << totals.calls << " checked=" << totals.checked << '\n';
        for (const auto& [entry, tally] : case_tally) out << "case " << hex_address(entry) << " returned=" << tally.returned << " faulted=" << tally.faulted << " timeout=" << tally.timed_out << '\n';
        for (const auto& [entry, tally] : mutated_tally) out << "mutated " << hex_address(entry) << " returned=" << tally.returned << " faulted=" << tally.faulted << " timeout=" << tally.timed_out << '\n';
    }
    check_shards::write_reached(options.shards, reached);
    if (!options.require_all) return true;
    bool complete = true;
    for (const auto entry : manager_manager_production_entries())
        if (!reached.count(entry)) { std::cerr << "No comparison reached " << hex_address(entry) << '\n'; complete = false; }
    return complete;
}

}

int main(int argc, char** argv) {
    const auto usage = "usage: cm-manager-manager-checks [--world SNAPSHOT] [--match MATCH_DIR] [--advances N] [--all N] [--every N] [--mutate K] [--mutated-calls N] [--states N] [--seed N] [--only 0x..,0x..] [--corrupt] [--no-live] [--no-cases] [--strict] [--require-all] [--show-faults] [--call-trace] [--corrupt-trace] [--argument-masks FILE] [--null-page] [--production] [--shard i/N] [--reached FILE] [--require-reached DIR]\n";
    try {
        for (int n = 1; n < argc; ++n) {
            const std::string_view option(argv[n]);
            const auto value = [&] { if (n + 1 >= argc) throw std::runtime_error("missing value"); return std::string(argv[++n]); };
            if (option == "--world") options.world = value();
            else if (option == "--match") options.match = value();
            else if (option == "--advances") options.advances = unsigned(std::stoul(value()));
            else if (option == "--all") options.all = unsigned(std::stoul(value()));
            else if (option == "--every") options.every = unsigned(std::stoul(value()));
            else if (option == "--mutate") options.mutate = unsigned(std::stoul(value()));
            else if (option == "--mutated-calls") options.mutated_calls = unsigned(std::stoul(value()));
            else if (option == "--states") options.states = unsigned(std::stoul(value()));
            else if (option == "--seed") options.seed = std::uint32_t(std::stoul(value()));
            else if (option == "--only") cm::checks::select_entries(options.only, value(), "MANAGER_MANAGER", manager_manager_lists);
            else if (option == "--corrupt") options.corrupt = true;
            else if (option == "--no-live") options.live = false;
            else if (option == "--no-cases") options.cases = false;
            else if (option == "--strict") options.strict = true;
            else if (option == "--require-all") options.require_all = true;
            else if (option == "--show-faults") options.show_faults = true;
            else if (option == "--call-trace") options.call_trace = true;
            else if (option == "--corrupt-trace") options.call_trace = options.corrupt_trace = true;
            else if (option == "--production") options.production = true;
            else if (check_shards::parse(options.shards, option, value)) {}
            // Maps low memory, so a path through a null pointer runs on as on the original machine
            // and returns to be compared, instead of counting as a fault on both sides.
            else if (option == "--null-page") options.null_page = true;
            else if (option == "--argument-masks") {
                std::ifstream masks(value());
                if (!masks) throw std::runtime_error("Missing argument masks");
                std::string target, mask;
                while (masks >> target >> mask) argument_masks[std::uint32_t(std::stoul(target, nullptr, 16))] = unsigned(std::stoul(mask, nullptr, 16));
            }
            else throw std::runtime_error("Unknown option " + std::string(option));
        }
        if (!options.shards.require_reached.empty()) return check_shards::require_reached(options.shards.require_reached, manager_manager_production_entries());
        if (options.production && options.world.empty()) throw std::runtime_error("--production requires --world");
        // The two live reads of r24's cell in hire must supply the object
        // in r3 and person in r4 even without the private argument file.
        argument_masks[0x10084a80] |= 3;
        argument_masks[0x10082f20] |= 3;
        if (options.world.empty() && options.match.empty()) { std::cerr << usage; return 2; }
        if (options.shards.sharded() && (options.live || options.corrupt || options.corrupt_trace || options.production))
            throw std::runtime_error("--shard splits the cases only: use it with --no-live, and not with a control or --production");
        routine_child_exit = flush_child;
        set_match_turbo_enabled(false);
        // The assertion's error dialog needs Toolbox imports a snapshot has no host for.
        // Both sides answer it here, so what follows the assert is compared instead of
        // stopping at the first dialog import.
        scripted_services = [](State& target) {
            // exit(): nothing follows it in the game, so a run ends here and what it
            // wrote up to this call is compared.
            constexpr std::uint32_t exit_entry = 0x1076f7d0, dialog_entry = 0x10769b60;
            if (target.pc == exit_entry) throw ApplicationExit{};
            // A case's answers for another module's routine, given on both sides. A routine
            // under check is never answered: its C++ doesn't come through here, so only the
            // original would get the answer.
            if (case_pokes) for (const auto& poke : *case_pokes)
                if (target.pc == poke.entry && !(routine_checker && routine_checker->wants(poke.entry)))
                    for (const auto& write : poke.writes) store(target, write, write.value);
            if (case_answers) for (const auto& [entry, answer] : *case_answers)
                if (target.pc == entry && !(routine_checker && routine_checker->wants(entry))) {
                    guest::Cpu(target).set(3, answer);
                    target.pc = target.r<4>(4128);
                    return true;
                }
            // A match snapshot has no discipline manager (null global): a suspension query
            // gets "no ban" on both sides.
            constexpr std::uint32_t suspension_entry = 0x100e7920;
            if (in_match_state && target.pc == suspension_entry && target.r<4>(guest::reg::gpr(3)) == 0) {
                guest::Cpu(target).set(3, 0);
                target.pc = target.r<4>(4128);
                return true;
            }
            if (target.pc != dialog_entry) return false;
            target.pc = target.r<4>(4128);
            return true;
        };
        dispatch_probe = scripted_services;
        live_random.seed(options.seed);
        // Other modules' routines run as their originals or their C++ alike on both sides:
        // left out, this module's hooks decline only inside the original runs.
        const auto wanted = [](std::uint32_t entry) {
            return manager_manager_lists(entry) && (options.only.empty() || options.only.count(entry) != 0);
        };
        manager_manager_record_probe = fill_offer_record;
        RoutineChecker checker(wanted, options.all, options.every);
        checker.corrupt_first = options.corrupt;
        checker.compare_f1 = true;
        checker.strict_volatile = options.strict;
        int status = 0;
        if (!options.world.empty()) {
            auto state = std::make_unique<State>();
            load_match_snapshot(*state, options.world);
            state->memory.map(scratch_base, scratch_size);  // for a case's own rows; nothing of the game's lives here
            if (options.null_page) state->memory.map(0, 0x10000);
            state->code_fragment_observer = &inputs;
            if (options.production) status |= production_proof(*state);
            else if (options.cases) {
                routine_checker = &checker;
                run_cases(*state, 0);
                routine_checker = nullptr;
            }
        }
        if (!options.match.empty() && !options.production) {
            std::ifstream(options.match / "match.txt") >> match_address;
            if (!match_address) throw std::runtime_error("Missing original match identity");
            auto state = std::make_unique<State>();
            load_match_snapshot(*state, options.match / "initial.snapshot");
            if (state->memory.read<4>(match_address + 0x311c + 0x1a4) != match_address)
                throw std::runtime_error("Captured match lacks its actual player records");
            state->memory.map(scratch_base, scratch_size);
            if (options.null_page) state->memory.map(0, 0x10000);
            state->code_fragment_observer = &inputs;
            in_match_state = true;
            auto& s = *state;
            routine_checker = &checker;
            if (options.cases) run_cases(s, match_address);
            if (options.live) {
                manager_manager_call_observer = observe_call;
                advance(s, options.advances);
                manager_manager_call_observer = nullptr;
            } else if (options.cases) {
                for (unsigned n = 1; n < options.states; ++n) { routine_checker = nullptr; advance(s, 150); routine_checker = &checker; run_cases(s, match_address); }
            }
            routine_checker = nullptr;
            in_match_state = false;
        }
        if (options.production) return status;
        const bool complete = summary(&checker);
        if (options.call_trace) print_trace_findings();
        if (options.corrupt_trace) {
            std::set<unsigned> kinds;
            for (const auto& [key, finding] : trace_findings) kinds.insert(std::get<2>(key) < 100 ? 0 : std::get<2>(key));
            return kinds.count(wrong_return) && kinds.count(wrong_count) && kinds.count(wrong_order) && kinds.count(0) ? 0 : 1;
        }
        if (options.corrupt) { std::cerr << "The negative control found no difference\n"; return 1; }
        if (kept_differences) std::cerr << kept_differences << " differences (CM_MANAGER_MANAGER_KEEP_GOING)\n";
        return checker.differences() || kept_differences || !complete || !trace_findings.empty() ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << error.what();
        if (!current_label.empty()) std::cerr << " (in case " << current_label << ")";
        std::cerr << '\n';
        return options.corrupt && std::string_view(error.what()).find("differs") != std::string_view::npos ? 0 : 2; }
}
