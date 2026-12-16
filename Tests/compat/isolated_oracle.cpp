// Regression checks for the checker itself. A fixture exception must not
// retain pointers to a destroyed trace or impersonate a selected stop.
#include "support/isolated_oracle.hpp"

namespace {
using namespace cm::checks::isolated;
constexpr Word entry = 0x20001000, service = 0x20002000;

bool reference(State& s, Word root, bool first) {
    if (s.pc == service) return false;
    require(first && root == entry && s.pc == root, "unexpected reference entry");
    step(entry);
    s.wr<4>(4128, return_sentinel);
    s.pc = service;
    return true;
}

void rewrite(State& s, SemanticDependencyDispatch* calls) {
    s.wr<4>(4128, return_sentinel);
    s.pc = service;
    calls->call(s, service, return_sentinel);
}

void verify_stops(Suite<reference>& suite, State& initial) {
    const Plan real{.stop_at = 1};
    suite.compare(initial, rewrite, real);
    const auto fake = [](State&, Word, unsigned) -> Word { throw std::runtime_error(interrupted_service); };
    try {
        suite.compare(initial, rewrite, {.reply = fake, .stop_at = 2});
    } catch (const std::runtime_error& error) {
        require(std::string_view(error.what()).ends_with("unexpected boundary Interrupted isolated service"),
                "unexpected negative-control error");
        require(suite.totals.at(entry).interrupted == 1, "counted a spurious stop");
        return;
    }
    throw std::runtime_error("accepted a stop without reaching its call");
}

void verify_unwinding(Suite<reference>& suite, State& initial) {
    struct Failure {};
    const Plan broken{.reply = [](State&, Word, unsigned) -> Word { throw Failure{}; },
                      .on_write = [](State&, Effects&, Word, unsigned) {}};
    Coverage prior;
    Scope saved(active_sites, &prior);
    bool threw = false;
    try {
        suite.compare(initial, rewrite, broken);
    } catch (const Failure&) { threw = true; }
    require(threw && active_sites == &prior && prior.sites.empty(), "stale reference tracing");

    Effects writes, reads, log;
    Scope<MemoryObserver> before(initial.memory.observer, &writes);
    Scope<MemoryObserver> previous(initial.memory.date_observer, &reads);
    Services services(broken);
    auto current = clone(initial);
    current->memory.observer = initial.memory.observer;
    current->memory.date_observer = initial.memory.date_observer;
    threw = false;
    try {
        suite.run(*current, services, log, rewrite);
    } catch (const Failure&) { threw = true; }
    require(threw && current->memory.observer == &writes && current->memory.date_observer == &reads,
            "stale memory observer");
}
} // namespace

int main() try {
    Suite<reference> suite("Synthetic oracle");
    auto state = std::make_unique<State>();
    state->pc = entry;
    verify_stops(suite, *state);
    verify_unwinding(suite, *state);
    require(!active_sites && !state->memory.observer && !state->memory.date_observer, "unexpected active observer");
    suite.compare(*state, rewrite, {.reply = [](State&, Word, unsigned) { return 1; }, .mutation = true});
    suite.report(entry, 1, {service});
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
