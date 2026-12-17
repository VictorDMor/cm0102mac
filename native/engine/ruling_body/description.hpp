#pragma once
#include <cstdint>

namespace cm::engine::ruling_body {
// Reports shared by several bodies are described by the first named
// body. Four empty entries leave the report unrestricted.
struct Issuer {
    std::int8_t index;
    constexpr bool other(std::int8_t body) const { return index != -1 && index != body; }
};

struct Description {
    enum class Kind { one_match, matches, days };
    Kind kind;
    int remaining;
    static constexpr Description games(std::int8_t limit, std::int8_t served) {
        int remaining = limit - served;
        return {remaining == 1 ? Kind::one_match : Kind::matches, remaining};
    }
    // The text uses the returned interval's years as 365-day blocks.
    // This is distinct from checking whether a ban has expired.
    static constexpr Description days(std::int16_t limit, std::int16_t day, std::uint16_t years) {
        return {Kind::days, limit - (day + 365 * years)};
    }
};
} // namespace cm::engine::ruling_body
