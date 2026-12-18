#pragma once
#include <cstdint>

namespace cm::engine::linked_text {
using Size = std::uint32_t;

struct Destination {
    std::uint32_t kind, id;
    constexpr bool operator==(const Destination&) const = default;
};

constexpr Size label_bytes = 200;
constexpr bool fits_label(Size length) {
    // The original adds the terminator before the unsigned comparison.
    return length + 1 <= label_bytes;
}

struct Span {
    Size left, right; // inclusive pixel coordinates
    constexpr Size width() const { return right - left + 1; }
    constexpr bool fits(Size measured) const { return std::int32_t(measured) <= std::int32_t(width()); }
    constexpr Span centered(Size measured) const {
        // Truncate the signed difference towards zero, even for a line
        // wider than the available space. Coordinates wrap at word width.
        const Size start = left + Size(std::int32_t(width() - measured) / 2);
        return {start, start + measured - 1};
    }
    constexpr Span beside_scrollbar() const { return {left, right - 22}; }
};

struct Layout {
    Size flags;
    constexpr bool center() const { return flags & 1; }
    constexpr bool first_only() const { return flags & 2; }
    constexpr bool visible(Size row) const { return !row || !first_only(); }
    constexpr Size last_row(Size first, Size count) const {
        return first + (first_only() && count > 1 ? 1 : count) - 1;
    }
    static constexpr bool retry(Size rows, Size available, bool first_pass) {
        return available && rows > available && first_pass;
    }
};

constexpr Size max_rows = 50, max_characters = 500;
constexpr Size no_space = ~Size{};

// Keep the last separator on the line. Without one the first character
// that overflowed is tried again on the next line.
struct LineBreak {
    Size keep, retry;
};
constexpr LineBreak wrap(Size length, Size space) {
    const auto keep = space == no_space ? length - 1 : space + 1;
    return {keep, length - keep};
}

// A break may put one or more characters back in the input. Counting
// only a nonempty final line avoids an extra row after a newline.
struct LineCursor {
    Size input = 0, row = 0, length = 0, space = no_space;
    constexpr bool full() const { return row == max_rows || length == max_characters; }
    constexpr Size count() const { return row + (length != 0); }
    constexpr void new_line() {
        ++row;
        length = 0;
        space = no_space;
    }
    constexpr LineBreak overflow() {
        const auto split = wrap(length, space);
        input -= split.retry;
        new_line();
        return split;
    }
};

constexpr bool contains(Size offset, Size start, Size length) {
    return std::int32_t(offset) >= std::int32_t(start) && std::int32_t(offset) < std::int32_t(start + length);
}

// The search yields absolute character offsets. As lines are measured,
// resolve each endpoint once, then retain its local column for hit testing.
struct Endpoint {
    static constexpr Size missing = ~Size{};
    Size offset, row = missing;
    constexpr bool found() const { return row != missing; }
    constexpr bool resolve(Size line, Size start, Size length) {
        if (found() || !contains(offset, start, length)) return false;
        row = line;
        offset -= start;
        return true;
    }
};
struct Occurrence {
    Endpoint first, last;
    constexpr Occurrence(Size start, Size length) : first{start}, last{start + length - 1} {}
};
} // namespace cm::engine::linked_text
