#pragma once
#include "engine/key_nation/schedule.hpp"

namespace cm::engine::setup {
// Order in the calendar table, including the international and club regions.
enum class Row : unsigned {
    worldCup,
    internationals,
    worldClubs,
    europe,
    northAmerica,
    southAmerica,
    asia,
    oceania,
    argentina,
    australia,
    belgium,
    brazil,
    croatia,
    denmark,
    england,
    finland,
    france,
    germany,
    greece,
    netherlands,
    ireland,
    italy,
    japan,
    northernIreland,
    norway,
    poland,
    portugal,
    russia,
    scotland,
    spain,
    sweden,
    turkey,
    usa,
    wales
};

// These are the dates written by the competition constructors. The earlier
// KEY_NATION seeds are overwritten before the game creates the final dates.
struct Season {
    key_nation::Boundary opening, closing, changeover;
    unsigned competitions;
    unsigned extended = 0;
};
namespace detail {
using enum key_nation::Month;
inline constexpr auto seasons = std::to_array<Season>({
    {{1, Jul, 5}, {1, Jul, 5}, {25, Jul}, 7},             // World Cup
    {{1, Jul, 5}, {1, Jul, 5}, {15, Aug}, 8},             // Other internationals
    {{1, Jul, 5}, {1, Jul, 5}, {20, Jun}, 3},             // World club competitions
    {{23, Jun}, {20, May, 5}, {21, Jun}, 4},              // Europe
    {{1, Jul, 5}, {1, Jul, 5}, {21, Feb}, 2},             // North America
    {{1, Jul, 5}, {1, Jul, 5}, {10, Jan}, 2},             // South America
    {{1, Jul, 5}, {1, Jul, 5}, {28, Aug}, 3},             // Asia
    {{1, Jul, 5}, {1, Jul, 5}, {21, Jul}, 1},             // Oceania
    {{23, Aug, 5}, {19, Jul, 6, true}, {1, Aug}, 2},      // Argentina
    {{2, Oct, 5}, {10, Jun, 5, true}, {20, Jul}, 1},      // Australia
    {{3, Aug, 5}, {1, Jun, 6, true}, {20, Jun}, 5},       // Belgium
    {{18, Jan, 6}, {14, Dec, 6}, {12, Jan}, 17},          // Brazil
    {{24, Jul, 5}, {14, May, 5, true}, {20, Jun}, 4},     // Croatia
    {{27, Jul, 6}, {14, Jun, 6, true}, {20, Jun}, 4},     // Denmark
    {{10, Aug, 5}, {24, May, 5, true}, {20, Jun}, 8, 10}, // England
    {{29, Apr, 5}, {12, Nov, 6, true}, {27, Dec}, 3},     // Finland
    {{9, Aug, 5}, {24, May, 5, true}, {20, Jun}, 6},      // France
    {{10, Aug, 5}, {14, Jun, 5, true}, {20, Jun}, 4, 5},  // Germany
    {{15, Aug, 5}, {21, May, 5, true}, {20, Jun}, 4},     // Greece
    {{16, Aug, 5}, {7, Jun, 5, true}, {20, Jun}, 4},      // Netherlands
    {{1, Aug, 6}, {23, Apr, 6, true}, {20, Jun}, 8},      // Ireland
    {{6, Sep, 6}, {8, Jun, 6, true}, {20, Jun}, 8, 11},   // Italy
    {{14, Mar, 5}, {28, Nov, 5}, {25, Jan}, 5},           // Japan
    {{12, Aug, 5}, {5, May, 5, true}, {20, Jun}, 5},      // Northern Ireland
    {{12, Apr, 6}, {31, Oct, 6, true}, {27, Nov}, 3},     // Norway
    {{17, Jul, 5}, {27, May, 5, true}, {20, Jun}, 5},     // Poland
    {{25, Aug, 6}, {8, Jun, 6, true}, {20, Jun}, 4, 5},   // Portugal
    {{25, Mar, 5}, {12, Nov, 6}, {27, Dec}, 3},           // Russia
    {{2, Aug, 5}, {24, May, 5, true}, {20, Jun}, 7},      // Scotland
    {{1, Sep, 6}, {14, Jun, 5, true}, {20, Jun}, 4, 5},   // Spain
    {{6, Apr, 6}, {26, Oct, 6}, {27, Dec}, 3, 4},         // Sweden
    {{8, Aug, 6}, {21, May, 6, true}, {20, Jun}, 4},      // Turkey
    {{22, Mar, 5}, {6, Jan, 2, true}, {20, Feb}, 3},      // USA
    {{19, Aug, 5}, {6, May, 5, true}, {20, Jun}, 4},      // Wales
});
static_assert(seasons.size() == key_nation::count && seasons.size() == unsigned(Row::wales) + 1);
} // namespace detail
constexpr const Season& season(Row row) {
    return detail::seasons[unsigned(row)];
}
} // namespace cm::engine::setup
