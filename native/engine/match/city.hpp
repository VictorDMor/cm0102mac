#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

namespace cm::engine::match {

struct CityCoordinates {
    double latitude, longitude; // decimal degrees

    [[nodiscard]] constexpr bool known() const {
        // The city database uses the pair (0, 0) for missing coordinates.
        // A city may lie on the equator or the prime meridian.
        return latitude >= -90. && latitude <= 90. && longitude >= -180. && longitude <= 180. &&
               (latitude != 0. || longitude != 0.);
    }

    [[nodiscard]] std::optional<double> distance_km_to(CityCoordinates other) const {
        if (!known() || !other.known()) return std::nullopt;
        constexpr double radius_km = 6371.;
        constexpr double radians = std::numbers::pi / 180.;
        const double dlat = (latitude - other.latitude) * radians;
        const double dlon = std::remainder(longitude - other.longitude, 360.) * radians;
        // Haversine gives the shorter great-circle arc, including across the date line.
        const double x = std::sin(dlat * .5), y = std::sin(dlon * .5);
        const double h = x * x + std::cos(latitude * radians) * std::cos(other.latitude * radians) * y * y;
        const double a = std::clamp(h, 0., 1.);
        return 2. * radius_km * std::atan2(std::sqrt(a), std::sqrt(1. - a));
    }
};

} // namespace cm::engine::match
