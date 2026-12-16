#pragma once

#include "isolated_shape.hpp"
#include "semantic_io_checks.hpp"
#include "semantic_dependency_dispatch.hpp"

#include <map>
#include <set>

namespace cm::checks::isolated {
using namespace cm::semantic_io_checks;
using Rewrite = void (*)(State&, SemanticDependencyDispatch*);
using Reply = std::function<Word(State&, Word, unsigned)>;
using Change = std::function<void(State&, Effects&, Word, unsigned)>;

inline constexpr const char* interrupted_service = "Interrupted isolated service";

enum class Trap { none, invalid, inexact };
struct Plan {
    Reply reply;
    Change change;
    unsigned stop_at = 0;
    bool fault = false;
    bool mutation = false;
    Word stop_on = 0;
    bool zero_divisor = false;
    Change on_write;
    std::function<void(State&, SemanticDependencyDispatch&, Word, Word)> on_resume;
    bool repeat_unobserved = false;
    Trap trap = Trap::none;

    bool accepts(std::string_view error, bool interrupted) const {
        if (interrupted != bool(stop_on || stop_at)) return false;
        if (interrupted) return error == interrupted_service;
        if (fault) return error.starts_with("Unmapped data access at ");
        if (zero_divisor) return error == "Signed division by zero in translated code";
        if (trap == Trap::invalid)
            return error == "Original enabled floating invalid-conversion exception requires a handler";
        if (trap == Trap::inexact) return error == "Original enabled floating inexact exception requires a handler";
        return error.empty();
    }
};

struct Call {
    Word target, back;
    decltype(State::registers) inputs;
};

struct Services final : SemanticDependencyDispatch {
    const Plan& plan;
    std::vector<Call> calls;
    bool interrupted = false;
    explicit Services(const Plan& plan) : plan(plan) {}
    void resume(State& s, Word target, Word stop) override {
        require(s.pc == target && stop == return_sentinel, "Incorrect dependency continuation");
        if (plan.on_resume) return plan.on_resume(s, *this, target, stop);
        run_until(s, stop);
    }
    void call(State& s, Word target, Word back) override {
        require(s.pc == target && s.r<4>(4128) == back, "Incorrect guest call boundary");
        calls.push_back({target, back, s.registers});
        if (calls.size() == plan.stop_at || (plan.stop_on && target == plan.stop_on)) {
            interrupted = true;
            throw std::runtime_error(interrupted_service);
        }
        require(bool(plan.reply), "Unexpected dependency " + hex_address(target));
        const auto value = plan.reply(s, target, unsigned(calls.size()));
        // Each service spoils volatile arguments, even when it returns zero.
        for (unsigned i = 0; i <= 12; ++i)
            if (i != 1 && i != 2) s.wr<4>(4 * i, 0xabc00000 + 37 * i + calls.size());
        s.wr<1>(2304, 5);
        s.wr<4>(12, value);
        s.pc = back;
    }
};

using Edges = std::set<std::pair<Word, Word>>;
struct Coverage {
    std::set<Word> sites;
    Edges edges;
    Word last = 0;
    void step(Word at) {
        if (last) edges.emplace(last, at);
        sites.insert(at);
        last = at;
    }
};
struct Stats {
    Edges edges;
    unsigned returned = 0, variants = 0, interrupted = 0, faults = 0, changed = 0;
    bool result_control = false, call_control = false;
    std::uint64_t accesses = 0, calls = 0;
    std::set<Word> sites, dependencies, reached, called;
    std::set<std::pair<Word, Word>> continuations;
};
inline thread_local Coverage* active_sites;

inline void step(Word at) {
    if (active_sites) active_sites->step(at);
}

// Restore memory hooks and instruction tracing even if a fixture or an
// implementation fails an invariant before the expected guest stop.
template <typename T> struct Scope {
    T*& slot;
    T* prior;
    Scope(T*& slot, T* value) : slot(slot), prior(slot) { slot = value; }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    ~Scope() { slot = prior; }
};

inline std::string compare_trace(const std::vector<Call>& a, const std::vector<Call>& b) {
    if (a.size() != b.size()) return "call count";
    for (unsigned i = 0; i < a.size(); ++i) {
        if (a[i].target != b[i].target) return "call target";
        if (a[i].back != b[i].back)
            return "call continuation at " + std::to_string(i) + " expected " + hex_address(a[i].back) + " actual " +
                   hex_address(b[i].back);
        if (a[i].inputs != b[i].inputs) {
            const auto mismatch = std::mismatch(a[i].inputs.begin(), a[i].inputs.end(), b[i].inputs.begin());
            const auto offset = mismatch.first - a[i].inputs.begin();
            return "call " + std::to_string(i) + " to " + hex_address(a[i].target) + " returning to " +
                   hex_address(a[i].back) + " register byte " + std::to_string(offset) + " original " +
                   std::to_string(*mismatch.first) + " actual " + std::to_string(*mismatch.second);
        }
    }
    return {};
}

inline void trace_controls(const std::vector<Call>& expected, std::vector<Call> actual) {
    auto& first = actual.front();
    first.inputs[15] ^= 1;
    require(compare_trace(expected, actual).contains("register byte 15 "), "Missed altered r3 argument");
    first.inputs[15] ^= 1;
    first.target ^= 4;
    require(compare_trace(expected, actual) == "call target", "Missed altered target");
    first.target ^= 4;
    first.back ^= 4;
    require(compare_trace(expected, actual).starts_with("call continuation at 0 "), "Missed altered continuation");
    first.back ^= 4;
    actual.pop_back();
    require(compare_trace(expected, actual) == "call count", "Missed omitted dependency");
}

template <auto Reference> struct Suite {
    const char* name;
    std::map<Word, Stats> totals;
    explicit Suite(const char* name) : name(name) {}

    std::string run(State& state, Services& services, Effects& accesses, Rewrite rewrite, bool observe = true) {
        struct WriteProbe : MemoryObserver {
            Effects& effects;
            Change change;
            WriteProbe(Effects& effects, Change change) : effects(effects), change(std::move(change)) {}
            void mapped(Word, std::uint64_t) override {}
            void written(Word at, const std::uint8_t*, std::size_t size) override {
                change(*effects.state, effects, at, unsigned(size));
            }
            void cleared(Word, std::uint64_t) override {}
        } probe(accesses, services.plan.on_write);
        const auto root = state.pc;
        accesses.state = &state;
        accesses.on_read = services.plan.change;
        Scope<MemoryObserver> writes(state.memory.observer, probe.change ? &probe : state.memory.observer);
        Scope<MemoryObserver> reads(state.memory.date_observer, observe ? &accesses : nullptr);
        std::string error;
        try {
            if (rewrite)
                rewrite(state, &services);
            else {
                bool first = true;
                while (state.pc != return_sentinel) {
                    if (!Reference(state, root, first)) services.call(state, state.pc, state.r<4>(4128));
                    first = false;
                }
                if (active_sites && active_sites->last)
                    active_sites->edges.emplace(active_sites->last, return_sentinel);
            }
        } catch (const std::runtime_error& e) {
            error = e.what();
        }
        return error;
    }

    std::unique_ptr<State> compare(const State& initial, Rewrite rewrite, const Plan& plan = {}) {
        require(rewrite != nullptr, "Missing isolated rewrite");
        auto& stats = totals[initial.pc];
        const auto label = std::string(name) + " " + hex_address(initial.pc) + " case " +
                           std::to_string(stats.returned + stats.interrupted + stats.faults);
        auto original = clone(initial), actual = clone(initial);
        Services old(plan), modern(plan);
        Effects before, after;
        Coverage coverage;
        const auto& sites = coverage.sites;
        const auto expected = [&] {
            Scope tracing(active_sites, &coverage);
            return run(*original, old, before, nullptr);
        }();
        const auto observed = run(*actual, modern, after, rewrite);
        require(expected == observed, label + " original=" + expected + " actual=" + observed);
        require(plan.accepts(expected, old.interrupted) && plan.accepts(observed, modern.interrupted),
                label + " unexpected boundary " + expected);
        require(!(plan.change || plan.on_write) || (before.mutated && after.mutated), label + " missed live change");
        const auto trace = compare_trace(old.calls, modern.calls);
        require(trace.empty(), label + " " + trace);
        require(before.bytes == after.bytes, label + " memory access order or value");
        const Image image(*original);
        image.compare(*actual, label, plan.fault || plan.trap != Trap::none);
        if (plan.repeat_unobserved) {
            require(!plan.change && !plan.on_write, "Cannot remove an active mutation");
            auto normal = clone(initial);
            Services calls(plan);
            Effects none;
            const auto result = run(*normal, calls, none, rewrite, false);
            require(result == expected && plan.accepts(result, calls.interrupted), label + " unobserved boundary " + result);
            const auto difference = compare_trace(old.calls, calls.calls);
            require(difference.empty(), label + " unobserved " + difference);
            image.compare(*normal, label + " unobserved", plan.fault || plan.trap != Trap::none);
        }
        stats.reached.insert(sites.begin(), sites.end());
        for (const auto& call : old.calls) stats.called.insert(call.target);
        if (plan.fault || plan.zero_divisor || plan.trap != Trap::none)
            ++stats.faults;
        else if (old.interrupted)
            ++stats.interrupted;
        else {
            require(original->pc == return_sentinel && original->r<4>(4) == initial.r<4>(4), label + " bad return");
            ++stats.returned;
            stats.variants += plan.mutation;
            stats.changed += bool(plan.change) || bool(plan.on_write);
            stats.sites.insert(sites.begin(), sites.end());
            stats.edges.insert(coverage.edges.begin(), coverage.edges.end());
            for (const auto& call : old.calls) {
                stats.dependencies.insert(call.target);
                stats.continuations.emplace(call.target, call.back);
            }
            stats.accesses += before.log.size();
            stats.calls += old.calls.size();
            if (!stats.result_control) {
                actual->wr<4>(12, actual->r<4>(12) ^ 1);
                try {
                    image.compare(*actual, label);
                } catch (const std::runtime_error& error) {
                    stats.result_control = std::string_view(error.what()).contains("register byte=15 ");
                }
                actual->wr<4>(12, actual->r<4>(12) ^ 1);
                require(stats.result_control, label + " accepted corrupt result");
            }
            if (!stats.call_control && !old.calls.empty()) {
                trace_controls(old.calls, modern.calls);
                stats.call_control = true;
            }
        }
        return actual;
    }

    void report(Word entry, unsigned sites, std::set<Word> dependencies) {
        const auto& s = totals.at(entry);
        std::cout << name << " " << hex_address(entry) << " returned=" << s.returned << " variants=" << s.variants
                  << " interrupted=" << s.interrupted << " faults=" << s.faults << " live=" << s.changed
                  << " calls=" << s.calls << " accesses=" << s.accesses << " sites=" << s.sites.size()
                  << " controls=" << s.result_control << "/" << s.call_control << '\n';
        require(s.returned && s.variants && s.result_control && s.call_control == !dependencies.empty() &&
                    s.sites.size() == sites && s.dependencies == dependencies,
                "Incomplete comparison at " + hex_address(entry));
    }
};
} // namespace cm::checks::isolated
