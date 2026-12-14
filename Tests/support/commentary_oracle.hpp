#pragma once

#include "match_event_input.hpp"
#include "semantic_dependency_dispatch.hpp"

#include <map>
#include <set>

namespace cm::aot {
bool commentary_reference(State&, std::uint32_t root);
}

namespace cm::checks::commentary {
using namespace cm::semantic_io_checks;
using Word = std::uint32_t;
using Rewrite = void (*)(State&, SemanticDependencyDispatch*);
using Reply = std::function<Word(State&, Word, unsigned)>;
using Change = std::function<void(State&, Effects&, Word, unsigned)>;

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
};

struct Call {
    Word target, back;
    decltype(State::registers) inputs;
};

struct Services final : SemanticDependencyDispatch {
    const Plan& plan;
    std::vector<Call> calls;
    explicit Services(const Plan& plan) : plan(plan) {}
    void resume(State& s, Word target, Word stop) override {
        require(s.pc == target && stop == return_sentinel, "Incorrect commentary continuation");
        if (plan.on_resume) return plan.on_resume(s, *this, target, stop);
        run_until(s, stop);
    }
    void call(State& s, Word target, Word back) override {
        require(s.pc == target && s.r<4>(4128) == back, "Incorrect guest call boundary");
        calls.push_back({target, back, s.registers});
        if (calls.size() == plan.stop_at || target == plan.stop_on)
            throw std::runtime_error("Interrupted commentary service");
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

struct Stats {
    unsigned returned = 0, variants = 0, interrupted = 0, faults = 0, changed = 0;
    bool result_control = false, call_control = false;
    std::uint64_t accesses = 0, calls = 0;
    std::set<Word> sites, dependencies, reached, called;
};
inline std::map<Word, Stats> totals;
inline std::set<Word>* active_sites;

inline std::unique_ptr<State> input(Word entry) {
    auto s = event_fixture::seed(7);
    s->pc = entry;
    s->budget = 1000000;
    return s;
}

inline std::string compare_trace(const std::vector<Call>& a, const std::vector<Call>& b) {
    if (a.size() != b.size()) return "call count";
    for (unsigned i = 0; i < a.size(); ++i) {
        if (a[i].target != b[i].target) return "call target";
        if (a[i].back != b[i].back) return "call continuation";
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
    require(compare_trace(expected, actual) == "call continuation", "Missed altered continuation");
    first.back ^= 4;
    actual.pop_back();
    require(compare_trace(expected, actual) == "call count", "Missed omitted dependency");
}

inline std::string run(State& state, Services& services, Effects& accesses, Rewrite rewrite, bool observe = true) {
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
    require(!state.memory.observer, "Unexpected commentary memory observer");
    if (probe.change) state.memory.observer = &probe;
    if (observe) state.memory.date_observer = &accesses;
    std::string error;
    try {
        if (rewrite) rewrite(state, &services);
        else while (state.pc != return_sentinel) {
            if (!commentary_reference(state, root)) services.call(state, state.pc, state.r<4>(4128));
        }
    } catch (const std::runtime_error& e) { error = e.what(); }
    state.memory.date_observer = nullptr;
    state.memory.observer = nullptr;
    return error;
}

inline std::unique_ptr<State> compare(const State& initial, Rewrite rewrite, const Plan& plan = {}) {
    auto& stats = totals[initial.pc];
    const auto label = "Commentary " + hex_address(initial.pc) + " case " +
                       std::to_string(stats.returned + stats.interrupted + stats.faults);
    auto original = clone(initial), actual = clone(initial);
    Services old(plan), modern(plan);
    Effects before, after;
    std::set<Word> sites;
    active_sites = &sites;
    const auto expected = run(*original, old, before, nullptr);
    active_sites = nullptr;
    const auto observed = run(*actual, modern, after, rewrite);
    require(expected == observed, label + " original=" + expected + " actual=" + observed);
    const bool interrupted = plan.stop_at || plan.stop_on;
    require(plan.fault ? expected.starts_with("Unmapped data access at ") :
            plan.zero_divisor ? expected == "Signed division by zero in translated code" :
            interrupted ? expected == "Interrupted commentary service" : expected.empty(),
            label + " unexpected boundary " + expected);
    require(!(plan.change || plan.on_write) || (before.mutated && after.mutated), label + " missed live change");
    const auto trace = compare_trace(old.calls, modern.calls);
    require(trace.empty(), label + " " + trace);
    require(before.bytes == after.bytes, label + " memory access order or value");
    const Image image(*original);
    image.compare(*actual, label, plan.fault);
    if (plan.repeat_unobserved) {
        require(!plan.change && !plan.on_write, "Cannot remove an active mutation");
        auto normal = clone(initial);
        Services calls(plan);
        Effects none;
        const auto result = run(*normal, calls, none, rewrite, false);
        require(result == expected, label + " unobserved boundary " + result);
        const auto difference = compare_trace(old.calls, calls.calls);
        require(difference.empty(), label + " unobserved " + difference);
        image.compare(*normal, label + " unobserved", plan.fault);
    }
    stats.reached.insert(sites.begin(), sites.end());
    for (const auto& call : old.calls) stats.called.insert(call.target);
    if (plan.fault || plan.zero_divisor) ++stats.faults;
    else if (interrupted) ++stats.interrupted;
    else {
        require(original->pc == return_sentinel && original->r<4>(4) == initial.r<4>(4), label + " bad return");
        ++stats.returned;
        stats.variants += plan.mutation;
        stats.changed += bool(plan.change) || bool(plan.on_write);
        stats.sites.insert(sites.begin(), sites.end());
        for (const auto& call : old.calls) stats.dependencies.insert(call.target);
        stats.accesses += before.log.size();
        stats.calls += old.calls.size();
        if (!stats.result_control) {
            actual->wr<4>(12, actual->r<4>(12) ^ 1);
            try { image.compare(*actual, label); }
            catch (const std::runtime_error& error) {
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

// A failing frame can expose earlier stores, the partially written save
// area and the condition field. No dependency should be reached here.
inline void frame_faults(Word entry, Rewrite rewrite) {
    for (Word sp : {stack - 0x3fc4, stack - 0x3ffc, stack + 0xff8, stack + 0x1004}) {
        auto s = input(entry);
        s->wr<4>(4, sp);
        compare(*s, rewrite, {.fault = true});
    }
}

inline void report(Word entry, unsigned sites, std::set<Word> dependencies) {
    const auto& s = totals.at(entry);
    std::cout << "Commentary " << hex_address(entry) << " returned=" << s.returned << " variants=" << s.variants
              << " interrupted=" << s.interrupted << " faults=" << s.faults << " live=" << s.changed
              << " calls=" << s.calls << " accesses=" << s.accesses << " sites=" << s.sites.size()
              << " controls=" << s.result_control << "/" << s.call_control << '\n';
    require(s.returned && s.variants && s.result_control && s.call_control == !dependencies.empty() &&
            s.sites.size() == sites && s.dependencies == dependencies, "Incomplete comparison at " + hex_address(entry));
}
} // namespace cm::checks::commentary
