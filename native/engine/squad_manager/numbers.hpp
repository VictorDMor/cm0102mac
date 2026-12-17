#pragma once
#include <cstdint>

namespace cm::engine::squad_manager {
constexpr int maximum_number = 50;
// An assignment can retain a negative number. The endpoints are valid.
constexpr bool valid_number(std::int8_t n) {
    return n >= -maximum_number && n <= maximum_number;
}
constexpr std::uint8_t numbering_flag(std::uint8_t flags) {
    return flags & 2;
}
} // namespace cm::engine::squad_manager
