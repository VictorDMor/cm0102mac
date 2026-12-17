#pragma once
#include "layout.hpp"
#include "guest_abi.hpp"
#include "guest_frame_observation.hpp"
#include <cstring>

namespace cm::aot {
namespace record_list {
// A frame or store cannot be elided across a callback or a budget
// stop. Only collapse the case that cannot fault or enter another owner.
inline bool uninterrupted(const State& s, unsigned cost) {
    return !native_scope_probe && s.executed <= s.budget && s.budget - s.executed >= cost;
}

inline bool try_initialize(State& s) {
    constexpr unsigned cost = 6;
    if (!uninterrupted(s, cost)) return false;
    guest::Cpu c(s);
    auto* data = GuestRegisterFrame::writable_span(s.memory, c.r(3), List::bytes);
    if (!data) return false;
    std::memset(data + List::head, 0, List::bytes - List::head);
    write_be<2>(data + List::count, 0);
    c.set(0, 0);
    s.executed += cost;
    c.finish();
    return true;
}

inline bool try_discard_empty(State& s) {
    constexpr unsigned cost = 23, frame = 80;
    guest::Cpu c(s);
    const List list{c.r(3)};
    const auto flag = std::int16_t(c.r(4));
    if (!list.address || flag > 0 || !uninterrupted(s, cost)) return false;
    const auto sp = c.sp();
    auto* saved = GuestRegisterFrame::unobserved_scratch(s.memory, sp - frame, frame + 12);
    if (!saved) return false;
    // Test the first link early only if none of the frame stores
    // could populate it. A zero count does not prove an empty chain.
    const auto head = list.first();
    if (std::uint64_t(head) + 4 > sp - frame && head < std::uint64_t(sp) + 12) return false;
    const auto* link = GuestRegisterFrame::readable_span(s.memory, head, 4);
    if (!link || read_be<4>(link)) return false;

    // The restores return these same values. Leave all caller saves,
    // the LR and the back chain at the original guest addresses.
    std::memcpy(saved + frame - 12, s.registers.data() + guest::reg::gpr(29), 12);
    write_be<4>(saved + frame + 8, c.lr());
    write_be<4>(saved, sp);
    c.compare(0, flag, 0);
    c.set(0, c.lr());
    s.executed += cost;
    c.finish();
    return true;
}
} // namespace record_list
} // namespace cm::aot
