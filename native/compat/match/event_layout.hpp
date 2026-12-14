#pragma once
#include <cstdint>

namespace cm::aot::match_event::native::detail {

// Byte offsets in the match commentary queue. Packet positions and line
// numbers are signed, including when the queue comes from a saved match.
struct EventLayout {
    static constexpr std::uint32_t offset(int pos) { return std::uint32_t(pos) * 20; }
    static constexpr std::uint32_t packet(int pos) { return 0x30 + offset(pos); }
    static constexpr std::uint32_t archive(int pos) { return 0x978 + offset(pos); }
    static constexpr std::uint32_t display(int pos) { return 0x120 + std::uint32_t(pos) * 0xb2; }
    static constexpr std::uint32_t line(int variant) { return std::uint32_t(variant) * 0x10c; }
};
} // namespace cm::aot::match_event::native::detail
