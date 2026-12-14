#pragma once

#include <algorithm>
#include <cstdint>

namespace cm::engine::match::draw {

constexpr bool scaled(std::int32_t limit) { return limit > 65535 || limit < -65535; }

// The pool adds its sample and salt as a wrapping word. The remainder is
// signed, then negated for a negative bound. A unit bound always gives
// zero, including INT_MIN / -1 where a signed C++ division would overflow.
[[nodiscard]] constexpr std::int32_t bounded(std::uint32_t sum, std::int32_t limit) {
    if (limit == 0 || limit == -1) return 0;
    const auto remainder = std::int32_t(sum) % limit;
    return limit < 0 ? -remainder : remainder;
}

[[nodiscard]] constexpr std::int32_t residue(std::uint32_t sum) {
    return std::int32_t(sum) % 65535;
}

// A large bound uses one scaled sample and a recursive correction. The
// tenfold product wraps *before* division, so this bound always fits the
// small arm and can be zero even when the original limit is nonzero.
[[nodiscard]] constexpr std::int32_t correction_limit(std::int32_t limit) {
    return std::int32_t(std::uint32_t(limit) * 10) / 65535;
}

[[nodiscard]] constexpr std::int32_t corrected(std::int32_t limit, std::uint32_t base, std::int32_t extra) {
    const auto tenth = std::int32_t(std::uint32_t(extra) + 5) / 10;
    const auto result = std::int32_t(base + std::uint32_t(tenth));
    return std::min(result, std::int32_t(std::uint32_t(limit) - 1));
}

}  // namespace cm::engine::match::draw
