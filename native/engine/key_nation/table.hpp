#pragma once
#include <cstdint>
namespace cm::engine::key_nation {
inline constexpr int count = 34;
inline constexpr int international = 1, default_region = 3, unknown_nation = 4;
constexpr bool eligible(std::uint8_t flags, bool require_league) {
    return flags && (!require_league || (flags & 2));
}
inline constexpr unsigned early_cutoff = 60;
struct Ending {
    unsigned year, digit;
};
constexpr Ending ending(std::uint16_t year) {
    const auto next = unsigned(year) + 1;
    return {next, next % 10};
}
constexpr bool follows_previous_season(bool split_year, unsigned changeover) {
    return split_year || changeover < early_cutoff;
}

} // namespace cm::engine::key_nation
