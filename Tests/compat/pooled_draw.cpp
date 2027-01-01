// Compare complete guest calls, including real RNG refills and one-shot
// routing overrides. Synthetic data keeps this test independent of captures.
#include "guest_abi.hpp"
#include "match_event_adapter.hpp"
#include "rng_core_adapter.hpp"
#include "officials_manager_adapter.hpp"
#include "setup_start_adapter.hpp"
#include "training_manager_adapter.hpp"
#include "routine_check.hpp"
#include "semantic_io_checks.hpp"

namespace {
using namespace cm::aot;
using namespace cm::semantic_io_checks;
using Word = std::uint32_t;
constexpr Word event = match_event::entries[3];
constexpr Word training = training_manager::entries[6];
constexpr Word officials = officials_manager::entry::draw_index;
constexpr Word setup = 0x10342c80;
constexpr Word coefficients(Word entry) {
    return entry == event ? 0x52a4 : entry == training ? 0x4c7c : entry == officials ? 0x50e0 : 0x4ee4;
}
constexpr Word refill = 0x1077b770;
constexpr Word salt = fixture, cursor = salt + 4, end = salt + 8, table = salt + 12, factors = salt + 32;
constexpr Word conversion_slot = stack - 0x80 + 0x4c;

enum class Selection { normal, family, entry, resume, family_resume };
enum class Watch { none, observer, probe };

std::vector<Word> refill_links;
bool record_refill(State& s) {
    if (s.pc == refill) refill_links.push_back(s.r<4>(4128));
    return false;
}

struct Trace final : RngBoundaryObserver {
    struct Event {
        bool original, enter;
        Word pc;
        decltype(State::registers) registers;
        bool operator==(const Event&) const = default;
    };
    std::vector<Event> events;
    void enter(const State& s, Word target, bool original) override {
        require(target == refill && s.pc == target, "unexpected RNG target");
        events.push_back({original, true, s.pc, s.registers});
    }
    void leave(State& s, Word target, bool original) override {
        require(target == refill && s.pc == s.r<4>(4128), "unexpected RNG return");
        events.push_back({original, false, s.pc, s.registers});
    }
};

struct Result {
    std::unique_ptr<State> state = std::make_unique<State>();
    Trace trace;
    std::string error;

    Result(Word entry, Word limit, Selection selection, bool original, Watch watch, Word bad) {
        auto& s = *state;
        s.registers.fill(0x5a);
        s.unique.fill(0xb4);
        for (unsigned i = 0; i < 32; ++i) s.wr<1>(1280 + i, 0);
        s.pc = entry;
        s.budget = 5000;
        s.memory.map(fixture, 128);
        if (bad == conversion_slot) {
            s.memory.map(stack - 0x80, 0x4c);
            s.memory.map(stack - 0x30, 0x50);
        } else
            s.memory.map(stack - 0x100, 0x120);
        s.memory.map(toc - 0x8000, 0x8000);
        guest::Cpu c(s);
        c.set({{1, stack}, {2, toc}, {3, limit}});
        c.set_lr(return_sentinel);
        c.put32(toc - coefficients(entry), factors);
        c.put32(toc - 0x7b90, salt);
        c.put32(toc - 0x7b8c, table);
        c.put32(toc - 0x7b88, end);
        c.put32(toc - 0x7b84, cursor);
        c.put32(toc - 0x34c4, 0x83ee509d);
        c.put32(salt, 0xffff);
        c.put32(cursor, table);
        c.put32(end, table);
        c.put16(table, 63520);
        c.put_f64(factors + (entry == setup ? 0x18 : 0), 65535.0);
        c.put_f64(factors + (entry == setup ? 0x10 : 8), 4503601774854144.0);
        if (bad && bad != conversion_slot) c.put32(toc - bad, 0x26660000);
        if (entry == event)
            match_event_diagnostics(s).original = original;
        else if (entry == training)
            training_manager_diagnostics(s).original = original;
        else if (entry == officials)
            officials_manager_diagnostics(s).original = original;
        else
            setup_start_diagnostics(s).original = original;
        s.rng_original = selection == Selection::family || selection == Selection::family_resume;
        s.rng_entry_original[0] = selection == Selection::entry;
        const bool resume = selection == Selection::resume || selection == Selection::family_resume;
        s.rng_original_resume = resume ? refill : 0;
        const bool observe = watch == Watch::observer;
        s.rng_trace = observe;
        if (observe) s.rng_observer = &trace;
        struct Restore {
            decltype(dispatch_probe) previous = dispatch_probe;
            ~Restore() { dispatch_probe = previous; }
        } restore;
        refill_links.clear();
        if (watch == Watch::probe) dispatch_probe = record_refill;
        try {
            run_until(s, return_sentinel);
        } catch (const std::runtime_error& e) {
            error = e.what();
        }
        s.rng_observer = nullptr;
        const auto routed = [original](const auto& owner, unsigned index) {
            return owner.calls[index] == !original && owner.original_calls[index] == original;
        };
        if (entry == event) require(routed(match_event_diagnostics(s), 3), "missed event draw");
        else if (entry == training) require(routed(training_manager_diagnostics(s), 6), "missed training draw");
        else if (entry == officials)
            require(routed(officials_manager_diagnostics(s), officials_manager::Index::find(officials)), "missed officials draw");
        else require(routed(setup_start_diagnostics(s), setup_start::Index::find(setup)), "missed setup draw");
        if (bad) {
            require(error.starts_with("Unmapped data access at "), "unexpected draw fault " + error);
            return;
        }
        require(error.empty() && s.pc == return_sentinel && c.sp() == stack, "draw did not return " + error);
        const unsigned samples = !limit ? 0u : limit == 65535 || limit == 0x80000000 ? 1u : 2u;
        if (watch == Watch::probe) {
            std::vector<Word> links;
            if (samples) links.push_back(entry + 0x54);
            if (samples == 2) links.push_back(entry + 0x140);
            require(refill_links == links, "probe missed or duplicated an RNG refill");
        }
        const unsigned callbacks = samples - unsigned(resume && samples);
        const bool generated = s.rng_original || s.rng_entry_original[0];
        require(s.rng_original_resume == (resume && !samples ? refill : 0) &&
                    s.rng_calls[0] == (generated ? 0 : callbacks) &&
                    s.rng_original_calls[0] == (generated ? callbacks : 0) &&
                    trace.events.size() == (observe ? 2 * callbacks : 0),
                "unexpected RNG hook counts");
    }
};

void check(Word entry, Word limit, Selection selection, Watch watch, Word bad = 0) {
    const Result reference(entry, limit, selection, true, watch, bad);
    const Result actual(entry, limit, selection, false, watch, bad);
    const auto name = hex_address(entry) + " limit=" + hex_address(limit) + " path=" + std::to_string(int(selection)) +
                      " fault=" + hex_address(bad);
    require(reference.error == actual.error, name + " different fault");
    require(reference.trace.events == actual.trace.events &&
                reference.state->rng_ordered_digest == actual.state->rng_ordered_digest,
            name + " refill trace");
    Image(*reference.state).compare(*actual.state, name, bad != 0);
}
} // namespace

int main() try {
    for (const auto entry : {event, training, officials, setup}) {
        for (auto path :
             {Selection::normal, Selection::family, Selection::entry, Selection::resume, Selection::family_resume})
            for (auto watch : {Watch::none, Watch::observer, Watch::probe})
                for (Word limit : {0u, 65535u, 65536u, 0xffff0000u, 0x80000000u}) check(entry, limit, path, watch);
        for (Word limit : {65536u, 0xffff0000u})
            for (Word bad : {coefficients(entry), 0x7b90u, 0x7b8cu, 0x7b88u, 0x7b84u, conversion_slot})
                check(entry, limit, Selection::normal, Watch::none, bad);
    }
    std::cout << "Draw pool: 300 returns and 48 faults with routing and refill controls\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
