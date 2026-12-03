// The league engine checker's case lists, part 1: the lifecycle (construct, destroy, load_extra, save_extra) for the seven series. The
// objects are the career's (A, B, C1/A, C1/B) and the three the checker made with the original constructors (C2/A, C2/B, C2/C; see
// league_engine_checks_world.cpp). A state the career does not hold (after the season's set-up, a stage advanced) is reached by a
// case's `setup`, which runs the original routines in each compared child. Where a routine's failure branch needs another module's
// routine to answer (an allocation, a virtual call, a file read), the case answers it on both sides: the rewrite must make that call
// through the dispatcher for the answer to reach it (a call made inside C++ never sees it, and the comparison then shows it).
#include "league_engine_checks_cases.hpp"

namespace cm::aot::league_engine_checks {
using namespace cases;

LEAGUE_ENGINE_CASES("lifecycle") {
    Emit emit{&cases};
    const auto year = world().year;
    for (unsigned n = 0; n < series_count; ++n) {
        const auto series = series_at(n);
        const auto& info = world().series[n];
        const auto fresh = fresh_base + n * fresh_stride;
        const auto size = world().objects_size(series);
        // construct: a fresh object (zeroed, and filled with leftovers as heap memory is), the season's year and the series' record.
        emit.add(series, Role::construct, {.registers = {{3, fresh}, {4, year}, {5, info.record}}}, "zeroed memory");
        emit.add(series, Role::construct, {.registers = {{3, fresh}, {4, year}, {5, info.record}}, .memory = pattern(fresh, size)}, "leftover memory");
        for (const std::uint32_t y : {0u, 1u, 1999u, 2002u, 2050u, 0x7fffu, 0x8000u, 0xffffu})
            emit.add(series, Role::construct, {.registers = {{3, fresh}, {4, y}, {5, info.record}}}, "year " + num(y));
        // The records of the neighbouring series (the constructor stores the pointer and reads the record's id through the league base).
        for (const unsigned other : {(n + 1) % series_count, (n + series_count - 1) % series_count})
            emit.add(series, Role::construct, {.registers = {{3, fresh}, {4, year}, {5, world().series[other].record}}}, std::string("record of ") + series_name[other]);
        // The league base's start-up opens a file named after the competition; the checker's open answers null, and this one a handle.
        emit.add(series, Role::construct, {.registers = {{3, fresh}, {4, year}, {5, info.record}}, .answers = {{0x10739de0, scratch_base + 0x100}}}, "file open answers a handle");
        // The assertion branches after the virtual calls: every call through the pointer glue answers zero (then a failed start-up,
        // configure, collect_clubs...), and an allocation that fails (the first, second block).
        emit.add(series, Role::construct, {.registers = {{3, fresh}, {4, year}, {5, info.record}}, .answers = {{glue, 0}}}, "virtual calls answer 0");
        emit.add(series, Role::construct, {.registers = {{3, fresh}, {4, year}, {5, info.record}}, .answers = {{glue, 1}}}, "virtual calls answer 1");
        for (const unsigned nth : {1u, 2u, 3u})
            emit.add(series, Role::construct, {.registers = {{3, fresh}, {4, year}, {5, info.record}}, .nth_answers = {{new_block, nth, 0}}},
                     "allocation " + num(nth) + " fails");

        // destroy: the object as it is, with the delete flag and without; after the season's set-up (stages, tables allocated).
        for (const std::uint32_t flag : {0u, 1u, 2u, 3u, 0xffffu})
            emit.add(series, Role::destroy, {.registers = {{3, info.object}, {4, flag}}}, "flags " + num(flag));
        for (const std::uint32_t flag : {0u, 1u})
            emit.add(series, Role::destroy, {.registers = {{3, info.object}, {4, flag}}, .setup = after_new_season(series)}, "after new_season flags " + num(flag));
        emit.add(series, Role::destroy, {.registers = {{3, info.object}, {4, 1}}, .setup = after_advances(series, 1)}, "after new_season and one stage");

        // load_extra / save_extra (A and B): one byte of the object at +0xec through the file layer, answered on both sides (the
        // arguments the callee gets are compared by --call-trace): a successful call and a short one.
        const auto file = scratch_base + 0x100;
        for (const std::uint32_t answer : {1u, 0u}) {
            emit.add(series, Role::load_extra, {.registers = {{3, info.object}, {4, file}}, .answers = {{read_file, answer}}}, "read answers " + num(answer));
            emit.add(series, Role::save_extra, {.registers = {{3, info.object}, {4, file}}, .answers = {{write_file, answer}}}, "write answers " + num(answer));
        }
        emit.add(series, Role::load_extra, {.registers = {{3, info.object}, {4, file}}, .memory = {w8(info.object + 0xec, 0x5a)}, .answers = {{read_file, 1}}}, "field set");
        emit.add(series, Role::save_extra, {.registers = {{3, info.object}, {4, file}}, .memory = {w8(info.object + 0xec, 0x5a)}, .answers = {{write_file, 1}}}, "field set");
    }
}
}
