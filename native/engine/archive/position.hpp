#pragma once
#include <cstdint>

namespace cm::engine::archive {

struct Extent {
    std::uint32_t start, length;
    constexpr std::uint32_t end() const { return start + length; }
    // The original accepts the first byte but rejects the address just
    // past the last byte. Both comparisons use signed 32-bit addresses.
    constexpr bool contains(std::uint32_t target) const {
        return std::int32_t(target) < std::int32_t(end()) && std::int32_t(target) >= std::int32_t(start);
    }
};

inline constexpr std::uint32_t seek_failure = 0xffffffffu;

// Even an unknown origin goes through the ordinary range check, with an
// absolute target of zero. A stream callback can change the selected entry.
template <class Cursor> std::uint32_t seek(Cursor& cursor, std::uint32_t origin, std::uint32_t offset) {
    std::uint32_t target = 0;
    switch (origin) {
    case 0:
        target = cursor.start() + offset;
        break;
    case 1:
        target = cursor.current() + offset;
        break;
    case 2:
        target = cursor.end() + offset;
        break;
    }
    const auto extent = cursor.bounds(target);
    if (!extent.contains(target)) return seek_failure;
    if (!cursor.select(target - extent.start)) return cursor.move(target);

    // A compressed seek starts the stream at the entry and discards
    // one byte per iteration. The read can itself advance the position.
    cursor.rewind();
    for (std::uint32_t i = 0; std::int32_t(i) < std::int32_t(cursor.position(i)); ++i) cursor.discard();
    return 0;
}

} // namespace cm::engine::archive
