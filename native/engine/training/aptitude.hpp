#pragma once
#include <cstdint>

namespace cm::engine::training {

enum class Aptitude { goalkeeper, defender, midfield, forward, left, centre, right, invalid };

// Only one position or side is accepted here. Combined masks are an
// error, even when every individual bit describes a valid position.
[[nodiscard]] constexpr Aptitude aptitude(std::int16_t requested) {
    using enum Aptitude;
    switch (requested) {
    case 1:
        return goalkeeper;
    case 2:
    case 4:
        return defender;
    case 8:
    case 16:
    case 32:
        return midfield;
    case 64:
        return forward;
    case 128:
        return left;
    case 512:
        return centre;
    case 2048:
        return right;
    default:
        return invalid;
    }
}

struct Ratings {
    int sum;
    unsigned count;
    [[nodiscard]] constexpr std::int8_t mean() const { return std::int8_t(sum / int(count)); }
};
template <class... Values> [[nodiscard]] constexpr Ratings ratings(Values... values) {
    static_assert(sizeof...(values) > 0);
    return {(int(std::int8_t(values)) + ...), sizeof...(values)};
}
} // namespace cm::engine::training
