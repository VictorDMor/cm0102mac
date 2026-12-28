#pragma once
#include "draw.hpp"
#include "travel.hpp"

namespace cm::aot::match_attendance {
struct Club {
    const guest::Cpu& c;
    Word address;
    Int reputation() const { return c.i16(address + 0x1ec); }
    Word division() const { return c.u32(address + 0x30); }
    Word stadium() const { return c.u32(address + 0x3c); }
    Int average() const { return c.i32(address + 8); }
    Int minimum() const { return c.i32(address + 12); }
    Int bound(Int demand) const {
        const auto maximum = c.i32(address + 16);
        return rules::club_bounds(demand, demand > maximum ? 0 : minimum(), maximum);
    }
    bool rival(Word other) const {
        for (Word slot : {0x74, 0x78, 0x7c})
            if (c.u32(address + slot) == other) return true;
        return false;
    }
};

struct Fixture {
    const guest::Cpu& c;
    Word address;
    Word competition() const { return c.u32(address + 0x14); }
    Word venue() const { return c.u32(address + 0x18); }
    Club club(bool home) const { return {c, c.u32(address + (home ? 0x1c : 0x20))}; }
    int kind() const { return c.i8(address + 0x3a); }
    int round() const { return c.i16(address + 0x30); }
    int secondary() const { return c.i16(address + 0x32); }
    bool shared() const { return c.i8(address + 0x3c) != 0; }

    // Look up the actual grounds. The original attendance routine may draw
    // substitute cities, which cannot establish a real trip length.
    [[nodiscard]] std::optional<double> travel_km(bool home) const {
        if (!address) return std::nullopt;
        const auto team = club(home);
        if (!team.address) return std::nullopt;
        const auto origin = City::at_stadium(c, team.stadium());
        return origin.distance_km_to(City::at_stadium(c, venue()));
    }
};

// 0x104b0b90. r3 manager, r4 fixture, r5 optional three-word result.
// r3 returns the adjusted total. The other two words keep the allocations
// before the last draw. A null fixture returns the TOC default untouched.
// Preserve the 0xd0 frame and conversion slots across stats, travel and RNG
// calls, including when a service stops or a later output word faults.
class Demand : public Call {
    guest::Frame frame;
    const Word manager, output;
    const Fixture game;
    Draws draws;
    const Word cities, city_count, statistics, competitions, friendlies, pool;
    double factor(Word offset) const { return c.f64(pool + offset); }
    Word local(Word offset) const { return frame.at(offset); }
    Word competition_row(Word competition) const {
        return c.u32(c.u32(competitions) + 4 * c.u32(competition));
    }
    Int truncate(double value, Word offset = 0x58, unsigned reg = 0) {
        convert(reg, offset, value);
        return c.i32(local(offset + 4));
    }
    double extra_interest(const rules::Interest& interest) {
        c.set(3, c.u32(friendlies));
        invoke(0x10494d20, 0x104b0ce4);
        if (std::int8_t(c.r(3)) || !c.u32(competitions)) return 0;
        c.set(4, game.competition());
        if (!competition_row(c.r(4))) return 0;
        c.set(3, c.u32(statistics));
        if (!c.r(3)) return 0;
        invoke(0x104abf40, 0x104b0d20);
        if (std::int8_t(c.r(3))) return 0;
        const auto row = competition_row(game.competition());
        if (c.u8(row + 0x43) == 2) return 0;
        const auto previous = c.i16(row + 0x3c);
        const auto current = c.i16(game.address + 0x34);
        integer(0x68, Word(std::int8_t(current - previous)));
        return interest.change(current, previous);
    }
    double weight(bool home, int own, int opponent) {
        const Word offset = home ? 0 : 8;
        c.set({{17, home ? 0u : 1u}, {20, offset}});
        const Word at = local(0x38 + offset);
        const rules::Interest interest{
            factor(0), factor(8), factor(0x10), factor(0x18), factor(0x28), factor(0x30), factor(0x38),
            factor(0x40), factor(0x48), factor(0x50), factor(0x58), factor(0x60), factor(0x68),
            factor(0x70), factor(0x78), factor(0x80), factor(0x88)};
        const auto competition = game.competition();
        c.set(4, competition);
        const int reputation = competition ? c.i16(competition + 0x18) : 0;
        if (competition) {
            integer(0x68, Word(reputation));
            c.set(5, local(0x38));
        }
        c.put_f64(at, interest.initial(reputation, game.kind()));
        const auto change = extra_interest(interest);
        const double base = c.f64(at) + change;
        if (rules::Interest::use_ratio(own, opponent)) {
            integer(home ? 0x68 : 0x60, Word(opponent));
            integer(home ? 0x60 : 0x68, Word(own));
        }
        const auto club = game.club(home);
        const auto division = club.division();
        const int strength = division ? c.i16(division + 0x18) : 0;
        if (strength) integer(0x60, Word(strength));
        const auto kind = game.kind();
        const double relative = interest.relative(base, own, opponent, strength, kind);
        const double adjusted = interest.apply_floors(relative, kind, game.round(), game.secondary(),
                                                       club.reputation(), home);
        c.set(4, Word(kind));
        c.put_f64(at, adjusted);
        return adjusted;
    }

    // A missing city consumes a draw only if the city table has a nonzero
    // count. The game samples the stadium, home and away in that order.
    Word city(Word stadium, unsigned slot, unsigned temporary, Word refill, Word correction) {
        const auto known = City::at_stadium(c, stadium).address;
        if (known) return known;
        const Int count = c.i32(city_count);
        c.set(slot, Word(count));
        Int index = 0;
        if (count) {
            const auto previous = c.u32(draws.cursor);
            draws.advance(refill, previous + 2);
            if (random::scaled(count)) {
                const Draws::Slots storage = slot == 17 ? Draws::Slots{0x60, 0x68, 0x58} :
                                                          Draws::Slots{0x58, 0x60, 0x68};
                auto base = draws.scaled(count, pool, storage, true);
                c.set(temporary, base);
                invoke(draw_entry, correction);
                index = draws.combine(count, base, Int(c.r(3)));
            } else index = draws.small(count);
        }
        c.set(temporary, Word(index));
        return c.u32(cities) + Word(index) * 0x38;
    }

    Int home_form(Word row, Int count) {
        const auto strength = c.i16(game.competition() + 0x18);
        rules::Form form{c.i32(row + 0x1c), c.i32(row + 0x44), c.i32(row + 0x30), c.i32(row + 0x58)};
        Word adjusted = Word(count) + Word(strength * form.multiplier(strength));
        const auto previous_group = c.u8(row + 0x77);
        if (previous_group != c.u8(row + 0x78) && c.u8(row + 4) > 4) {
            rules::Position position{c.u8(row + 0x75), c.u8(row + 0x76), previous_group};
            Int shift = position.shift();
            if (position.discounted()) {
                integer(0x50, Word(shift));
                shift = truncate(factor(0xa8) * shift);
            }
            adjusted += Word(std::int16_t(shift)) * Word(strength * position.multiplier());
        }
        return Int(adjusted);
    }

    // Keep both guest calls (including the sqrt import and frame effects).
    // Only genuine trips replace the legacy country divisor and turnout
    // floors. Local supporters already have full participation.
    double travel_factor(bool home, double weight, Word ground, Word origin) {
        if (ground != origin && rule_fixes_enabled()) {
            if (const auto km = game.travel_km(home))
                return travel_rules(c, pool).factor_km(*km, weight, game.round(), game.kind());
        }
        return std::max(c.f(1), factor(0x98));
    }

    rules::Crowd by_distance(double home_weight, double away_weight) {
        const auto ground = city(game.venue(), 17, 18, 0x104b141c, 0x104b14e4);
        c.set(17, ground);
        const auto host = city(game.club(true).stadium(), 18, 19, 0x104b15b0, 0x104b1678);
        c.set(18, host);
        const auto visitors = city(game.club(false).stadium(), 15, 19, 0x104b173c, 0x104b1804);
        c.set(14, visitors);

        c.set_f(1, home_weight);
        c.set({{3, manager}, {4, game.address}, {5, ground}, {6, host}});
        invoke(travel_entry, 0x104b1888);
        const auto home_factor = travel_factor(true, home_weight, ground, host);
        const auto average = game.club(true).average();
        integer(0x58, Word(average));
        Int home = truncate(home_weight * (average * home_factor), 0x60);
        c.set(15, Word(home));
        c.set_f(31, away_weight);
        c.set_f(1, away_weight);
        c.set({{3, manager}, {4, game.address}, {5, ground}, {6, visitors}});
        invoke(travel_entry, 0x104b18f4);
        const auto away_factor = travel_factor(false, away_weight, ground, visitors);
        const auto away_club = game.club(false);
        const auto support = Word(away_club.average()) + Word(away_club.minimum());
        integer(0x68, support);
        Int away = truncate(away_weight * (away_factor * Int(support)) * factor(0xa0), 0x50);
        c.set(16, Word(away));
        const auto competition = game.competition();
        const auto club = game.club(true);
        if (competition && club.address && club.division() == competition) {
            const auto row = competition_row(competition);
            if (row && c.u32(row + 8)) {
                c.set({{3, c.u32(row + 8)}, {4, club.address}, {5, competition}});
                invoke(0x10459b50, 0x104b1998);
                if (c.r(3)) home = home_form(c.r(3), home);
            }
        }
        if (ground == host) home = game.club(true).bound(home);
        if (ground == visitors) away = game.club(false).bound(away);
        return {home, away};
    }

    rules::Crowd demand(double home_weight, double away_weight) {
        if (game.venue() && !game.shared()) return by_distance(home_weight, away_weight);
        const Int home = game.club(true).average(), away = game.club(false).average();
        integer(0x50, Word(home));
        integer(0x60, Word(away));
        return {truncate(home * home_weight, 0x58, 2), truncate(away * away_weight, 0x68)};
    }

    Int scaled(Int value, Word coefficient) {
        integer(0x50, Word(value));
        return truncate(factor(coefficient) * value);
    }

    void adjust(rules::Crowd& crowd) {
        const auto home = game.club(true), away = game.club(false);
        if (home.rival(away.address)) crowd.home = scaled(crowd.home, 0xb0);
        else if (home.stadium() && away.stadium() &&
                 City::at_stadium(c, home.stadium()).address == City::at_stadium(c, away.stadium()).address)
            crowd.home = scaled(crowd.home, 0xb8);
        if (away.rival(home.address)) crowd.away = scaled(crowd.away, 0xb8);
        if (!game.shared() && c.i8(game.address + 0x3b) != -1) {
            integer(0x50, Word(crowd.home));
            integer(0x60, Word(crowd.away));
            crowd.home = truncate(factor(0x70) * crowd.home, 0x58, 2);
            crowd.away = truncate(factor(0xc0) * crowd.away, 0x68);
        }

        const Word league = game.competition();
        if (league && home.address && home.division() == league && c.i8(home.address + 0x23e)) {
            const int strength = c.i16(league + 0x18);
            const auto minimum = rules::league_minimum(strength);
            if (crowd.home < minimum) crowd.home = minimum;
            else if (strength <= 4 && crowd.home > strength * 1500) {
                const Int excess = Int(Word(crowd.home) - Word(strength * 1500));
                integer(0x50, Word(excess));
                crowd.home = Int(Word(strength * 1500) + Word(truncate(factor(0xc8) * double(float(excess)))));
            }
        }
    }

    void allocate(rules::Crowd& crowd, int band, double home_weight) {
        const auto stadium = game.venue();
        if (stadium && c.i32(stadium + 4) < 1500) {
            // This repair is a write to the venue itself, even when both
            // demand estimates are zero. Both stores can be observed.
            c.put32(stadium + 4, Word(band * 1000));
            const auto current = game.venue();
            if (c.i32(current + 4) < 1500) c.put32(current + 4, 1500);
        }
        if (!crowd.total()) return fallback(crowd);
        const auto ground = game.venue();
        if (!ground) {
            crowd.home = std::min(crowd.home, 40000);
            crowd.away = std::min(crowd.away, 25000);
            return;
        }
        Int visitors;
        if (game.shared()) visitors = c.i32(ground + 4) / 2;
        else {
            const auto capacity = c.i32(ground + 4), average = game.club(false).average();
            integer(0x50, Word(average));
            for (const auto slot : {0x58, 0x60, 0x68}) integer(slot, Word(capacity));
            visitors = truncate(rules::visitor_allocation(capacity, average, home_weight,
                                                         factor(0xd0), factor(0x98)), 0x48);
        }
        crowd.limit(c.i32(ground + 4), visitors);
    }

    Word sample() {
        const Word at = c.u32(draws.cursor), add = c.u32(draws.salt);
        const Word value = c.u16(at);
        c.set({{5, at}, {4, add + value}});
        return add + value;
    }
    void fallback(rules::Crowd& crowd) {
        c.set({{15, Word(crowd.home)}, {16, Word(crowd.away)}});
        draws.advance(0x104b202c);
        const Word at = c.u32(draws.cursor), add = c.u32(draws.salt);
        const Word value = c.u16(at), sum = add + value;
        crowd.home = Int(sum) % 50 + 1;
        c.set({{7, at}, {6, value}, {5, sum}, {15, Word(crowd.home)}});
        draws.advance(0x104b2084, at + 2);
        crowd.away = Int(sample()) % 15 + 1;
    }
    Word final_count(const rules::Crowd& crowd) {
        c.set({{15, Word(crowd.home)}, {16, Word(crowd.away)}});
        draws.advance(0x104b20e4);
        const Word at = c.u32(draws.cursor), add = c.u32(draws.salt);
        const Word sum = c.u16(at) + add;
        c.set({{4, Word(Int(sum) < 0)}, {5, sum}, {6, at}});
        const auto count = Int(Word(crowd.total()) - Word(Int(sum) % 50));
        if (count >= 0) return Word(count);
        draws.advance(0x104b2144, at + 2);
        return Word(Int(sample()) % 150 + 45);
    }

public:
    Demand(State& state, SemanticDependencyDispatch* services)
        : Call(state, services), frame(c, calculate_entry, 0xd0, {.first_gpr = 14, .gpr_offset = -0x58, .first_fpr = 31}),
          manager(c.r(3)), output(c.r(5)), game{c, c.r(4)}, draws(*this), cities(c.toc(-0x7538)),
          city_count(c.toc(-0x7558)), statistics(c.toc(-0x7b34)), competitions(c.toc(-0x7b5c)),
          friendlies(c.toc(-0x7b54)), pool(c.toc(-0x46f0)) {}

    void run() {
        c.compare(0, Int(game.address), 0);
        if (!game.address) return finish(frame, c.toc(-0x3748));
        const auto home = rules::reputation_band(game.club(true).reputation());
        const auto away = rules::reputation_band(game.club(false).reputation());
        c.set({{6, 0x10624dd3}, {14, cities}, {15, city_count}, {16, manager}, {18, Word(away)},
               {19, local(0x38)}, {21, statistics}, {22, friendlies}, {23, draws.end}, {24, draws.first},
               {25, Word(home)}, {26, competitions}, {27, pool}, {28, game.address}, {29, output},
               {30, draws.salt}, {31, draws.cursor}});
        const auto host_weight = weight(true, home, away);
        const auto visitor_weight = weight(false, away, home);
        c.set({{17, 2}, {20, 16}});
        auto crowd = demand(host_weight, visitor_weight);
        adjust(crowd);
        allocate(crowd, home, host_weight);
        const auto attendance = final_count(crowd);
        c.compare_logical(0, output, 0);
        if (output) {
            c.put32(output, attendance);
            c.put32(output + 4, Word(crowd.home));
            c.put32(output + 8, Word(crowd.away));
        }
        finish(frame, attendance);
    }
};

inline void calculate(State& s, SemanticDependencyDispatch* services) {
    Demand(s, services).run();
}
} // namespace cm::aot::match_attendance
