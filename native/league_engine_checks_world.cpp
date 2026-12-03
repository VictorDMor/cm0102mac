// The league engine checker's world: where each series' routines are (the roles table) and the league objects the case lists work on.
// The 26-country career (benchmarks/world/multi-week) holds live Serie A, B, C1/A and C1/B; its database holds the records of the
// three C2 series but no objects for them, so prepare_world makes them the way SETUP 0x103526a0 does: a fresh allocation of the
// object's size from the guest allocator (0x10773520), the series' constructor (r3 the object, r4 the season's year, r5 the record
// at records + id * 0x6c, the id read from the series' counter global) run as the original, and the pointer stored in the
// competition table's slot of that id. Every pointer comes from the state; nothing is made up.
#include "league_engine_checks.hpp"
#include "league_engine_adapter.hpp"
#include "routine_check.hpp"
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace cm::aot::league_engine_checks {
namespace {
World the_world;
const std::vector<RoleRow> rows = {
#include "league_engine_checks_roles.inc"
};
// SETUP's TOC slots: the competition table (cell), its count (cell), the records (cell) and, per series, the word holding the next
// record id of that series (A, B, C1A, C1B, C2A, C2B, C2C).
constexpr std::int32_t competitions_slot = -0x7b5c, count_slot = -0x7b60, records_slot = -0x7bbc;
constexpr const auto& id_slots = id_slot;
constexpr std::uint32_t new_object = 0x10773520;
// The last dispatches (target, return address) while the world is built: printed when a constructor fails, to show where.
std::pair<std::uint32_t, std::uint32_t> recent[24];
unsigned recent_count = 0;
bool (*previous_probe)(State&) = nullptr;
// The league base's start-up (vtable +0x20, 0x104a6850) tries to open a file named after the competition (0x10739de0): the
// checker's disk has none, so the open answers null as it does for a competition without one.
constexpr std::uint32_t open_file = 0x10739de0;
bool recording_probe(State& s) {
    if (s.pc == open_file) {
        guest::Cpu(s).set(3, 0);
        s.pc = s.r<4>(4128);
        return true;
    }
    if (s.pc < 0x10770000) recent[recent_count++ % 24] = {s.pc, std::uint32_t(s.r<4>(4128))};
    return previous_probe && previous_probe(s);
}

// The program's TOC (0x108bba90, what Scenario::toc reads): a snapshot taken inside a call holds another r2, and a native routine
// (the allocator) may leave it clobbered, so each call sets it as the original's callers do.
constexpr std::uint32_t program_toc = 0x108bba90;
std::uint32_t call_guest(State& s, std::uint32_t entry, std::initializer_list<std::uint32_t> arguments, bool original) {
    guest::Cpu c(s);
    c.set(2, program_toc);
    unsigned n = 3;
    for (const auto argument : arguments) c.set(n++, argument);
    c.set_lr(return_sentinel);
    s.pc = entry;
    s.budget = s.executed + 4'000'000'000ULL;
    if (original) run_original_body(s, entry, league_engine_declining);
    else run_until(s, return_sentinel);
    return std::uint32_t(c.r(3));
}
}

std::uint32_t original_call(State& s, std::uint32_t entry, std::initializer_list<std::uint32_t> arguments) {
    const auto registers = s.registers;
    const auto pc = s.pc;
    guest::Cpu c(s);
    c.set(2, program_toc);
    unsigned n = 3;
    for (const auto argument : arguments) c.set(n++, argument);
    c.set_lr(return_sentinel);
    s.pc = entry;
    s.budget = s.executed + 4'000'000'000ULL;
    league_engine_run_original(s, entry);
    const auto result = std::uint32_t(c.r(3));
    s.registers = registers;
    s.pc = pc;
    return result;
}

const std::vector<RoleRow>& role_rows() { return rows; }
std::uint32_t entry_of(Series series, Role role) {
    for (const auto& row : rows) if (row.series == series && row.role == role) return row.entry;
    return 0;
}
const World& world() { return the_world; }

void prepare_world(State& s) {
    const Scenario scenario{s};
    World& w = the_world;
    const auto table = scenario.global(competitions_slot), count = scenario.global(-0x7b60), records = scenario.global(records_slot);
    if (!table || !records) throw std::runtime_error("The state has no competition table");
    (void)count_slot;
    const auto saved_declining = league_engine_declining;
    const auto saved_registers = s.registers;
    // The world is made of the originals, whatever the engine under test routes.
    league_engine_declining = true;
    previous_probe = dispatch_probe;
    dispatch_probe = recording_probe;
    for (unsigned n = 0; n < series_count; ++n) {
        auto& series = w.series[n];
        series.id = scenario.global(id_slots[n]);
        series.record = records + series.id * 0x6c;
        auto object = series.id < count ? scenario.r32(table + series.id * 4) : 0;
        if (object && scenario.r32(object) != w.vtable[n]) object = 0;  // another competition's: not this series
        if (object) w.year = w.year ? w.year : scenario.u16(object + 0x40);
        series.object = object;
    }
    if (!w.year) w.year = 2002;
    for (unsigned n = 0; n < series_count; ++n) {
        auto& series = w.series[n];
        if (!series.object) {
            try {
                if (series.id >= count) throw std::runtime_error("the id is past the competition table");
                const auto object = call_guest(s, new_object, {w.objects_size(Series(n))}, false);
                if (!object) throw std::runtime_error("the allocation failed");
                call_guest(s, w.ctor[n], {object, w.year, series.record}, true);
                s.memory.write<4>(table + series.id * 4, object);
                series.object = object;
                series.built = true;
            } catch (const std::exception& error) {
                std::fprintf(stderr, "world: series %s could not be built (%s); last dispatches:", series_name[n], error.what());
                for (unsigned k = recent_count > 24 ? recent_count - 24 : 0; k < recent_count; ++k)
                    std::fprintf(stderr, " %x(<-%x)", recent[k % 24].first, recent[k % 24].second);
                std::fprintf(stderr, "\n");
            }
        }
        if (series.object) {
            series.clubs = scenario.u16(series.object + 0x3e);
            series.stages = std::int32_t(scenario.r32(series.object + 0x30));
        }
        std::fprintf(stderr, "world: %-3s %s object %08x record %08x id %u clubs %u last stage %d\n", series_name[n], series.built ? "built" : "live ",
                     series.object, series.record, series.id, series.clubs, series.stages);
    }
    // The career was configured under the cm0102 edition's English rules (three places each way between the Third Division and the
    // Conference: the Third's +0xc3 is 3). Under the shipped rules (CM_ENGLISH_RULES_ORIGINAL, the comparison with the original) the
    // Third's season holds one, as the original's configure leaves it: the Premier League's exchange reads the stored byte.
    if (std::getenv("CM_ENGLISH_RULES_ORIGINAL") && w.series[english_third].object)
        s.memory.write<1>(w.series[english_third].object + 0xc3, 1);
    dispatch_probe = previous_probe;
    s.registers = saved_registers;
    league_engine_declining = saved_declining;
}
}
