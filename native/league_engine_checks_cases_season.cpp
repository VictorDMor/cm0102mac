// The league engine checker's case lists, part 2: the season's set-up (configure, collect_clubs, new_season, advance_stage,
// create_playoff_stages, link_divisions) for the seven series, from the career's state and from states reached by running the original
// routines (after the season's set-up, after n stage advances). Memory edits change values the routines read, to steer each branch:
// the year, the club count, the stage counters, the competition-id word collect_clubs compares the clubs' division with.
#include "league_engine_checks_cases.hpp"

namespace cm::aot::league_engine_checks {
using namespace cases;

namespace {
constexpr std::uint32_t operator_new = 0x10773520;
}

LEAGUE_ENGINE_CASES("season") {
    Emit emit{&cases};
    const Scenario& sc = scenario;
    for (unsigned n = 0; n < series_count; ++n) {
        const auto series = series_at(n);
        const auto& info = world().series[n];
        if (!info.object) continue;
        const auto object = info.object;
        const auto fresh = fresh_base + n * fresh_stride;
        const auto idcell = sc.toc(id_slot[n]);  // the word that holds the series' competition id
        const auto year = world().year;

        // configure: the object as it is, a zeroed fresh object and one full of leftovers (it writes constants; what it leaves untouched shows).
        emit.add(series, Role::configure, {.registers = {{3, object}}}, "live");
        // (a fresh object holds what the base constructor leaves: the vtable and the record at +4; configure reads the record)
        const auto base_fields = std::vector<Write>{w32(fresh, world().vtable[n]), w32(fresh + 4, info.record)};
        emit.add(series, Role::configure, {.registers = {{3, fresh}}, .memory = base_fields}, "zeroed memory");
        emit.add(series, Role::configure, {.registers = {{3, fresh}}, .memory = joined(pattern(fresh, world().objects_size(series)), base_fields)}, "leftover memory");
        emit.add(series, Role::configure, {.registers = {{3, object}}, .setup = after_new_season(series)}, "after new_season");

        // collect_clubs: the clubs whose division is this series' id; fewer or none found, more than the 0x12 or 0x14 the series holds,
        // a smaller club count, a failed allocation.
        emit.add(series, Role::collect_clubs, {.registers = {{3, object}}}, "live");
        emit.add(series, Role::collect_clubs, {.registers = {{3, object}}, .setup = after_new_season(series)}, "after new_season");
        for (const std::uint32_t id : {0u, 1u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 0x7fffu, 0xffffffffu})
            emit.add(series, Role::collect_clubs, {.registers = {{3, object}}, .memory = {w32(idcell, id)}}, "id word " + num(id));
        // The clubs counted (the global at -0x7b50 holds the cell with the club count): fewer clubs than the series holds.
        const auto count_cell = sc.toc(-0x7b50);
        for (const std::uint32_t count : {0u, 1u, 5u, 17u, 18u, 19u})
            emit.add(series, Role::collect_clubs, {.registers = {{3, object}}, .memory = {w32(count_cell, count)}}, "club count " + num(count));
        emit.add(series, Role::collect_clubs, {.registers = {{3, object}}, .answers = {{new_block, 0}}}, "allocation fails");

        // new_season: from the career's state (before any set-up), a second season after stages were played, a changed year and
        // counters; the failures of the callees it checks (allocation, virtual calls).
        emit.add(series, Role::new_season, {.registers = {{3, object}}}, "live");
        emit.add(series, Role::new_season, {.registers = {{3, object}}, .setup = after_new_season(series)}, "second call");
        for (const unsigned advances : {1u, 2u, 3u})
            emit.add(series, Role::new_season, {.registers = {{3, object}}, .setup = after_advances(series, advances)}, "after " + num(advances) + " stage(s)");
        for (const std::uint32_t y : {0u, year + 1, 0x7fffu})
            emit.add(series, Role::new_season, {.registers = {{3, object}}, .memory = {w16(object + 0x40, y)}}, "year " + num(y));
        for (const std::uint32_t clubs : {0u, 1u, 2u, 0x12u, 0x14u, 0x33u})
            emit.add(series, Role::new_season, {.registers = {{3, object}}, .memory = {w16(object + 0x3e, clubs)}}, "club count " + num(clubs));
        for (const std::uint32_t last : {0xffffffffu})
            emit.add(series, Role::new_season, {.registers = {{3, object}}, .memory = {w32(object + 0x30, last)}}, "last stage " + num(last));
        emit.add(series, Role::new_season, {.registers = {{3, object}}, .memory = {w8(object + 0xe0, 1), w8(object + 0xe6, 0)}}, "flags e0=1 e6=0");
        emit.add(series, Role::new_season, {.registers = {{3, object}}, .memory = {w8(object + 0xe0, 0), w8(object + 0xe6, 1)}}, "flags e0=0 e6=1");
        for (const unsigned nth : {1u, 2u, 3u, 4u})
            emit.add(series, Role::new_season, {.registers = {{3, object}}, .nth_answers = {{new_block, nth, 0}}}, "allocation " + num(nth) + " fails");
        emit.add(series, Role::new_season, {.registers = {{3, object}}, .answers = {{glue, 0}}}, "virtual calls answer 0");

        // advance_stage: the career's state (no stage: the assertion), then each state after n advances, past the end (the assertion).
        emit.add(series, Role::advance_stage, {.registers = {{3, object}}}, "live");
        for (unsigned advances = 0; advances <= 4; ++advances)
            emit.add(series, Role::advance_stage, {.registers = {{3, object}}, .setup = after_advances(series, advances)}, "after " + num(advances) + " advance(s)");
        for (const std::uint32_t stages : {0u, 1u, 2u, 3u, 0xffffffffu})
            for (const std::uint32_t last : {0xffffffffu, 0u, 1u, 2u})
                emit.add(series, Role::advance_stage, {.registers = {{3, object}}, .memory = {w32(object + 0x2c, stages), w32(object + 0x30, last)}},
                         "stages " + num(stages) + " last " + num(last));

        // create_playoff_stages: two cup stages added to the object; as it is, after the season's set-up and a stage, and with each
        // of the allocations it makes failing.
        emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}}, "live");
        emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .setup = after_new_season(series)}, "after new_season");
        emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .setup = after_advances(series, 1)}, "after one advance");
        for (const unsigned nth : {1u, 2u, 3u, 4u})
            emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .nth_answers = {{operator_new, nth, 0}}}, "object allocation " + num(nth) + " fails");
        for (const unsigned nth : {1u, 2u})
            emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .nth_answers = {{new_block, nth, 0}}}, "block allocation " + num(nth) + " fails");
        for (const std::uint32_t stages : {0u, 1u, 3u})
            emit.add(series, Role::create_playoff_stages, {.registers = {{3, object}}, .memory = {w32(object + 0x2c, stages)}}, "stage count " + num(stages));

        // link_divisions (A): four league_base joins between the divisions.
        emit.add(series, Role::link_divisions, {.registers = {{3, object}}}, "live");
        emit.add(series, Role::link_divisions, {.registers = {{3, object}}, .setup = after_new_season(series)}, "after new_season");
        emit.add(series, Role::link_divisions, {.registers = {{3, object}}, .answers = {{glue, 0}}}, "virtual calls answer 0");
    }
}
}
