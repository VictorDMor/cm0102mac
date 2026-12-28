#include "input.hpp"
#include "compat/match_attendance/demand.hpp"
#include "routine_check.hpp"
#include "rule_fixes.hpp"
#include <string_view>

namespace cm::checks::attendance {
constexpr Word sqrt_descriptor = fixture + 0x1b00, sqrt_service = fixture + 0x1b10;

void fixture_distances() {
    auto state = input(calculate_entry);
    guest::Cpu c(*state);
    populate(c);
    const owner::Fixture match{c, game};
    // Move the match to a third city. Each club travels to the venue.
    constexpr Word neutral = locations + 2 * 56;
    const auto place = [&](Word address, double lat, double lon) {
        c.put_f64(address, lat);
        c.put_f64(address + 8, lon);
    };
    place(locations, -22.848, -43.29);
    place(locations + 56, -3.102, -60.022);
    place(neutral, -19.917, -43.938);
    require(match.travel_km(true) == 0., "Local match");
    c.put32(venue + 0x10, neutral);
    require(std::lround(match.travel_km(true).value()) == 333 &&
            std::lround(match.travel_km(false).value()) == 2558, "Trips to neutral venue");
    place(neutral, 0., 0.);
    require(!match.travel_km(true) && !match.travel_km(false), "Missing venue coordinates");
    c.put32(home_ground + 0x10, neutral);
    require(match.travel_km(true) == 0., "Same city record without coordinates");
    c.put32(away_ground + 0x10, 0);
    c.put32(venue + 0x10, locations);
    require(!match.travel_km(false), "Missing city");
    c.put32(home + 0x3c, 0);
    require(!match.travel_km(true) && c.u32(cursor) == samples && c.u32(salt) == 513,
            "A distance lookup must not draw substitute cities");
}

// Keep both travel calls and the final draw live. Supply only the competition
// queries and the imported square root for this controlled league fixture.
bool services(State& s) {
    guest::Cpu c(s);
    switch (s.pc) {
    case 0x10494d20: case 0x104abf40: case 0x10459b50:
        c.set(3, 0);
        break;
    case sqrt_service:
        c.set_f(1, std::sqrt(c.f(1)));
        break;
    default: return false;
    }
    c.finish();
    return true;
}

using City = cm::engine::match::CityCoordinates;
constexpr City belo_horizonte{-19.917, -43.938}, rio{-22.848, -43.29}, manaus{-3.102, -60.022};
enum class Scenario { normal, neutral, rivalry, missing_city };

void check(City ground, City visitors, int adjustment, Word expected, bool reference, Scenario scenario) {
    auto state = input(calculate_entry);
    guest::Cpu c(*state);
    populate(c);
    c.put32(toc - 0x7f18, sqrt_descriptor);
    c.put32(sqrt_descriptor, sqrt_service);
    c.put32(sqrt_descriptor + 4, toc);
    c.put16(division + 0x18, 10);
    c.put32(venue + 4, 40000);
    for (Word club : {home, away}) c.put16(club + 0x1ec, 5000);
    c.put32(home + 8, 12000);
    c.put32(away + 8, 8000);
    c.put32(away + 12, 2000);
    c.put_f64(locations, ground.latitude);
    c.put_f64(locations + 8, ground.longitude);
    c.put_f64(locations + 56, visitors.latitude);
    c.put_f64(locations + 64, visitors.longitude);
    Word hosts = 12000, draws = 1;
    if (scenario == Scenario::neutral) {
        c.put32(home_ground + 0x10, locations + 112);
        c.put_f64(locations + 112, rio.latitude);
        c.put_f64(locations + 120, rio.longitude);
        hosts = !reference && rule_fixes_enabled() ? 6081 : 1800;
    } else if (scenario == Scenario::rivalry) {
        c.put32(away + 0x74, home);
    } else if (scenario == Scenario::missing_city) {
        // Force the substitute draw to select a real, distant city. It must
        // still use B18 in play, never the kilometre curve for a made-up trip.
        c.put32(away_ground + 0x10, 0);
        c.put32(cells, locations + 56);
        c.put32(cells + 4, 1);
        draws = 2;
    }
    c.put8(nation + 0x11c, adjustment);
    c.put32(salt, 0);
    c.put16(samples + 2 * draws, 27);

    auto& routes = match_attendance_diagnostics(*state);
    routes.original = reference;
    run_until(*state, return_sentinel);
    const auto& calls = reference ? routes.original_calls : routes.calls;
    require(calls[0] == 1 && calls[2] == 2, "Expected attendance and both trips");
    require(c.u32(result + 8) == expected, "Visitors from latitude " + std::to_string(visitors.latitude) +
            ": expected " + std::to_string(expected) + ", got " + std::to_string(c.u32(result + 8)));
    require(c.u32(result + 4) == hosts && c.r(3) == hosts + expected - 27 && c.u32(result) == c.r(3),
            "Home allocation or total changed");
    require(c.u32(cursor) == samples + 2 * draws && c.u32(salt) == 0, "Unexpected attendance draws");
}
} // namespace cm::checks::attendance

int main(int argc, char** argv) try {
    using namespace cm::checks::attendance;
    require(argc == 2, "Expected a rule mode");
    const bool corrected = std::string_view(argv[1]) == "corrected";
    require(corrected || std::string_view(argv[1]) == "original", "Unknown rule mode");
    require(rule_fixes_enabled() == corrected, "Unexpected rule mode");
    fixture_distances();
    dispatch_probe = services;
    const auto trip = [corrected](City ground, City visitors, int adjustment, Word original, Word fixed,
                                  Scenario scenario = Scenario::normal) {
        check(ground, visitors, adjustment, original, true, scenario);
        check(ground, visitors, adjustment, corrected ? fixed : original, false, scenario);
    };
    // Missing coordinates retain B18, including the country adjustment.
    trip({}, {3.75, 0.}, 0, 1250, 1250);
    trip({}, {3.75, 0.}, 2, 750, 750);
    trip({}, {7.5, 0.}, 0, 750, 750);
    trip({}, {15., 0.}, 0, 5000, 750);
    // Belo Horizonte, changing only the visiting club's city.
    trip(belo_horizonte, {-21.758, -43.35}, 2, 750, 3217);
    trip(belo_horizonte, rio, 2, 750, 2534);
    trip(belo_horizonte, {-23.531, -46.753}, 2, 750, 1868);
    trip(belo_horizonte, {-25.713, -49.482}, 2, 750, 1048);
    trip(belo_horizonte, {-30.037, -51.222}, 2, 750, 575);
    trip(belo_horizonte, {-8.031, -34.525}, 2, 750, 415);
    trip(belo_horizonte, {-3.781, -38.591}, 2, 891, 341);
    trip(belo_horizonte, manaus, 2, 2455, 205);
    trip(belo_horizonte, manaus, 0, 6000, 205);
    trip(belo_horizonte, manaus, 2, 2455, 205, Scenario::neutral);
    trip(belo_horizonte, rio, 2, 1012, 3420, Scenario::rivalry);
    trip(belo_horizonte, manaus, 2, 2455, 750, Scenario::missing_city);
    dispatch_probe = nullptr;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
