#pragma once
#include "table.hpp"
#include <array>

namespace cm::engine::key_nation {
// A seed is a request to the game's civil date constructor, including
// its nearest-weekday adjustment. Calendar months run from zero.
enum class Month : std::uint8_t { Jan, Feb, Mar, Apr, May, Jun, Jul, Aug, Sep, Oct, Nov, Dec };
struct Boundary {
    unsigned day;
    Month month;
    int weekday = -1;
    bool next_year = false;
    constexpr std::uint16_t year(std::uint16_t current) const { return std::uint16_t(current + unsigned(next_year)); }
};
struct Schedule {
    Boundary opening, closing;
    // The first two rows have no changeover date. Every other changeover
    // is computed against a common non-leap year, even in a leap season.
    Boundary changeover{};
    bool split_year = true;
    static constexpr unsigned reference_year = 2001;
    constexpr bool has_changeover() const { return changeover.day != 0; }
};

namespace detail {
using enum Month;
constexpr Schedule split(Boundary a, Boundary b, Boundary changeover = {20, Jun}) {
    return {a, b, changeover, true};
}
constexpr Schedule annual(Boundary a, Boundary b, Boundary changeover) {
    return {a, b, changeover, false};
}
constexpr Schedule july{{1, Jul}, {1, Jul}};
constexpr Schedule june = split({23, Jun}, {20, May}, {21, Jun});
constexpr Schedule february = split({1, Jul}, {1, Jul}, {21, Feb});
constexpr auto seasons = std::to_array<Schedule>({
    july,
    july,
    june,
    june,                                                       // Europe
    february,                                                   // North America
    split({1, Jul}, {1, Jul}, {21, Dec}),                       // South America
    february,                                                   // Asia
    split({1, Jul}, {1, Jul}, {21, Jul}),                       // Oceania
    split({9, Aug}, {19, Jul}, {1, Aug}),                       // Argentina
    split({2, Oct}, {10, Jun}, {1, Aug}),                       // Australia
    split({7, Aug, 5}, {1, Jun}),                               // Belgium
    annual({18, Jan, -1, true}, {14, Dec, -1, true}, {1, Jan}), // Brazil
    split({24, Jul, 5}, {28, May}),                             // Croatia
    split({27, Jul, 6}, {14, Jun}),                             // Denmark
    split({10, Aug, 5}, {31, May}),                             // England
    annual({29, Apr, 5, true}, {12, Nov, -1, true}, {27, Dec}), // Finland
    split({9, Aug, 5}, {24, May}),                              // France
    split({29, Jul, 5}, {26, May}),                             // Germany
    split({15, Aug, 5}, {21, May}),                             // Greece
    split({16, Aug, 5}, {7, Jun}),                              // Netherlands
    split({1, Aug, 6}, {20, May, 6}),                           // Ireland
    split({25, Aug, 6}, {8, Jun}),                              // Italy
    // Japan advances the opening only. The closing still uses the current year.
    annual({6, Mar, 5, true}, {28, Nov}, {25, Jan}),
    split({12, Aug, 5}, {8, May}),                              // Northern Ireland
    annual({12, Apr, 6, true}, {31, Oct, -1, true}, {27, Nov}), // Norway
    split({17, Jul, 5}, {5, Jun}),                              // Poland
    split({25, Aug, 6}, {8, Jun}),                              // Portugal
    annual({25, Mar, 5, true}, {12, Nov, 6, true}, {27, Dec}),  // Russia
    split({2, Aug, 5}, {24, May}),                              // Scotland
    split({1, Sep, 6}, {14, Jun}),                              // Spain
    annual({6, Apr, 6, true}, {26, Oct, -1, true}, {27, Dec}),  // Sweden
    split({8, Aug, 6}, {21, May}),                              // Turkey
    annual({22, Mar, 5, true}, {6, Jan, -1, true}, {20, Feb}),  // USA
    split({19, Aug, 5}, {6, May}),                              // Wales
});
static_assert(seasons.size() == count);
} // namespace detail
constexpr const Schedule& schedule(unsigned row) {
    return detail::seasons[row];
}
} // namespace cm::engine::key_nation
