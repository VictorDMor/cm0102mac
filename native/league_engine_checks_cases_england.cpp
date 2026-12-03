// The league engine checker's case lists, the English leagues' own: the outcomes their policies add to the shared lists (the
// December rounds chosen by the date, the prize news by the game's year, the playoff events with their output byte, the playoff
// places moved by an offset). The shared lists (league_engine_checks_cases*.cpp) run on the English series too.
#include "league_engine_checks_cases.hpp"
#include "season_competition_rules.hpp"

namespace cm::aot::league_engine_checks {
using namespace cases;

namespace {
constexpr std::uint32_t out_base = scratch_base + 0x6000, fixture = scratch_base + 0x30000, stats_record = scratch_base + 0x40000,
                        date_row = scratch_base + 0x8800, make_date = 0x107156f0, stats_row = 0x10459b50;
}

LEAGUE_ENGINE_CASES("england") {
    Emit emit{&cases};
    const Scenario& sc = scenario;
    const auto today = sc.toc(-0x7b80);
    for (const auto series : {english_second, english_third}) {
        const auto& info = world().series[series];
        if (!info.object) continue;
        const auto object = info.object;
        const auto calendar = [&](std::vector<Write> memory, std::vector<std::pair<std::uint32_t, std::uint32_t>> answers, const std::string& what) {
            emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, 0xffffffffu}, {5, out_base}, {6, out_base + 4}, {7, out_base + 8}},
                                                    .memory = std::move(memory), .answers = std::move(answers)}, what);
        };
        // The December block by the season's year: every weekday 1 December can fall on, leap years among them.
        for (std::uint32_t year = 1995; year <= 2012; ++year) calendar({w16(object + 0x40, year)}, {}, "stage -1 season " + num(year));
        // The pivot's distance from 1 December out of the seven blocks (the date's day-of-year answered): the assertion and the
        // fallback block, and each edge.
        for (const std::uint32_t doy : {0u, 1u, 300u, 330u, 331u, 333u, 334u, 335u, 336u, 337u, 338u, 339u, 340u, 0x7fffu, 0x8000u, 0xffffu})
            calendar({w16(date_row, doy)}, {{make_date, date_row}}, "stage -1 date answered day " + num(doy));

        // The season's relegation places the registry decides (EnglandRules::promotion.third_relegated for the Third; the Second keeps
        // its shipped four): the byte +0xc3 configure leaves equals the rule set's, with CM_ENGLISH_RULES_ORIGINAL (shipped: 1) and
        // without it (the cm0102 edition: 3). Checked on the original's and the rewrite's final state alike.
        const std::uint32_t relegated = series == english_third ? competition_rules(sc.s).england.promotion.third_relegated : 4u;
        const auto places = [object, relegated](State& s) { return std::uint32_t(s.memory.read<1>(object + 0xc3)) == relegated; };
        emit.add(series, Role::configure, {.registers = {{3, object}}, .memory = {w8(object + 0xc3, 0x77)}, .verify = places},
                 "relegation places " + num(relegated));
        emit.add(series, Role::new_season, {.registers = {{3, object}}, .memory = {w8(object + 0xc3, 0x77)}, .verify = places},
                 "relegation places " + num(relegated));

        // The prize news by the game's year (the halfword after the day at TOC -0x7b80's date).
        for (const std::uint32_t year : {0u, 1998u, 1999u, 2000u, 2001u, 0x7fffu, 0xffffu})
            emit.add(series, Role::collect_clubs, {.registers = {{3, object}}, .memory = {w16(today + 2, year)}}, "game year " + num(year));

        // club_event's playoff outcomes with a real output byte: each event, the stages the original treats alike, rows through the table
        // (a club found, then the walk going on after a club through a round).
        const auto rows = sc.r32(object + 0xb0);
        const unsigned clubs = info.clubs ? info.clubs : 1;
        for (const unsigned k : {0u, 2u, 3u, 5u, 6u, clubs - 1}) {
            if (!rows || k >= clubs) continue;
            const auto club = sc.r32(rows + k * 0x44);
            for (const std::uint32_t event : {0xffffffffu, 0u, 1u, 2u, 3u, 5u})
                for (const std::uint32_t stage : {0xffffffffu, 0u, 1u, 5u, 0x80u})
                    emit.add(series, Role::club_event, {.registers = {{3, object}, {4, club}, {5, event}, {6, stage}, {7, out_base + 0x20}, {8, fixture}},
                                                        .memory = {w8(out_base + 0x20, 0x5a)}},
                             "output row " + num(k) + " event " + num(event) + " stage " + num(stage));
        }
        // The same club twice in the table (the walk past a club through a round finds it again).
        if (rows && clubs > 4) {
            const auto club = sc.r32(rows + 2 * 0x44);
            for (const std::uint32_t event : {0u, 1u, 2u})
                emit.add(series, Role::club_event, {.registers = {{3, object}, {4, club}, {5, event}, {6, 0}, {7, out_base + 0x20}, {8, fixture}},
                                                    .memory = {w32(rows + 4 * 0x44, club)}}, "club twice event " + num(event));
        }

        // result_points: the bands and offsets around this league's playoff places.
        const auto first_club = rows ? (sc.r32(rows) - sc.global(-0x7be8)) / 0x248 : 0;
        const std::vector<std::pair<std::uint32_t, std::uint32_t>> stats = {{stats_row, stats_record}};
        for (const std::uint32_t kind : {0xffffffffu, 0u, 1u})
            for (const std::uint32_t a : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 0x100u + 2u})
                emit.add(series, Role::result_points, {.registers = {{3, object}, {4, first_club}, {5, kind}, {6, a}, {7, a}, {8, 9u - (a & 0xff) % 10}},
                                                       .answers = stats}, "kind " + num(kind) + " places " + num(a));
    }
}
}
