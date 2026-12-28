#pragma once
#include "city.hpp"
#include <span>
#include <string_view>
#include <utility>

namespace cm::engine::match::attendance::places {
struct Place {
    std::string_view country, name;
    CityCoordinates coordinates;
    constexpr auto key() const { return std::pair{country, name}; }
};

#include "attendance_places.inc"

// B20. Only reviewed errors can override a populated record. In particular,
// a place approved to fill a blank must never overwrite a supplied position.
inline CityCoordinates resolve(std::string_view country, std::string_view name, CityCoordinates stored) {
    const bool blank = stored.latitude == 0. && stored.longitude == 0.;
    if (!blank && !stored.known()) return stored;
    const std::span<const Place> list = blank ? std::span<const Place>{missing} : std::span<const Place>{misplaced};
    const auto key = std::pair{country, name};
    const auto it = std::lower_bound(list.begin(), list.end(), key,
                                     [](const Place& place, auto needle) { return place.key() < needle; });
    if (it == list.end() || it->key() != key) return stored;
    if (blank || *stored.distance_km_to(it->coordinates) >= 100.) return it->coordinates;
    return stored;
}
} // namespace cm::engine::match::attendance::places
