#pragma once
#include "call.hpp"
#include "geography.hpp"
#include "rule_fixes.hpp"

namespace cm::aot::match_attendance {
struct City {
    const guest::Cpu& c;
    Word address;

    static City at_stadium(const guest::Cpu& c, Word stadium) {
        return {c, stadium ? c.u32(stadium + 0x10) : 0};
    }
    double latitude() const { return c.f64(address); }
    double longitude() const { return c.f64(address + 8); }

    [[nodiscard]] engine::match::CityCoordinates position() const {
        const engine::match::CityCoordinates raw{latitude(), longitude()};
        return rule_fixes_enabled() ? geography::position(c, address, raw) : raw;
    }

    [[nodiscard]] std::optional<double> distance_km_to(City other) const {
        if (!address || !other.address) return std::nullopt;
        if (address == other.address) return 0.;
        return position().distance_km_to(other.position());
    }
};

inline rules::Travel travel_rules(const guest::Cpu& c, Word pool) {
    using Curve = rules::Travel::Curve;
    return {c.f64(pool + 0xa0), c.f64(pool + 0xe0), c.f64(pool + 0xe8), c.f64(pool + 0x38),
            c.f64(pool + 0x98), c.f64(pool + 0xc8), c.f64(pool + 0xd0), c.f64(pool + 0xf0),
            rule_fixes_enabled() ? Curve::stop_at_range : Curve::original};
}

// 0x104b2730. r4 fixture, r5/r6 cities, f1 interest -> f1 factor.
// No draws. The sqrt import saves r2 in the 0x60 frame. Restore it only
// on return. The coordinate products round once at the multiply-add.
inline void travel(State& s, SemanticDependencyDispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    guest::Frame frame(c, travel_entry, 0x60, {.first_gpr = 30, .first_fpr = 30});
    const Word fixture = c.r(4), pool = c.toc(-0x46f0);
    const City origin{c, c.r(5)}, destination{c, c.r(6)};
    const double interest = c.f(1);
    const auto away = c.u32(fixture + 0x20);
    const double x = origin.latitude();
    const Word nation = c.u32(away + 0x2c);
    const double dx = x - destination.latitude();
    const Int penalty = c.i8(nation + 0x11c);
    const double y = origin.longitude();
    const double other_y = destination.longitude();
    call.integer(0x38, Word(penalty));
    c.set({{30, fixture}, {31, pool}, {3, Word(penalty) ^ 0x80000000u}});
    c.set_f(30, penalty);
    c.set_f(31, interest);
    c.set_f(1, rules::Travel::squared(dx, y - other_y));
    call.invoke(0x10780fd8, 0x104b27a8); // sqrt
    c.set(2, c.u32(frame.at(0x14)));

    const auto factors = travel_rules(c, pool);
    const auto round = c.i16(fixture + 0x30);
    const auto kind = c.u8(fixture + 0x3a);
    const auto shared = c.i8(fixture + 0x3c) != 0;
    const auto result = factors.factor(c.f(1), interest, penalty, shared, round, kind, [&] {
        const auto home_club = c.u32(fixture + 0x1c), away_club = c.u32(fixture + 0x20);
        c.set(3, away_club);
        c.set(4, c.u32(home_club + 0x2c));
        const auto visitor = c.u32(away_club + 0x2c);
        c.compare_logical(0, c.r(4), visitor);
        return c.r(4) == visitor;
    });
    // The final comparison concerns the raw factor, before clamping.
    if (!result.domestic) call.compare(result.raw, result.last_floor);
    c.set_f(1, result.factor);
    frame.leave();
    c.finish();
}
} // namespace cm::aot::match_attendance
