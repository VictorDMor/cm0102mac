#pragma once
#include "fixture.hpp"
#include "training/world_trace.hpp"
#include "training_schedule_adapter.hpp"

namespace cm::checks::schedule::world {
using training::world::Trace;
using training::world::World;
using Bytes = std::vector<std::uint8_t>;
inline constexpr Word space = training::world::work + 0x2000, record = space, rows = space + 0x400,
                      list = space + 0x600, output = space + 0x800, pathname = space + 0xa00;
inline constexpr Word initial_manager = 0x103d4820, advance_player = 0x103d0990;

struct Session {
    std::unique_ptr<State> state;
    Trace trace;
    TrainingScheduleDiagnostics& d;
    explicit Session(const State& input, bool original)
        : state(clone(input)), trace(original || match_pc_profile_enabled()), d(training_schedule_diagnostics(*state)) {
        d.original = original;
        training_manager_diagnostics(*state).original = original;
    }
    void run(Word entry, bool monitored = true) {
        auto& s = *state;
        guest::Cpu c(s);
        const auto top = c.sp();
        s.pc = entry;
        s.budget = s.executed + 50'000'000;
        c.set_lr(return_sentinel);
        Scope<compat::RoutineObserver> observer(d.observer, monitored ? &trace : nullptr);
        if (monitored)
            run_until(s, return_sentinel);
        else
            run_owner_until(s, return_sentinel);
        require(s.pc == return_sentinel && c.sp() == top && !d.original_body && !d.resume, "schedule boundary");
    }
    [[nodiscard]] Word count(Word entry) const {
        const auto i = training_schedule::Index::find(entry);
        return (d.original                   ? d.original_calls
                : match_pc_profile_enabled() ? d.profile_original_calls
                                             : d.returns)
            .at(i);
    }
    void compare(const Session& other, const std::string& label, bool monitored = true) const {
        require(d.original && !other.d.original && (other.d.calls == other.d.returns) &&
                    d.original_calls == (match_pc_profile_enabled() ? other.d.profile_original_calls : other.d.returns),
                label + " entry counters");
        if (monitored) require(trace.events == other.trace.events, label + " nested register trace");
        Image(*state).compare(*other.state, label);
    }
};

void check_files(const State& initial);
} // namespace cm::checks::schedule::world
