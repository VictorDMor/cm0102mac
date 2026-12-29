#pragma once
#include <cstdint>

namespace cm::engine::display {
using Size = std::uint32_t;

struct Color {
    Size red, green, blue;
    // Expand the 5:6:5 source before calling the platform colour converter.
    static constexpr Color unpack(Size value) {
        return {(value >> 8) & 248, (value >> 3) & 252, (value << 3) & 248};
    }
};

constexpr Size firstRow(Size requested, Size last, Size visible) {
    const auto limit = std::int32_t(last - visible + 1);
    const auto row = std::int32_t(requested) < limit ? std::int32_t(requested) : limit;
    return row < 0 ? 0 : Size(row);
}
} // namespace cm::engine::display
