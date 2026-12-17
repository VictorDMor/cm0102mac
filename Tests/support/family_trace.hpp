#pragma once
#include "isolated_oracle.hpp"
#include "compat/runtime/routine_family.hpp"
#include "match_turbo.hpp"

namespace cm::checks::isolated {
// Each activated family publishes full machine registers at its call
// and return. Count comparisons also reject an unobserved fallback.
struct FamilyTrace final : compat::RoutineObserver {
    struct Event {
        Word pc, entry;
        bool enter;
        decltype(State::registers) registers;
        bool operator==(const Event&) const = default;
    };
    std::vector<Event> events;
    bool generated;
    explicit FamilyTrace(bool generated) : generated(generated) {}
    void enter(const State& s, Word target, bool original) override {
        require(generated == original && s.pc == target, "Wrong family owner " + hex_address(target));
        events.push_back({s.pc, target, true, s.registers});
    }
    void leave(State& s, Word target, bool original, bool returned) override {
        if (!returned) return;
        require(generated == original && s.pc == s.r<4>(4128), "Wrong family return " + hex_address(target));
        events.push_back({s.pc, target, false, s.registers});
    }
};

template <std::size_t N>
void compare_family(const compat::FamilyDiagnostics<N>& reference, const compat::FamilyDiagnostics<N>& actual,
                    const std::string& label) {
    constexpr std::array<std::uint64_t, N> zero{};
    require(reference.original && !actual.original &&
                reference.original_calls ==
                    (match_pc_profile_enabled() ? actual.profile_original_calls : actual.returns) &&
                actual.returns == actual.calls && reference.calls == zero && actual.original_calls == zero &&
                reference.profile_original_calls == zero && actual.exits == zero &&
                (match_pc_profile_enabled() ? actual.calls : actual.profile_original_calls) == zero &&
                !reference.resume && !actual.resume && !reference.original_body && !actual.original_body,
            label);
}

} // namespace cm::checks::isolated
