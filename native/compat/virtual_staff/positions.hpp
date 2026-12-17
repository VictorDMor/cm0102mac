#pragma once
#include "selection.hpp"
#include "engine/virtual_staff/positions.hpp"
#include "database_detail.hpp"

namespace cm::aot::virtual_staff {
inline constexpr std::array fields{database::player::goalkeeper, database::player::defender,
                                   database::player::sweeper,    database::player::defensive_midfielder,
                                   database::player::midfielder, database::player::attacking_midfielder,
                                   database::player::attacker,   database::player::left,
                                   database::player::right,      database::player::central};

inline void classify_position(State& s, SemanticDependencyDispatch*) {
    guest::Cpu c(s);
    s.step(0x10431260);
    c.set(3, c.u32(c.r(4) + database::person::player));
    const Word player = c.r(3);
    c.compare_logical(0, player, 0);
    using enum rules::Position;
    auto result = none;
    std::int32_t right = 0;
    if (player) {
        result = rules::classify([&](rules::Rating requested) -> std::int32_t {
            const auto value = c.i8(player + fields[std::size_t(requested)]);
            if (requested == rules::Rating::right)
                right = value;
            else {
                c.set(0, Word(value));
                c.compare(0, value, rules::natural);
            }
            return value;
        });
        // Two branchless side tests leave different arithmetic residues.
        if (result == right_back || result == centre_back) {
            c.set(4, Word(right));
            c.set(0, 0x80000000u + Word(right));
            s.wr<1>(guest::reg::xer_ca, result == centre_back);
        } else if (result == right_midfield || result == centre_midfield) {
            c.set(5, Word(right));
            c.set(4, right < 0 ? UINT32_MAX : 0);
            c.set(0, Word(right) - rules::natural);
            s.wr<1>(guest::reg::xer_ca, right < 0);
        }
    }
    c.set(3, Word(result));
    c.finish();
}

inline void assigned_squad(State& s, SemanticDependencyDispatch*) {
    constexpr Word squad = 0x98, national = 0x24, current = 0x20;
    guest::Cpu c(s);
    s.step(0x10430880);
    c.set(3, c.toc(-0x7be4));
    c.set({{7, 0}, {8, 0}, {5, 0}});
    c.set(3, c.u32(c.r(3)));
    const auto team = c.r(4);
    const auto staff = c.r(3);
    bool stale = false;
    const bool assigned = rules::assigned_squad([&](unsigned i, bool found) {
        s.step(0x104308e4);
        c.set({{5, i * 4}, {7, found}, {8, i}});
        c.compare(0, std::int32_t(i), rules::squad_places);
        c.set(0, squad + c.r(5));
        c.set(6, c.u32(team + c.r(0)));
        c.compare_logical(0, c.r(6), 0);
        if (!c.r(6)) return rules::Link::ordinary;
        c.set(0, c.u32(c.r(6)));
        c.compare(0, std::int32_t(c.r(0)), std::int32_t(staff));
        if (std::int32_t(c.r(0)) < std::int32_t(staff)) return rules::Link::ordinary;
        const auto matches = [&](Word offset) {
            c.set(0, c.u32(c.r(6) + offset));
            c.compare_logical(0, c.r(0), team);
            return c.r(0) == team;
        };
        if (matches(national) || matches(current)) return rules::Link::assigned;
        stale = true;
        return rules::Link::foreign;
    });
    if (!stale) {
        c.set({{5, rules::squad_places * 4}, {8, rules::squad_places}, {7, assigned}, {0, assigned}});
        c.compare(0, rules::squad_places, rules::squad_places);
    }
    c.set(3, assigned);
    c.finish();
}
} // namespace cm::aot::virtual_staff
