// The league engine checker's case lists, part 4: states at a season's end, which the pre-season career does not hold. A setup
// plays each table to its end with synthetic final results (every row has played all its rounds, points descending, optionally a
// pair level on points), then runs the game's own routines forward on that state: the base class's day (0x104a1540, which finishes
// the table and settles its places through vt +0x9c), a Serie A/B day (its tie check), the Serie C stages (advance_stage), so that
// the preconditions of the season driver (Serie A's new_season, link_divisions, the exchanges and regroupings), of the tie-break
// play-off and of prepare_moves are the game's. Memory edits only steer a branch the original reads (a count, a club's division).
#include "league_engine_checks_cases.hpp"

namespace cm::aot::league_engine_checks {
using namespace cases;

namespace {
constexpr std::uint32_t base_daily = 0x104a1540, operator_new = 0x10773520, new_array = 0x107735f0, news_enabled = 0x102cdbf0;
constexpr std::uint32_t fixture = scratch_base + 0x38000;

// Today's date (the TOC cell the game's day passes to the leagues).
std::uint32_t today(State& s) { return std::uint32_t(s.memory.read<4>(0x108bba90 - 0x7b80)); }

// The table played to its end: each row's matches played (+0x14, a signed byte) set to every round, its points (+0x1c) descending
// from the top, rows `tie` and `tie` + 1 level (none for -1).
void play_table(State& s, Series series, int tie) {
    guest::Cpu c(s);
    const auto object = world().series[series].object;
    const auto rows = c.u32(object + 0xb0);
    if (!object || !rows) return;
    const auto clubs = c.i16(object + 0x3e), legs = c.i16(object + 0x3c);
    for (std::int32_t row = 0; row < clubs; ++row) {
        const auto at = rows + std::uint32_t(row) * 0x44;
        c.put8(at + 0x14, std::uint32_t((clubs - 1) * legs));
        const auto points = 3 * (clubs - row) + 10;
        c.put16(at + 0x1c, std::uint32_t(row == tie + 1 ? points + 3 : points));
    }
}
// The game's day for one series on a played table: its own daily_update (A, B) or the base class's (the others), today, active.
void finish_table(State& s, Series series) {
    const auto object = world().series[series].object;
    if (!object) return;
    const auto own = entry_of(series, Role::daily_update);
    original_call(s, own ? own : base_daily, {object, today(s), 1});
}
// Every series' table played and finished (no tie), and the Serie C stages begun (their playoffs and playouts made from the
// final tables), as at the season's end when Serie A's new season runs the pyramid's rollover.
std::function<void(State&)> season_end(bool stages = true) {
    return [stages](State& s) {
        for (unsigned n = 0; n < series_count; ++n) {
            play_table(s, Series(n), -1);
            finish_table(s, Series(n));
        }
        if (stages)
            for (const auto series : {serie_c1a, serie_c1b, serie_c2a, serie_c2b, serie_c2c, english_second, english_third, english_first})
                if (world().series[series].object) original_call(s, entry_of(series, Role::advance_stage), {world().series[series].object});
    };
}
// A tie-break league's table played with a tie across its first zone boundary (rows 0 and 1), before its day runs; after
// `day`, the day itself (which finds the tie, orders the pair and starts the tie-break stage through vt +0x30).
std::function<void(State&)> tie_state(Series series, bool day, bool tie = true) {
    return [series, day, tie](State& s) {
        play_table(s, series, tie ? 0 : -1);
        if (day) original_call(s, entry_of(series, Role::daily_update), {world().series[series].object, today(s), 1});
    };
}
}

LEAGUE_ENGINE_CASES("season_end") {
    Emit emit{&cases};
    const Scenario& sc = scenario;
    for (unsigned n = 0; n < series_count; ++n) {
        const auto series = series_at(n);
        const auto& info = world().series[n];
        if (!info.object) continue;
        const auto object = info.object;
        const auto date = sc.toc(-0x7b80);

        // Serie A's new season at the season's end: the rollover of the pyramid it drives (link_divisions, the exchanges with the
        // unplayed levels, the regroupings, the lower divisions' seasons); with and without the C2 stages begun, with its own
        // allocations and virtual calls failing.
        emit.add(series, Role::new_season, {.registers = {{3, object}}, .setup = season_end()}, "at the season's end");
        emit.add(series, Role::new_season, {.registers = {{3, object}}, .setup = season_end(false)}, "at the season's end, no stage begun");
        for (const unsigned nth : {1u, 2u, 3u, 5u, 8u})
            emit.add(series, Role::new_season, {.registers = {{3, object}}, .nth_answers = {{new_block, nth, 0}}, .setup = season_end()},
                     "at the season's end, allocation " + num(nth) + " fails");
        emit.add(series, Role::new_season, {.registers = {{3, object}}, .answers = {{glue, 0}}, .setup = season_end()}, "at the season's end, virtual calls answer 0");
        for (const Role role : {Role::link_divisions, Role::rank_pass_1, Role::rank_pass_2, Role::news_report, Role::sort_pass})
            emit.add(series, role, {.registers = {{3, object}}, .setup = season_end()}, "at the season's end");
        // The exchange with an unplayed level finding fewer clubs than it promotes (the nation the amateur level is filtered by, and
        // the C2 ids the C1 exchange looks for, no club's).
        emit.add(series, Role::rank_pass_2, {.registers = {{3, object}}, .memory = {w32(sc.toc(-0x7a14), 0x7ffffffe)}, .setup = season_end()},
                 "at the season's end, no club of the nation");
        emit.add(series, Role::rank_pass_1, {.registers = {{3, object}}, .memory = {w32(sc.toc(-0x6768), 0x7ffffffe)}, .setup = season_end()},
                 "at the season's end, no club of C2/A");
        // The C1 regrouping with fewer clubs than its 36 places: one C1/A club moved to Serie B's record (the original deals all 36
        // places of its list whatever it found).
        if (const auto c1a = world().series[serie_c1a].object; c1a && series == serie_a) {
            const auto rows = sc.r32(c1a + 0xb0);
            if (rows) {
                const auto club = sc.r32(rows);
                emit.add(series, Role::news_report, {.registers = {{3, object}}, .memory = {w32(club + 0x30, world().series[serie_b].record)},
                                                     .setup = season_end()}, "at the season's end, 35 C1 clubs");
                emit.add(series, Role::news_report, {.registers = {{3, object}}, .memory = {w32(club + 0x30, world().series[serie_b].record)},
                                                     .answers = {{news_enabled, 1}}, .setup = season_end()}, "at the season's end, 35 C1 clubs, news on");
            }
        }

        // The tie-break leagues' day on a final table (the series with a day of their own: Serie A and B): a tie across a zone boundary (the pair ordered, the stage started), none (the
        // check disarmed); the tie-break stage made from that state, and with no tie left.
        if (entry_of(series, Role::daily_update)) {
            emit.add(series, Role::daily_update, {.registers = {{3, object}, {4, date}, {5, 1}}, .setup = tie_state(series, false)}, "final table with a tie");
            emit.add(series, Role::daily_update, {.registers = {{3, object}, {4, date}, {5, 1}}, .setup = tie_state(series, false, false)}, "final table, no tie");
            emit.add(series, Role::daily_update, {.registers = {{3, object}, {4, date}, {5, 1}}, .nth_answers = {{new_block, 1, 0}}, .setup = tie_state(series, false)},
                     "final table with a tie, allocation fails");
            emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .setup = tie_state(series, true)}, "after the tie's day");
            emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .setup = tie_state(series, true, false)}, "final table, no tie");
            emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .nth_answers = {{operator_new, 1, 0}}, .setup = tie_state(series, true)},
                     "after the tie's day, the stage's allocation fails");
            emit.add(series, Role::advance_stage, {.registers = {{3, object}}, .setup = tie_state(series, true)}, "after the tie's day");
            emit.add(series, Role::sort_clubs, {.registers = {{3, object}, {4, 3u * std::uint32_t(info.clubs ? info.clubs : 1) + 10}}, .setup = tie_state(series, false)},
                     "final table with a tie, the tied points");
            // The tie-break's result: the winner of the pair (row 1's club beating row 0's: they swap; row 0's beating row 1's: none).
            if (const auto rows = sc.r32(object + 0xb0)) {
                const auto top = sc.r32(rows), second = sc.r32(rows + 0x44);
                const auto pair = std::vector<Write>{w32(fixture + 0x1c, top), w32(fixture + 0x20, second)};
                for (const auto winner : {top, second})
                    emit.add(series, Role::club_event, {.registers = {{3, object}, {4, winner}, {5, 1}, {6, 0}, {7, 0}, {8, fixture}}, .memory = pair,
                                                        .setup = tie_state(series, true)}, std::string("after the tie's day, the ") + (winner == top ? "first" : "second") + " wins");
            }
        }

        // The Serie C season's end: the move places from the first stage's entrants, the stages made from a final table.
        emit.add(series, Role::prepare_moves, {.registers = {{3, object}}, .setup = season_end()}, "at the season's end");
        emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .setup = season_end(false)}, "at the season's end");
        // The table's outcomes the base class also records: a title (5) and a relegation (3).
        if (const auto rows = sc.r32(object + 0xb0))
            for (const std::uint32_t kind : {5u, 3u})
                emit.add(series, Role::club_event, {.registers = {{3, object}, {4, sc.r32(rows)}, {5, kind}, {6, 0xffffffffu}, {7, 0}, {8, fixture}}},
                         "table outcome " + num(kind));

        // The constructor's and new season's later checks: the set-up's, the sort's and the statistics object's allocations failing,
        // and the preset list's.
        for (const unsigned nth : {3u, 4u, 5u, 6u, 8u})
            emit.add(series, Role::construct, {.registers = {{3, fresh_base + n * fresh_stride}, {4, world().year}, {5, info.record}},
                                               .nth_answers = {{new_block, nth, 0}}}, "allocation " + num(nth) + " fails");
        emit.add(series, Role::construct, {.registers = {{3, fresh_base + n * fresh_stride}, {4, world().year}, {5, info.record}},
                                           .nth_answers = {{operator_new, 1, 0}}}, "the statistics object's allocation fails");
        emit.add(series, Role::preset_fixtures, {.registers = {{3, object}}, .answers = {{new_array, 0}}}, "the list's allocation fails");
        for (const unsigned nth : {5u, 6u, 8u})
            emit.add(series, Role::new_season, {.registers = {{3, object}}, .nth_answers = {{new_block, nth, 0}}}, "allocation " + num(nth) + " fails");
    }
}
}
