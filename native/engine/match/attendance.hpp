#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace cm::engine::match::attendance {

using Count = std::int32_t;
struct Crowd {
    Count home, away;

    [[nodiscard]] constexpr Count total() const {
        return Count(std::uint32_t(home) + std::uint32_t(away));
    }
    constexpr void limit(Count capacity, Count visitors) {
        home = std::min(home, Count(std::uint32_t(capacity) - std::uint32_t(visitors)));
        away = std::min(away, visitors);
    }
};

// Distances use the two coordinates supplied by the stadium manager.
// The caller provides the square root service and the live coefficients.
struct Travel {
    enum class Curve { original, stop_at_range };
    double special_scale, range, high_interest, max_interest, slope;
    double special_floor, domestic_floor, minimum;
    Curve curve;

    [[nodiscard]] static double squared(double dx, double dy) {
        return std::fma(dy, dy, dx * dx);
    }

    struct Result {
        double factor, raw, last_floor;
        bool domestic = false;
    };
    [[nodiscard]] double effective_distance(double distance, int round, int kind) const {
        return round == 160 && kind == 5 ? distance * special_scale : distance;
    }
    // Each accepted floor ends the search. In particular, a high
    // interest floor can override the special event and country tests.
    [[nodiscard]] std::optional<double> event_floor(double value, double interest, int kind) const {
        if (interest > high_interest) {
            const double floor = -std::fma(slope, max_interest - interest, -1.0);
            if (value < floor) return floor;
        }
        if (kind == 10 && value < special_floor) return special_floor;
        return std::nullopt;
    }

    // B19. Known trips use a common curve across countries. The linear
    // term shapes short trips and the quadratic term reduces long trips.
    [[nodiscard]] double factor_km(double km, double interest, int round, int kind) const {
        const double distance = effective_distance(km, round, kind);
        const double long_trip = distance / 600.;
        const double value = 1. / (1. + distance / 500. + long_trip * long_trip);
        return event_floor(value, interest, kind).value_or(value);
    }

    [[nodiscard]] Result factor(double distance, double interest, int nation_adjustment, bool shared,
                                int round, int kind, const auto& same_country) const {
        distance = effective_distance(distance, round, kind);
        auto value = 1.0 - distance / range;
        if (!shared) {
            // B18. Beyond the range the original squares a negative number,
            // increasing demand again. Let the existing floors take over.
            if (curve == Curve::stop_at_range && value < 0.) value = 0.;
            value *= value;
        }
        if (distance > 0 && nation_adjustment > 0) {
            const double n = nation_adjustment + 1;
            value /= n * n;
        }
        if (auto floor = event_floor(value, interest, kind)) return {*floor, value, *floor};
        if (value < domestic_floor && same_country()) return {domestic_floor, value, domestic_floor, true};
        return {value < minimum ? minimum : value, value, minimum};
    }
};

constexpr int reputation_band(int reputation) {
    return std::max(1, int(std::int8_t(reputation / 500)));
}

struct Interest {
    double base, bonus, lower, upper, attractive, popular, fallback;
    double major, regular, middle, small_club, large_club, modest, strong, outsider, exhibition, minimum;

    [[nodiscard]] double initial(int reputation, int kind) const {
        const double weight = std::max(double(reputation), base);
        return kind == 6 || kind == 8 || kind == 10 ? weight + bonus : weight;
    }
    [[nodiscard]] double change(int current, int previous) const {
        return std::clamp(double(std::int8_t(current - previous)), lower, upper);
    }
    [[nodiscard]] static constexpr bool use_ratio(int own, int opponent) {
        return own < 15 || own < opponent;
    }
    [[nodiscard]] double relative(double value, int own, int opponent, int division, int kind) const {
        // The division of the two bands is rounded to single before
        // multiplying the double-precision competition weight.
        if (use_ratio(own, opponent)) value *= double(float(double(opponent) / own));
        if (opponent > 17) value *= attractive;
        if (opponent > 12 && own < 14) value *= popular;
        return value / (division ? division : kind == 10 ? upper : fallback);
    }

    // The two round identifiers have different roles. A type 8 fixture
    // gets a preliminary floor and still goes through the general tests.
    [[nodiscard]] double apply_floors(double value, int kind, int round, int secondary, int reputation,
                                      bool home) const {
        if (kind == 8) {
            if (round == 150) value = std::max(value, reputation < 5750 ? major : regular);
            else if (round == 130 && value < middle)
                value = std::max(value, reputation < 5750 ? small_club : large_club);
            else value = std::max(value, reputation < 4250 ? modest : reputation < 5750 ? popular : strong);
        }
        if ((kind == 6 || kind == 5) && round == 150)
            return std::max(value, reputation < 4250 ? major : regular);
        if (kind == 6) return std::max(value, round == 130 ? middle : popular);
        if (kind == 5 && secondary == 160)
            return std::max(value, home && reputation < 4250 ? outsider : middle);
        if (kind == 10) return std::max(value, popular);
        if (kind == 9) return std::max(value, exhibition);
        return std::max(value, minimum);
    }
};

struct Form {
    Count first, second, third, fourth;

    [[nodiscard]] constexpr int multiplier(int reputation) const {
        if (first > 1) {
            if (first < 4 || reputation < 12) return 50;
            return first < 7 ? 100 : 150;
        }
        if (second > 2) return second < 4 || reputation < 12 ? 25 : 50;
        if (third > 2) return -25;
        return fourth > 3 ? -10 : 0;
    }
};

struct Position {
    int previous, current, previous_group;
    [[nodiscard]] constexpr bool discounted() const {
        return previous < 4 && previous <= current && current >= 4;
    }
    [[nodiscard]] constexpr int shift() const {
        if (previous < 4 && previous <= current && current < 4) return current == 1 ? 4 : 2;
        return previous - current;
    }
    [[nodiscard]] constexpr int multiplier() const { return previous < 4 && previous_group == 1 ? 25 : 15; }
};

constexpr Count club_bounds(Count value, Count minimum, Count maximum) {
    return value > maximum ? maximum : std::max(value, minimum);
}

constexpr Count league_minimum(int reputation) {
    if (reputation > 12) return 6000 + (reputation - 12) * 2000;
    if (reputation > 8) return 3000 + (reputation - 8) * 750;
    if (reputation > 4) return 1000 + (reputation - 4) * 500;
    return reputation * 250;
}

[[nodiscard]] inline double visitor_allocation(Count capacity, Count away_average, double home_weight,
                                                double lower, double upper) {
    const double spare = -std::fma(home_weight, double(away_average), -double(capacity));
    return std::max(lower * capacity, std::min(spare, upper * capacity));
}

} // namespace cm::engine::match::attendance
