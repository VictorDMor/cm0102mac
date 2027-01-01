#include "attendance.hpp"
#include "attendance_places.hpp"
#include <limits>
#include <stdexcept>

using namespace cm::engine::match::attendance;

static_assert(reputation_band(-1) == 1 && reputation_band(499) == 1 && reputation_band(999) == 1);
static_assert(reputation_band(1000) == 2 && reputation_band(10000) == 20);
static_assert(league_minimum(4) == 1000 && league_minimum(5) == 1500);
static_assert(league_minimum(8) == 3000 && league_minimum(9) == 3750);
static_assert(league_minimum(12) == 6000 && league_minimum(13) == 8000);
static_assert(Form{3, 8, 0, 0}.multiplier(15) == 50 && Form{7, 2, 0, 0}.multiplier(12) == 150);
static_assert(Form{7, 2, 0, 0}.multiplier(11) == 50 && Form{1, 0, 3, 0}.multiplier(12) == -25);
static_assert(Position{2, 2, 1}.shift() == 2 && Position{3, 4, 1}.discounted());
// The original tests the maximum first. An inverted pair in the 2001
// database makes one extra supporter reduce this intermediate result.
static_assert(club_bounds(1000, 8000, 1000) == 8000 && club_bounds(1001, 8000, 1000) == 1000);
static_assert(club_bounds(500, 300, 400) == 400 && club_bounds(10, 300, 400) == 300);

static void city_distances() {
    using cm::engine::match::CityCoordinates;
    const auto check = [](CityCoordinates a, CityCoordinates b, double expected) {
        const auto distance = a.distance_km_to(b);
        if (!distance || !std::isfinite(*distance) || std::abs(*distance - expected) > .01 ||
            distance != b.distance_km_to(a))
            throw std::logic_error("Great-circle distance in kilometres");
    };
    check({10., 30.}, {10., 30.}, 0.);
    check({0., 179.}, {0., -179.}, 222.39);
    check({0., -180.}, {0., 180.}, 0.);
    check({60., 0.}, {60., 1.}, 55.60);
    check({0., -90.}, {0., 90.}, 20015.09);
    check({-19.917, -43.938}, {-22.848, -43.290}, 332.74);
    check({-19.917, -43.938}, {-3.102, -60.022}, 2557.63);
    for (CityCoordinates missing : {CityCoordinates{0., 0.}, {91., 1.}, {1., -181.},
                                    {std::numeric_limits<double>::quiet_NaN(), 1.},
                                    {1., std::numeric_limits<double>::infinity()}}) {
        if (missing.distance_km_to({1., 2.}) || CityCoordinates{1., 2.}.distance_km_to(missing))
            throw std::logic_error("Invalid coordinates produced a distance");
    }
}

static void reviewed_places() {
    using namespace places;
    using cm::engine::match::CityCoordinates;
    for (auto list : {std::span<const Place>{missing}, std::span<const Place>{misplaced}}) {
        for (std::size_t i = 0; i < list.size(); ++i) {
            const auto& p = list[i];
            if ((i && list[i - 1].key() >= p.key()) || !p.coordinates.known() || p.country.empty() ||
                p.name.empty() || p.name.size() > 25 || p.name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789")
                != std::string_view::npos)
                throw std::logic_error("Invalid or ambiguous attendance place");
            const CityCoordinates old = list.data() == missing ? CityCoordinates{} : CityCoordinates{-80., 0.};
            const auto hit = resolve(p.country, p.name, old);
            if (hit.latitude != p.coordinates.latitude || hit.longitude != p.coordinates.longitude)
                throw std::logic_error("Attendance place not reachable");
        }
    }
    if (resolve("BO", "santacruz", {}).latitude != -17.78629 ||
        resolve("CL", "santacruz", {}).latitude != -34.63881 ||
        resolve("AR", "santacruz", {}).known() || resolve("BR", "maringasp", {}).known() ||
        resolve("CO", "cali", {0., 1.}).longitude != 1. ||
        resolve("CO", "cali", {91., 0.}).known() ||
        resolve("PT", "matosinhos", {41.18, -8.7}).longitude != -8.7 ||
        resolve("PT", "matosinhos", {41.184, 8.701}).longitude != -8.68908)
        throw std::logic_error("Attendance place country, homonym or stored coordinate");
}

int main() {
    city_distances();
    reviewed_places();
    const Travel travel{.5, 7.5, 14., 20., .15, .2, .05, .03, Travel::Curve::original};
    const auto foreign = [] { return false; };
    const auto domestic = [] { return true; };
    if (travel.squared(3, 4) != 25 || travel.factor(7.5, 4, 1, false, 150, 0, domestic).factor != .05 ||
        travel.factor(7.5, 4, 1, false, 150, 0, foreign).factor != .03 ||
        travel.factor(7.5, 4, 1, false, 150, 10, foreign).factor != .2 ||
        travel.factor(7.5, 20, 1, false, 150, 10, foreign).factor != 1 ||
        travel.factor(7.5, 4, 0, false, 160, 5, domestic).factor != .25)
        throw std::logic_error("Travel floors or squared distance");
    auto fixed = travel;
    fixed.curve = Travel::Curve::stop_at_range;
    if (fixed.factor_km(0., 4, 0, 0) != 1. ||
        fixed.factor_km(2000., 4, 160, 5) != fixed.factor_km(1000., 4, 0, 0) ||
        fixed.factor_km(3000., 4, 0, 10) != .2 ||
        fixed.factor_km(3000., 20, 0, 10) != 1.)
        throw std::logic_error("Kilometre curve lost local, round or event rules");
    double last = 1.;
    for (int km = 1; km <= 20016; ++km) {
        const auto next = fixed.factor_km(km, 4, 0, 0);
        if (!(next > 0. && next < last)) throw std::logic_error("Travel demand must decrease with kilometres");
        last = next;
    }
    for (int adjustment : {-1, 0, 1, 2, 127}) {
        double previous = 1.;
        for (int step = 0; step <= 2400; ++step) {
            const double distance = step / 8.;
            const auto before = travel.factor(distance, 4, adjustment, false, 150, 0, foreign);
            const auto after = fixed.factor(distance, 4, adjustment, false, 150, 0, foreign);
            if (after.factor > previous || (distance <= travel.range && after.factor != before.factor) ||
                (distance >= travel.range && (after.raw != 0. || after.factor != travel.minimum)))
                throw std::logic_error("Travel demand increased or changed inside the original range");
            previous = after.factor;
        }
    }
    if (travel.factor(15, 4, 0, false, 150, 0, foreign).raw != 1. ||
        fixed.factor(15, 4, 0, true, 150, 0, foreign).raw != -1. ||
        fixed.factor(22.5, 4, 0, false, 150, 0, domestic).factor != .05 ||
        fixed.factor(22.5, 4, 0, false, 150, 10, foreign).factor != .2 ||
        fixed.factor(22.5, 20, 0, false, 150, 10, foreign).factor != 1. ||
        fixed.factor(9, 4, 0, false, 160, 5, domestic).raw != travel.factor(9, 4, 0, false, 160, 5, domestic).raw ||
        fixed.factor(22.5, 4, 0, false, 160, 5, domestic).raw != 0.)
        throw std::logic_error("Travel curve, special distance scaling or attendance floors");
    const Interest interest{1., 2., -6., 5., 1.1, 1.25, 20., 3.5, 2.75, 2.5, 3., 2.25, 1.75, 1.05, 3.25, .8, .1};
    if (interest.initial(0, 6) != 3 || interest.change(130, 1) != -6 || interest.change(30, 1) != 5 ||
        interest.apply_floors(.01, 8, 150, 0, 5749, true) != 3.5 ||
        interest.apply_floors(.01, 8, 150, 0, 5750, true) != 2.75 ||
        interest.apply_floors(.01, 5, 0, 160, 4000, true) != 3.25 ||
        interest.apply_floors(.01, 5, 0, 160, 4000, false) != 2.5 ||
        interest.relative(12., 15, 10, 12, 0) != 1.)
        throw std::logic_error("Attendance weights");
    Crowd crowd{50000, 8000};
    crowd.limit(40000, 5000);
    if (crowd.home != 35000 || crowd.away != 5000 || crowd.total() != 40000 ||
        visitor_allocation(40000, 38000, 1., .05, .15) != 2000 ||
        visitor_allocation(40000, 30000, 1., .05, .15) != 6000 ||
        visitor_allocation(40000, 36000, 1., .05, .15) != 4000)
        throw std::logic_error("Capacity allocation");
}
