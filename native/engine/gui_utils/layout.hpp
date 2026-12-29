#pragma once
#include <cstdint>

namespace cm::engine::gui_utils {
using Size = std::uint32_t;

constexpr Size firstTabRow(Size count, bool roundUp) {
    return std::int32_t(count) <= 5 ? count : (count + Size(roundUp)) / 2;
}

// The original masks the shift to six bits and discards bits past the word.
constexpr Size choiceBit(Size index) {
    return (index & 32) ? 0 : (Size{1} << (index & 31));
}
constexpr Size exchangeSelection(Size mask, Size first, Size second) {
    const Size a = choiceBit(first), b = choiceBit(second);
    if ((mask & a) && !(mask & b)) return mask - a + b;
    if ((mask & b) && !(mask & a)) return mask + a - b;
    return mask;
}

struct GridRow {
    Size left = 0, right = 0, width = 0;

    // Coordinates are inclusive. Full rows use the table's automatic
    // placement. Only the last short row has explicit column edges.
    static constexpr GridRow centered(Size first, Size last, Size columns, Size remaining) {
        const Size span = last - first + 1;
        const Size width = std::int32_t(span - 2 * (columns - 1)) / std::int32_t(columns);
        const Size free = span - width * remaining - 2 * (remaining - 1);
        const Size start = first + std::int32_t(free) / 2;
        return {start, start + width - 1, width};
    }
    constexpr void advance() {
        if (left && right) {
            left += width + 2;
            right += width + 2;
        }
    }
};
} // namespace cm::engine::gui_utils
