// The league engine checker's case lists, the English leagues' own: the outcomes their policies add to the shared lists (the
// December rounds chosen by the date, the prize news by the game's year, the playoff events with their output byte, the playoff
// places moved by an offset). The shared lists (league_engine_checks_cases*.cpp) run on the English series too.
#include "league_engine_checks_cases.hpp"
#include "season_competition_rules.hpp"
#include <array>
#include <set>
#include <cstdlib>

namespace cm::aot::league_engine_checks {
using namespace cases;

namespace {
constexpr std::uint32_t out_base = scratch_base + 0x6000, fixture = scratch_base + 0x30000, stats_record = scratch_base + 0x40000,
                        date_row = scratch_base + 0x8800, make_date = 0x107156f0, stats_row = 0x10459b50,
                        payment_mark = scratch_base + 0x8900, cash_add = 0x100f5730;
// The season's set-up from a state whose stored bytes a case wrote: new_season's configure rewrites them, so they are written again.
std::function<void(State&)> after_new_season_keeping(Series series, std::vector<Write> bytes) {
    return [series, bytes](State& s) {
        original_call(s, entry_of(series, Role::new_season), {world().series[series].object});
        for (const auto& write : bytes) s.memory.write<1>(write.address, std::uint8_t(write.value));
    };
}
}

// The Premier League's rules: its named reserves (EnglandRules::premier_named_reserves, 7 in the cm0102 edition, none shipped: +0x46
// as configure leaves it) and the port's several-places exchange (the Third's +0xc3 and the Conference's +0xc0 at 3) in every
// combination of the three candidates' ground tests (0x100f7cf0 answered: 0 refused, 1 accepted), at the season's end, with the
// Conference in the game (link_divisions) and without it (rank_pass_1). Each refusal keeps the next best placed relegated club of the
// Third up (row +0x40 0xfe); with the Conference in the game the refused candidate's row is marked to stay (0xff).
void premier_rules(const Scenario& sc, Emit& emit, std::uint32_t object) {
    const auto reserves = competition_rules(sc.s).england.premier_named_reserves;
    const std::uint32_t bench = reserves ? reserves : 0x77;
    emit.add(english_premier, Role::configure, {.registers = {{3, object}}, .memory = {w8(object + 0x46, 0x77)},
                                                .verify = [object, bench](State& s) { return s.memory.read<1>(object + 0x46) == bench; }},
             "rule named reserves " + num(bench));
    const auto third = world().series[english_third].object, conference = world().series[english_conference].object;
    if (!third || !conference) return;
    // The season's end with `each` places each way: the tables played and settled by the leagues' own day (finish_table).
    const auto end_with = [third, conference](std::uint32_t each) { return [third, conference, each](State& s) {
        s.memory.write<1>(third + 0xc3, each);
        s.memory.write<1>(conference + 0xc0, each);
        for (const auto league : {english_third, english_conference}) {
            const auto league_object = world().series[league].object;
            guest::Cpu c(s);
            const auto rows = c.u32(league_object + 0xb0);
            const auto clubs = c.i16(league_object + 0x3e), legs = c.i16(league_object + 0x3c);
            for (std::int32_t row = 0; row < clubs; ++row) {
                c.put8(rows + std::uint32_t(row) * 0x44 + 0x14, std::uint32_t((clubs - 1) * legs));
                c.put16(rows + std::uint32_t(row) * 0x44 + 0x1c, std::uint32_t(3 * (clubs - row) + 10));
            }
            // The season's end (LEAGUE.CPP 0x104a1c30, vt +0x9c) marks the rows by +0xc0..+0xc3, once (+0xe0 its done flag).
            c.put8(league_object + 0xe0, 0);
            original_call(s, 0x104a1c30, {league_object});  // the classification (vt +0x9c): the rows' marks by +0xc0..+0xc3
            if (std::getenv("CM_LEAGUE_ENGINE_DEBUG_MARKS")) {
                std::fprintf(stderr, "setup %08x c0..c3 %08x marks", league_object, c.u32(league_object + 0xc0));
                for (std::int32_t row = 0; row < clubs; ++row) std::fprintf(stderr, " %02x", c.u8(rows + std::uint32_t(row) * 0x44 + 0x40));
                std::fprintf(stderr, "\n");
            }
        }
    }; };
    const auto table_slot = sc.global(-0x7b5c) + world().series[english_conference].id * 4;
    // The same season's end, then the Conference taken out of the game (its competition table slot cleared after its own end of
    // season ran): the exchange without it (rank_pass_1).
    const auto without = [end_with, table_slot](std::uint32_t each) {
        return [after = end_with(each), table_slot](State& s) {
            after(s);
            s.memory.write<4>(table_slot, 0);
        };
    };
    // The original's one place each way: the champion's ground test passed or refused, with the Conference in the game and without.
    for (const std::uint32_t passed : {0u, 1u}) {
        const std::vector<std::pair<std::uint32_t, std::uint32_t>> answers = {{0x100f7cf0, passed}};
        emit.add(english_premier, Role::link_divisions, {.registers = {{3, object}, {4, 1}}, .answers = answers, .setup = end_with(1)},
                 "one place, ground " + num(passed));
        emit.add(english_premier, Role::rank_pass_1, {.registers = {{3, object}}, .answers = answers, .setup = without(1)},
                 "one place, no Conference, ground " + num(passed));
        emit.add(english_premier, Role::new_season, {.registers = {{3, object}}, .answers = answers, .setup = end_with(1)},
                 "one place, at the season's end, ground " + num(passed));
    }
    emit.add(english_premier, Role::rank_pass_2, {.registers = {{3, object}}, .setup = end_with(1)}, "feeder champions at the season's end");
    emit.add(english_premier, Role::rank_pass_2, {.registers = {{3, object}}, .memory = {w32(sc.toc(-0x7a10), 0x7ffffffe)},
                                                  .setup = end_with(1)}, "feeder champions, no club of the nation");
    // A rules-on case: the shipped game never stores more than one place each way.
    if (std::getenv("CM_ENGLISH_RULES_ORIGINAL")) return;
    const auto places = std::vector<Write>{w8(third + 0xc3, 3), w8(conference + 0xc0, 3)};
    const auto at_end = end_with(3);
    const auto third_record = world().series[english_third].record;
    std::set<std::uint32_t> initial_third;
    for (std::uint32_t n = 0; n < sc.global(-0x7b50); ++n)
        if (sc.r32(sc.club(n) + 0x30) == third_record) initial_third.insert(sc.club(n));
    for (unsigned accepted = 0; accepted < 8; ++accepted) {
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers;
        unsigned refusals = 0;
        for (unsigned n = 0; n < 3; ++n) {
            const bool yes = (accepted >> n) & 1;
            answers.push_back({0x100f7cf0, yes ? 1u : 0u});
            refusals += !yes;
        }
        // The Third's reprieved rows: one per refusal; with the Conference in the game, the refused candidates' rows stay.
        const auto reprieved = [third, refusals](State& s) {
            guest::Cpu c(s);
            unsigned count = 0;
            for (std::int32_t row = 0; row < c.i16(third + 0x3e); ++row)
                count += c.u8(c.u32(third + 0xb0) + std::uint32_t(row) * 0x44 + 0x40) == 0xfe;
            return count == refusals;
        };
        const auto stays = [conference, accepted, reprieved, third](State& s) {
            guest::Cpu c(s);
            if (std::getenv("CM_LEAGUE_ENGINE_DEBUG_MARKS")) {
                std::fprintf(stderr, "conference marks");
                for (unsigned n = 0; n < 4; ++n) std::fprintf(stderr, " %02x", c.u8(c.u32(conference + 0xb0) + n * 0x44 + 0x40));
                std::fprintf(stderr, " third marks");
                for (unsigned n = 18; n < 24; ++n) std::fprintf(stderr, " %02x", c.u8(c.u32(third + 0xb0) + n * 0x44 + 0x40));
                std::fprintf(stderr, "\n");
            }
            for (unsigned n = 0; n < 3; ++n)
                if (!((accepted >> n) & 1) && c.u8(c.u32(conference + 0xb0) + n * 0x44 + 0x40) != 0xff) return false;
            return reprieved(s);
        };
        const auto label = "rule several places grounds " + num((accepted & 1) != 0) + num((accepted & 2) != 0) + num((accepted & 4) != 0);
        emit.add(english_premier, Role::link_divisions, {.registers = {{3, object}, {4, 1}}, .memory = places, .answers = answers,
                                                         .verify = stays, .setup = at_end}, label + " with the Conference");
        // Without the Conference a club taken up (move_in) runs the ground test again itself, which takes the next answer: the
        // combinations where every club after the first accepted one is accepted too keep the answers in step.
        if (accepted != 0 && accepted != 4 && accepted != 6 && accepted != 7) continue;
        // And the accepted candidates joined the Third Division (club +0x30 its record): one per acceptance.
        const auto joined_third = [reprieved, third_record, initial_third, newcomers = 3 - refusals](State& s) {
            guest::Cpu c(s);
            const auto clubs = c.u32(c.toc(-0x7be8));
            unsigned count = 0;
            for (std::int32_t n = 0; n < c.i32(c.toc(-0x7b50)); ++n) {
                const auto club = clubs + std::uint32_t(n) * 0x248;
                count += c.u32(club + 0x30) == third_record && !initial_third.count(club);
            }
            return count == newcomers && reprieved(s);
        };
        emit.add(english_premier, Role::rank_pass_1, {.registers = {{3, object}}, .memory = places, .answers = answers,
                                                      .verify = joined_third, .setup = without(3)},
                 label + " without the Conference");
    }
}

LEAGUE_ENGINE_CASES("england") {
    Emit emit{&cases};
    const Scenario& sc = scenario;
    const auto today = sc.toc(-0x7b80);
    for (const auto series : {english_second, english_third, english_first, english_conference, english_premier}) {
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

        // The season's promotion places the registry decides (EnglandRules::promotion; resolved for the season as english_rules::new_season
        // does): the four bytes +0xc0..+0xc3 configure leaves, with CM_ENGLISH_RULES_ORIGINAL (the shipped rules) and without it (the
        // cm0102 edition's `current`). The First's two (automatic 2, playoff 4) are the same under both; the Third's relegation and the
        // Conference's promotion differ (1 shipped, 3 current). Checked on every side's final state (and alone with --verify-rewrite).
        const auto& promotion = competition_rules(sc.s).england.promotion;
        const std::array<std::uint32_t, 4> places =
            series == english_second ? std::array<std::uint32_t, 4>{2, 4, 0, 4}
            : series == english_third ? std::array<std::uint32_t, 4>{3, 4, 0, promotion.third_relegated}
            : series == english_first ? std::array<std::uint32_t, 4>{promotion.automatic, promotion.playoff_clubs, 0, 3}
            : series == english_premier ? std::array<std::uint32_t, 4>{0, 0, 0, promotion.premier_relegated}
                                        : std::array<std::uint32_t, 4>{promotion.conference_promoted, 0, 0, 3};
        const auto placed = [object, places](State& s) {
            for (unsigned n = 0; n < 4; ++n)
                if (std::uint32_t(s.memory.read<1>(object + 0xc0 + n)) != places[n]) return false;
            return true;
        };
        const auto label = "rule promotion places " + num(places[0]) + "," + num(places[1]) + "," + num(places[2]) + "," + num(places[3]);
        const auto stale = std::vector<Write>{w32(object + 0xc0, 0x77777777)};
        emit.add(series, Role::configure, {.registers = {{3, object}}, .memory = stale, .verify = placed}, label);
        emit.add(series, Role::new_season, {.registers = {{3, object}}, .memory = stale, .verify = placed}, label);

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

        // The First Division's withdrawn `expanded` preset, kept by a season configured with it (its stored bytes 3 and 8): the
        // eight-club playoff's calendar, its stage, and the playoff places; the bytes decide whatever the presets.
        // A rules-on case: the shipped game has no such season, so the comparison with the original (CM_ENGLISH_RULES_ORIGINAL) leaves
        // it out.
        if (series == english_first && !std::getenv("CM_ENGLISH_RULES_ORIGINAL")) {
            const auto expanded = std::vector<Write>{w8(object + 0xc0, 3), w8(object + 0xc1, 8)};
            const auto expanded_calendar = [](State& s) {
                guest::Cpu c(s);
                const auto rows = c.r(3);
                return rows && c.u16(out_base) == 3 && c.u16(out_base + 4) == 160 && c.u8(out_base + 8) == 0 &&
                       c.u16(rows + 0x08) == 120 && c.u16(rows + 0x0c) == 8 && c.u16(rows + 0x0e) == 0x203 && c.u16(rows + 0x1a) == 8 &&
                       c.u16(rows + 0x78 + 0x08) == 130 && c.u16(rows + 0xf0 + 0x08) == 150 && c.u16(rows + 0xf0 + 0x0c) == 0 &&
                       c.u16(rows + 0xf0 + 0x1a) == 2;
            };
            emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, 0}, {5, out_base}, {6, out_base + 4}, {7, out_base + 8}},
                                                    .memory = expanded, .verify = expanded_calendar}, "rule expanded stage 0 calendar");
            const auto expanded_stage = [object](State& s) {
                guest::Cpu c(s);
                const auto array = c.u32(object + 0x0c), stage = array ? c.u32(array) : 0;
                return stage && c.i16(stage + 0x3e) == 8 && c.i16(stage + 0x3c) == 3;
            };
            emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .memory = expanded, .verify = expanded_stage},
                     "rule expanded playoff stage");
            emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .memory = expanded, .verify = expanded_stage,
                                                           .setup = after_new_season_keeping(series, expanded)},
                     "rule expanded playoff stage after new_season");
            const auto marks = [](std::array<std::uint32_t, 3> want) {
                return [want](State& s) {
                    for (unsigned n = 0; n < 3; ++n)
                        if (std::uint32_t(s.memory.read<1>(stats_record + 0x76 + n)) != want[n]) return false;
                    return true;
                };
            };
            emit.add(series, Role::result_points, {.registers = {{3, object}, {4, first_club}, {5, 0}, {6, 2}, {7, 5}, {8, 8}},
                                                   .memory = expanded, .answers = stats, .verify = marks({5, 8, 11})},
                     "rule expanded marks stage 0");
            emit.add(series, Role::result_points, {.registers = {{3, object}, {4, first_club}, {5, 0xffffffffu}, {6, 1}, {7, 9}, {8, 6}},
                                                   .memory = expanded, .answers = stats, .verify = marks({1, 4, 11})},
                     "rule expanded marks table");
        }
        // The Conference's edition flags (ConferenceLeagueRules; the league engine's Rules per edition): TV kickoff slots (round 0's
        // first slot: weekday rule 5, or unscheduled), the knockout calendar (stage 0: three rounds, or none), each club's payment
        // (the cash routine 0x100f5730 reached, marked by a poke).
        if (series == english_conference) {
            const auto& flags = competition_rules(sc.s).england.conference;
            const std::uint32_t slot = flags.use_tv_kickoff_slots ? 5 : 0xff;
            emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, 0xffffffffu}, {5, out_base}, {6, out_base + 4}, {7, out_base + 8}},
                                                    .verify = [slot](State& s) { guest::Cpu c(s); return c.r(3) && c.u8(c.r(3) + 0xc) == slot; }},
                     "rule conference kickoff slot " + num(slot));
            const bool knockout = flags.has_knockout_calendar;
            emit.add(series, Role::stage_calendar, {.registers = {{3, object}, {4, 0}, {5, out_base}, {6, out_base + 4}, {7, out_base + 8}},
                                                    .memory = {w16(out_base, 0x7777)},
                                                    .verify = [knockout](State& s) {
                                                        guest::Cpu c(s);
                                                        return knockout ? c.r(3) && c.u16(out_base) == 3 : !c.r(3) && c.u16(out_base) == 0x7777;
                                                    }},
                     std::string("rule conference knockout calendar ") + (knockout ? "present" : "absent"));
            const bool paid = flags.club_payment != 0;
            emit.add(series, Role::collect_clubs, {.registers = {{3, object}}, .memory = {w8(payment_mark, 0)},
                                                   .pokes = {{cash_add, {w8(payment_mark, 1)}}},
                                                   .verify = [paid](State& s) { return (s.memory.read<1>(payment_mark) == 1) == paid; }},
                     std::string("rule conference payment ") + (paid ? "paid" : "none"));
        }
        if (series == english_premier) premier_rules(sc, emit, object);
    }
}
}
