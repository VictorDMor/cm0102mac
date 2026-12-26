#pragma once
#include "compat/match_attendance/draw.hpp"
#include "compat/match_attendance/travel.hpp"
#include "semantic_io_checks.hpp"
#include <array>

namespace cm::checks::attendance {
using namespace cm::semantic_io_checks;
namespace owner = cm::aot::match_attendance;
using owner::Word;
using owner::Int;
using owner::travel_entry;
using owner::draw_entry;
using owner::calculate_entry;
constexpr Word game = fixture + 0x100, home = fixture + 0x200, away = fixture + 0x500;
constexpr Word venue = fixture + 0x800, nation = fixture + 0x900, other = fixture + 0xb00;
constexpr Word locations = fixture + 0xd00, pool = fixture + 0x1000, samples = fixture + 0x1300;
constexpr Word salt = fixture + 0x1400, cursor = salt + 4, end = salt + 8;
constexpr Word division = fixture + 0x1500, competition = fixture + 0x1600, rows = fixture + 0x1700;
constexpr Word form = fixture + 0x1800, result = fixture + 0x1900, cells = fixture + 0x1a00;
constexpr std::array coefficients{1., 2., -6., 5., 0., 1.1, 1.25, 20., 3.5, 2.75, 2.5, 3., 2.25,
                                  1.75, 1.05, 3.25, .8, .1, 65535., .15, .5, .25, 1.5, 1.35, .85,
                                  .2, .05, 4503601774854144., 7.5, 14., .03};

inline auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x2000);
    s->memory.map(toc - 0x8000, 0x8000);
    s->memory.map(stack - 0x400, 0x500);
    s->pc = entry;
    s->budget = 30000;
    guest::Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) {
        c.set(i, 0x8123ee00u + 37 * i);
        c.set_f(i, -7. + i * .5);
    }
    c.set({{1, stack}, {2, toc}, {3, fixture}, {4, game}, {5, result}});
    c.set_lr(return_sentinel);
    for (unsigned i = 0; i < coefficients.size(); ++i) c.put_f64(pool + 8 * i, coefficients[i]);
    c.put32(toc - 0x46f0, pool);
    c.put32(toc - 0x7b90, salt);
    c.put32(toc - 0x7b8c, samples);
    c.put32(toc - 0x7b88, end);
    c.put32(toc - 0x7b84, cursor);
    c.put32(salt, 513);
    c.put32(cursor, samples);
    c.put32(end, samples + 200);
    for (unsigned i = 0; i <= 100; ++i) c.put16(samples + 2 * i, 1777 * i + 137);
    c.put32(game + 0x1c, home);
    c.put32(game + 0x20, away);
    c.put32(home + 0x2c, nation);
    c.put32(away + 0x2c, nation);
    if (entry == travel_entry) c.set({{5, locations}, {6, locations + 56}});
    return s;
}

constexpr Word home_ground = fixture + 0x840, away_ground = fixture + 0x880;
inline void populate(guest::Cpu& c) {
    c.put32(toc - 0x3748, 0x2468);
    for (auto [offset, slot, value] : {
             std::array<Word, 3>{0x7538, cells, locations}, {0x7558, cells + 4, 3},
             {0x7b34, cells + 8, fixture + 12}, {0x7b5c, cells + 12, rows},
             {0x7b54, cells + 16, fixture + 20}, {0x742c, cells + 20, fixture}}) {
        c.put32(toc - offset, slot);
        c.put32(slot, value);
    }
    c.put32(game + 0x14, division);
    c.put32(game + 0x18, venue);
    c.put32(game + 0x1c, home);
    c.put32(game + 0x20, away);
    c.put16(game + 0x34, 8);
    c.put8(game + 0x3b, 0xff);
    c.put32(division, 0);
    c.put16(division + 0x18, 14);
    c.put32(rows, competition);
    c.put32(competition + 8, fixture + 80);
    c.put16(competition + 0x3c, 8);
    c.put32(venue + 4, 31000);
    c.put32(venue + 0x10, locations);
    c.put32(home_ground + 0x10, locations);
    c.put32(away_ground + 0x10, locations + 56);
    c.put_f64(locations + 56, 1.5);
    c.put32(home + 0x3c, home_ground);
    c.put32(away + 0x3c, away_ground);
    c.put16(home + 0x1ec, 6250);
    c.put16(away + 0x1ec, 7100);
    for (auto club : {home, away}) {
        c.put32(club + 8, 13700);
        c.put32(club + 12, 3500);
        c.put32(club + 16, 38000);
        c.put32(club + 0x30, division);
    }
}
} // namespace cm::checks::attendance
