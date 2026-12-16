#pragma once
#include "world_input.hpp"
#include "match_turbo.hpp"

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

void storage(const State&, const World&);
} // namespace cm::checks::training::world
