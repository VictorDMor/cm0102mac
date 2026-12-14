#pragma once
#include "aot_runtime.hpp"
#include "semantic_dependency_dispatch.hpp"
namespace cm::aot::match_event {
// Retain the two MATCH_ENG helpers in the component oracle's index space.
// Production routing for those helpers stays with their existing owner.
inline constexpr unsigned first_owner = 2;
inline constexpr std::array<std::uint32_t, 9> entries{
    0x101e3180, 0x101fea10, 0x101ff1d0, 0x101ff5f0, 0x101ffb70,
    0x10201080, 0x102010c0, 0x10201180, 0x10201e30
};
// The semantic component implementations are linked only into the checker.
void actor_address(State&,SemanticDependencyDispatch* = nullptr,SemanticGuestObserver* = nullptr);
void ball_cell_side(State&,SemanticDependencyDispatch* = nullptr,SemanticGuestObserver* = nullptr);
void qualify_event(State&,SemanticDependencyDispatch* = nullptr,SemanticGuestObserver* = nullptr);
void sample_event_jitter(State&,SemanticDependencyDispatch* = nullptr,SemanticGuestObserver* = nullptr);
void select_transition(State&,SemanticDependencyDispatch* = nullptr,SemanticGuestObserver* = nullptr);
void same_actor_pair(State&,SemanticDependencyDispatch* = nullptr,SemanticGuestObserver* = nullptr);
void compatible_actor_context(State&,SemanticDependencyDispatch* = nullptr,SemanticGuestObserver* = nullptr);
void emit_event(State&,SemanticDependencyDispatch* = nullptr,SemanticGuestObserver* = nullptr);
void classify_event(State&,SemanticDependencyDispatch* = nullptr,SemanticGuestObserver* = nullptr);
}
