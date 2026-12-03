// The league engine checker's case lists, part 3: the tables and the per-fixture and per-club routines (stage_calendar, preset_fixtures,
// club_event, describe_fixture, result_points, prepare_moves, daily_update, the sorts and the A-only passes and news) for the seven
// series. Clubs, fixtures and stages are the league objects' own (their entry rows at +0xb0, 0x44 bytes each, +0 the club's index);
// a fixture the routine reads (club_event's last argument holds the two clubs at +0x1c and +0x20) is built in the scratch area from
// the rows' real clubs. States after the season's set-up and after stage advances come from `setup`.
#include "league_engine_checks_cases.hpp"

namespace cm::aot::league_engine_checks {
using namespace cases;

namespace {
constexpr std::uint32_t out_base = scratch_base + 0x4000, text_out = scratch_base + 0x20000, fixture = scratch_base + 0x30000,
                        given_date = scratch_base + 0x8000;
constexpr std::uint32_t fixture_manager_name = 0x104aab30, news_enabled = 0x102cdbf0, stats_record = scratch_base + 0x40000;
// The club (a pointer into the club table) of entry row `k` (rows are 0x44 bytes at +0xb0; +0 the club), from the state the checker starts in.
std::uint32_t row_club(const Scenario& sc, std::uint32_t object, unsigned k) {
    const auto rows = sc.r32(object + 0xb0);
    return rows ? sc.r32(rows + k * 0x44) : 0;
}
// The index of a club row of the club table (what describe_fixture and result_points take).
std::uint32_t club_index(const Scenario& sc, std::uint32_t club) { return (club - sc.global(-0x7be8)) / 0x248; }
}

LEAGUE_ENGINE_CASES("tables") {
    Emit emit{&cases};
    const Scenario& sc = scenario;
    const auto today = sc.toc(-0x7b80);
    const auto day = sc.u16(today), year_of_today = sc.u16(today + 2);
    for (unsigned n = 0; n < series_count; ++n) {
        const auto series = series_at(n);
        const auto& info = world().series[n];
        if (!info.object) continue;
        const auto object = info.object;
        const unsigned clubs = info.clubs ? info.clubs : 1;
        const auto states = {std::make_pair(std::string("live"), std::function<void(State&)>(nullptr)),
                             std::make_pair(std::string("after new_season"), after_new_season(series)),
                             std::make_pair(std::string("after 2 advances"), after_advances(series, 2))};

        // stage_calendar(this, stage, &rounds, &second, &flag): the stages the series has (-1 the whole season, 0, and 1 for the C series),
        // one past the end and beyond (the assertion), a null flag pointer, other years, a failed allocation.
        for (const std::uint32_t stage : {0xffffffffu, 0u, 1u, 2u, 3u, 0xfffffffeu, 127u, 0xffffff80u})
            emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, stage}, {5, out_base}, {6, out_base + 4}, {7, out_base + 8}}},
                     "stage " + num(stage));
        for (const std::uint32_t stage : {0xffffffffu, 0u, 1u, 2u})
            emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, stage}, {5, out_base}, {6, out_base + 4}, {7, 0}}},
                     "stage " + num(stage) + " no flag pointer");
        for (const std::uint32_t stage : {0xffffffffu, 0u, 1u})
            emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, stage}, {5, out_base}, {6, out_base + 4}, {7, out_base + 8}},
                                                    .memory = joined(pattern(out_base, 16), {w16(object + 0x40, 1999)})}, "stage " + num(stage) + " year 1999, leftover outputs");
        for (const std::uint32_t y : {0u, 0x7fffu, 0xffffu})
            emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, 0xffffffffu}, {5, out_base}, {6, out_base + 4}, {7, out_base + 8}},
                                                    .memory = {w16(object + 0x40, y)}}, "stage -1 year " + num(y));
        for (const std::uint32_t stage : {0xffffffffu, 0u, 1u})
            emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, stage}, {5, out_base}, {6, out_base + 4}, {7, out_base + 8}},
                                                    .answers = {{new_block, 0}}}, "stage " + num(stage) + " allocation fails");
        emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, 0xffffffffu}, {5, out_base}, {6, out_base + 4}, {7, out_base + 8}},
                                                .setup = after_new_season(series)}, "stage -1 after new_season");

        // preset_fixtures(this): every fixture by club name (the fixture manager 0x104aab30, answered or run), in each state, with the
        // club names unfound, the club count changed, an allocation failing.
        for (const auto& [name, setup] : states)
            emit.add(series, Role::preset_fixtures, {.registers = {{3, object}}, .setup = setup}, name);
        for (const std::uint32_t answer : {0u, 1u})
            emit.add(series, Role::preset_fixtures, {.registers = {{3, object}}, .answers = {{fixture_manager_name, answer}}}, "fixture manager answers " + num(answer));
        for (const std::uint32_t count : {0u, 1u, 0x12u, 0x14u})
            emit.add(series, Role::preset_fixtures, {.registers = {{3, object}}, .memory = {w16(object + 0x3e, count)}}, "club count " + num(count));
        for (const unsigned nth : {1u, 2u})
            emit.add(series, Role::preset_fixtures, {.registers = {{3, object}}, .nth_answers = {{new_block, nth, 0}}}, "allocation " + num(nth) + " fails");

        // club_event(this, club, kind, stage, extra, fixture): the club of row k with the fixture holding the clubs of the rows around
        // it, and a fixture that names neither.
        for (const unsigned k : {0u, 1u, clubs / 2, clubs - 1}) {
            if (k >= clubs) continue;
            const auto club = row_club(sc, object, k);
            const auto before = row_club(sc, object, k ? k - 1 : 0), after = row_club(sc, object, k + 1 < clubs ? k + 1 : k);
            const auto matching = std::vector<Write>{w32(fixture + 0x1c, before), w32(fixture + 0x20, after)};
            const auto unrelated = std::vector<Write>{w32(fixture + 0x1c, 0xfffe), w32(fixture + 0x20, 0xfffd)};
            for (const auto& [kind, stage] : {std::make_pair(1u, 0u), {1u, 1u}, {1u, 0xffffffffu}, {0xffffffffu, 0u}, {0u, 0u}, {2u, 0u}, {0u, 0xffffffffu}, {0xffffffffu, 1u}}) {
                const auto what = "club row " + num(k) + " kind " + num(kind) + " stage " + num(stage);
                emit.add(series, Role::club_event, {.registers = {{3, object}, {4, club}, {5, kind}, {6, stage}, {7, 0}, {8, fixture}}, .memory = matching}, what + " fixture around");
                emit.add(series, Role::club_event, {.registers = {{3, object}, {4, club}, {5, kind}, {6, stage}, {7, 1}, {8, fixture}}, .memory = unrelated}, what + " fixture unrelated");
            }
            emit.add(series, Role::club_event, {.registers = {{3, object}, {4, club}, {5, 1}, {6, 0}, {7, 0}, {8, fixture}}, .memory = matching,
                                                .setup = after_new_season(series)}, "club row " + num(k) + " after new_season");
        }

        // describe_fixture(this, club, kind, stage, ..., pass (r9), [sp+0x3b] byte, [sp+0x3f] form, [sp+0x40] output): the texts of a club's
        // fate (the C series' own wordings for the promotion and relegation pairs, the base's for the rest).
        const auto sp = sc.sp();
        for (const unsigned k : {0u, 1u, clubs - 1}) {
            const auto club = club_index(sc, row_club(sc, object, k));
            for (const auto& [kind, stage] : {std::make_pair(1u, 0u), {0xffffffffu, 1u}, {0u, 0u}, {1u, 1u}, {2u, 2u}, {0xffffffffu, 0u}, {3u, 0u}})
                for (const std::uint32_t form : {0u, 1u}) {
                    const auto memory = std::vector<Write>{{1, sp + 0x3b, 0x55}, {1, sp + 0x3f, form}, {4, sp + 0x40, text_out}, {4, text_out, 0}, {4, text_out + 4, 0}};
                    emit.add(series, Role::describe_fixture, {.registers = {{3, object}, {4, club}, {5, kind}, {6, stage}, {8, 0}, {9, 0x77}}, .memory = memory},
                             "club " + num(club) + " kind " + num(kind) + " stage " + num(stage) + " form " + num(form));
                }
        }

        // result_points(this, club, kind, adjust, a, b): the three places the original rewrites a result's points. The stats record the club's
        // row is found through (COMP_STATS 0x10459b50 on this+8; the career's statistics hold no rows before the season) is answered with a
        // zeroed record in the scratch area, which the routine writes at +0x76..+0x78 (compared as memory): every kind against the thresholds
        // 2, 6, 14, 18 of the two points values, with other adjustments, and the lookup finding nothing (a null record: the original faults
        // on both sides, and that is counted apart).
        const auto first_club = club_index(sc, row_club(sc, object, 0)), last_club = club_index(sc, row_club(sc, object, clubs - 1));
        const std::vector<std::pair<std::uint32_t, std::uint32_t>> stats_row = {{0x10459b50, stats_record}};
        for (const std::uint32_t kind : {0xffffffffu, 0u, 1u, 2u})
            for (const std::uint32_t a : {0u, 1u, 2u, 3u, 5u, 6u, 13u, 14u, 17u, 18u, 19u})
                for (const std::uint32_t b : {0u, 2u, 5u, 6u, 13u, 17u, 18u})
                    emit.add(series, Role::result_points, {.registers = {{3, object}, {4, first_club}, {5, kind}, {6, 4}, {7, a}, {8, b}}, .answers = stats_row},
                             "kind " + num(kind) + " points " + num(a) + "," + num(b));
        for (const std::uint32_t adjust : {0u, 0xffu, 0x7fu, 0x80u})
            emit.add(series, Role::result_points, {.registers = {{3, object}, {4, last_club}, {5, 0}, {6, adjust}, {7, 3}, {8, 3}}, .answers = stats_row}, "kind 0 adjust " + num(adjust));
        emit.add(series, Role::result_points, {.registers = {{3, object}, {4, first_club}, {5, 0}, {6, 4}, {7, 3}, {8, 3}}, .memory = pattern(stats_record, 0x90), .answers = stats_row},
                 "leftover bytes in the record");

        // prepare_moves (C1/A, C1/B): the entry rows' clubs get their promotion and relegation marks; states and a changed row.
        for (const auto& [name, setup] : states)
            emit.add(series, Role::prepare_moves, {.registers = {{3, object}}, .setup = setup}, name);
        for (const std::uint32_t count : {0u, 1u, 5u})
            emit.add(series, Role::prepare_moves, {.registers = {{3, object}}, .memory = {w16(object + 0x3e, count)}}, "club count " + num(count));

        // daily_update (A, B): the date given (today, a scratch date a day later and a year on, impossible ones), active or not, in each state.
        const auto dates = {std::make_pair(day, year_of_today), std::make_pair(day + 1, year_of_today), std::make_pair(day, year_of_today + 1),
                            std::make_pair(0u, year_of_today), std::make_pair(366u, 2000u), std::make_pair(0xffffu, 0xffffu)};
        for (const auto& [name, setup] : states)
            for (const std::uint32_t active : {1u, 0u})
                for (const auto& [d, y] : dates)
                    emit.add(series, Role::daily_update, {.registers = {{3, object}, {4, given_date}, {5, active}}, .memory = {w16(given_date, d), w16(given_date + 2, y)}, .setup = setup},
                             name + " active " + num(active) + " date " + num(d) + "/" + num(y));
        emit.add(series, Role::daily_update, {.registers = {{3, object}, {4, today}, {5, 1}}}, "today's own date");
        emit.add(series, Role::daily_update, {.registers = {{3, object}, {4, given_date}, {5, 1}}, .memory = {w16(given_date, day), w16(given_date + 2, year_of_today)},
                                              .answers = {{0x104b7e30, 0}}}, "seeding answers 0");

        // sort_clubs(this, n) and the A-only passes (rank_pass_1/2 over the clubs, the news, the sort of the clubs): states and counts.
        for (const auto& [name, setup] : states) {
            for (const std::uint32_t count : {0u, 1u, 2u, 5u, 0x12u, 0x14u, 0xffffu})
                emit.add(series, Role::sort_clubs, {.registers = {{3, object}, {4, count}}, .setup = setup}, name + " count " + num(count));
            for (const Role role : {Role::rank_pass_1, Role::rank_pass_2, Role::news_report, Role::sort_pass})
                emit.add(series, role, {.registers = {{3, object}}, .setup = setup}, name);
        }
        for (const std::uint32_t answer : {0u, 1u})
            emit.add(series, Role::news_report, {.registers = {{3, object}}, .answers = {{news_enabled, answer}}}, "news enabled answers " + num(answer));
        for (const unsigned nth : {1u, 2u})
            for (const Role role : {Role::rank_pass_1, Role::rank_pass_2})
                emit.add(series, role, {.registers = {{3, object}}, .nth_answers = {{new_block, nth, 0}}}, "allocation " + num(nth) + " fails");
    }
}
}
