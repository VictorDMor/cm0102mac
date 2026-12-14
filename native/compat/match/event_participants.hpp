#pragma once
#include "engine/match/events.hpp"
#include "guest_abi.hpp"

namespace cm::aot::match_event::native {
namespace detail {

// Each 20-byte event has two (side, player) fields. A missing partner is
// signalled by the partner side, regardless of the player byte.
class Participants {
    guest::Cpu& cpu;
    const bool context;
    bool cached_side = false;

    bool equal(std::int8_t left, std::int8_t right) {
        cpu.set(3, std::uint32_t(left));
        cpu.set(0, std::uint32_t(right));
        cpu.compare(0, left, right);
        return left == right;
    }
    bool compare(std::uint32_t field) {
        const auto left = cpu.u8(cpu.r(4) + field);
        cpu.set(3, left);  // visible even when the second read faults
        const auto right = cpu.u8(cpu.r(5) + field);
        return equal(std::int8_t(left), std::int8_t(right));
    }
    bool without_partner(std::uint32_t packet) {
        const auto side = cpu.i8(packet + 7);
        cpu.set(0, std::uint32_t(side));
        cpu.compare(0, side, -1);
        return side == -1;
    }

public:
    Participants(guest::Cpu& cpu, bool context) : cpu(cpu), context(context) {}
    bool same_side() {
        if (!context) return compare(5);
        if (!cached_side) {
            cpu.set(7, cpu.u8(cpu.r(4) + 5));
            cpu.set(6, cpu.u8(cpu.r(5) + 5));
            cached_side = true;
        }
        return equal(std::int8_t(cpu.r(7)), std::int8_t(cpu.r(6)));
    }
    bool same_player() { return compare(6); }
    bool same_partner_side() { return compare(7); }
    bool same_partner_player() { return compare(8); }
    bool first_without_partner() { return without_partner(cpu.r(4)); }
    bool second_without_partner() { return without_partner(cpu.r(5)); }
};
}

inline void same_actor_pair(State& state) {
    GuestNativeScope scope(state, 0x10201080);
    guest::Cpu cpu(state);
    detail::Participants pair(cpu, false);
    cpu.set(3, engine::match::events::same_actor(pair));
    cpu.finish();
}
inline void compatible_actor_context(State& state) {
    GuestNativeScope scope(state, 0x102010c0);
    guest::Cpu cpu(state);
    detail::Participants pair(cpu, true);
    cpu.set(3, engine::match::events::compatible(pair));
    cpu.finish();
}
inline void classify_event(State& state) {
    GuestNativeScope scope(state, 0x10201e30);
    guest::Cpu cpu(state);
    const auto code = std::int16_t(cpu.r(4));
    const auto classification = engine::match::events::classify(code);
    cpu.set(0, std::uint32_t(code));
    cpu.compare(0, code, classification.boundary);
    cpu.set(3, std::uint32_t(classification.value));
    cpu.finish();
}
} // namespace cm::aot::match_event::native
