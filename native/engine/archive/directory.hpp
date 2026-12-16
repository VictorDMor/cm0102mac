#pragma once
#include <cstdint>

namespace cm::engine::archive {

inline constexpr std::uint32_t signature_size = 8, entry_size = 264;
inline constexpr std::uint32_t legacy_capacity = 250, capacity = 1000;
inline constexpr std::uint32_t directory_size = signature_size + capacity * entry_size;
inline constexpr std::uint8_t plain = 3, compressed = 4, invalid_kind = 20;
constexpr bool supported(std::uint8_t format) {
    return format == plain || format == compressed;
}

inline constexpr std::uint32_t name_size = 256;
static_assert(entry_size == 8 + name_size);

struct Lookup {
    std::uint32_t index;
    bool found;
};

template <class Directory> Lookup locate(Directory& directory) {
    std::uint32_t i = 0;
    while (std::int32_t(i) < std::int32_t(directory.count(i))) {
        if (directory.same_name(i)) return {i, true};
        ++i;
    }
    return {i, false};
}

// The physical directory holds 1000 entries. The append path keeps the
// final slot unused and tests the current signed count, even after a search.
constexpr bool can_append(std::uint32_t count) {
    return std::int32_t(count) < std::int32_t(capacity - 1);
}

// Versions 1 and 2 use the smaller table. Conversion changes the live
// version immediately, even when the directory read subsequently fails.
// The two tests read the version separately because a write can be observed.
template <class Input> bool read_directory(Input& input) {
    if (!input.signature()) return false;
    bool legacy = false;
    if (input.version_is(1)) {
        legacy = true;
        input.set_version(plain);
    }
    if (input.version_is(2)) {
        legacy = true;
        input.set_version(compressed);
    }
    // A nonzero short read still counts as success.
    return input.entries(legacy ? legacy_capacity : capacity);
}

} // namespace cm::engine::archive
