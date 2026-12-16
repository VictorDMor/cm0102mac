#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace cm::engine::archive {

inline constexpr std::uint32_t buffer_size = 200'000;
inline constexpr std::uint8_t literal_limit = 0x80;
inline constexpr std::uint32_t longest_run = 0xff - literal_limit;
constexpr bool is_literal(std::uint8_t byte) {
    return byte <= literal_limit;
}
constexpr std::uint32_t repetitions(std::uint8_t code) {
    return code - literal_limit;
}
constexpr std::uint8_t marker(std::uint32_t count) {
    return std::uint8_t(count + literal_limit);
}

// The encoded stream keeps the last run pending across write calls. The
// value itself must be escaped even for one byte in the marker range.
constexpr bool needs_marker(std::uint32_t count, std::uint8_t value) {
    return std::int32_t(count) > 1 || !is_literal(value);
}
constexpr bool can_extend(std::uint32_t count) {
    return std::int32_t(count + literal_limit) < 0xff;
}

struct Decoded {
    std::size_t consumed = 0, produced = 0;
    // Preserve the last repeated byte even if subsequent literals reset the run.
    std::uint8_t value = 0;
    std::uint32_t last_used = 0, pending_length = 0;
};

// Start at a token boundary, with disjoint input and output. A marker
// without its value remains in the input for the stream refill path.
// When the output fills exactly at the end of a run, retain both counters
// until the following read, just as for a partially consumed run.
inline Decoded decode(std::span<const std::uint8_t> input, std::span<std::uint8_t> output) {
    Decoded result;
    while (result.consumed < input.size() && result.produced < output.size()) {
        const auto byte = input[result.consumed];
        if (is_literal(byte)) {
            output[result.produced++] = byte;
            ++result.consumed;
            continue;
        }
        if (result.consumed + 1 == input.size()) break;
        const auto count = repetitions(byte);
        result.value = input[result.consumed + 1];
        result.consumed += 2;
        result.last_used = std::min<std::size_t>(count, output.size() - result.produced);
        std::memset(output.data() + result.produced, result.value, result.last_used);
        result.produced += result.last_used;
        if (result.produced == output.size()) result.pending_length = count;
    }
    return result;
}
} // namespace cm::engine::archive
