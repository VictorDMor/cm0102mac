#pragma once
#include "world_input.hpp"
#include "match_turbo.hpp"
#include "training_schedule_adapter.hpp"

namespace cm::checks::training::world {
struct Trace final : compat::RoutineObserver {
    struct Event {
        Word pc, entry;
        bool enter;
        decltype(State::registers) registers;
        bool operator==(const Event&) const = default;
    };
    std::vector<Event> events;
    bool generated;
    explicit Trace(bool generated) : generated(generated) {}
    void enter(const State& s, Word target, bool original) override {
        require(generated == original && s.pc == target, "Wrong training owner " + hex_address(target));
        events.push_back({s.pc, target, true, s.registers});
    }
    void leave(State& s, Word target, bool original, bool returned) override {
        if (!returned) return;
        require(generated == original && s.pc == s.r<4>(4128), "Wrong training return " + hex_address(target));
        events.push_back({s.pc, target, false, s.registers});
    }
};

inline void compare_schedules(const State& baseline, const State& active, const std::string& label) {
    const auto& reference = training_schedule_diagnostics(baseline);
    const auto& actual = training_schedule_diagnostics(active);
    require(reference.original && !actual.original &&
                reference.original_calls ==
                    (match_pc_profile_enabled() ? actual.profile_original_calls : actual.returns) &&
                actual.returns == actual.calls && !reference.resume && !actual.resume && !reference.original_body &&
                !actual.original_body,
            label + " manager-to-schedule routes");
}

void storage(const State&, const World&);
} // namespace cm::checks::training::world
