#include "compat/zipdir/member.hpp"
#include "match_replay.hpp"
#include "month_ratings_adapter.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::monthly {
using namespace cm::checks::isolated;
using namespace cm::aot::zipdir;
using World = DeterministicWorld<month_ratings::entries, month_ratings_diagnostics>;

constexpr Word table = world_scratch, staff = table + 0x200, clubs = table + 0x800, division = table + 0x100,
               results = table + 0x2000, starter = results + 0x194 + 10 * 0x4c, reserve = starter + 0x4c,
               extra = table + 0x1600, young = table + 0x1200, moved = young + 64,
               reader = table + 0x4000, writer = reader + Member::bytes, bytes = 4 + 2 * 12 + 1 + 2;

void seed(State& initial) {
    map_world_scratch(initial, table, 0x150000);
    guest::Cpu c(initial);
    c.set(2, toc);
    c.put32(toc - 0x7be0, table + 64);
    c.put32(toc - 0x7be4, table + 68);
    c.put32(table + 64, staff);
    c.put32(table + 68, 6);
    c.put32(division, 11);
    c.put32(division + 4, 12);
    for (Word id : {2, 3, 4}) {
        const Word person = staff + 0x70 * id, club = clubs + 0x248 * id;
        c.put32(person, id);
        c.put32(person + 0x24, club);
        c.put16(person + 0x5c, id == 2 ? 27 : 20);
        c.put32(club + 0x30, id == 4 ? division + 4 : division);
    }
    const auto row = [&](Word at, Word id, Word games, Word rating) {
        c.put32(at, id);
        c.put32(at + 4, 11);
        c.put16(at + 8, games * rating);
        c.put8(at + 10, games);
        c.put8(at + 11, id == 2 ? 27 : 20);
    };
    for (Word h : {young, moved}) {
        c.put32(h, h + 16);
        c.put32(h + 4, 1);
        c.put32(h + 8, 1);
        row(h + 16, h == young ? 3 : 4, 3, 8);
    }
    for (Word side : {0, 0x664})
        for (Word i = 0; i < 20; ++i) c.put8(results + side + 0x194 + i * 0x4c + 0x1d, 0xfb);
    for (Word line : {starter, reserve, extra}) {
        c.put32(line, line == starter ? 2 : line == reserve ? 3 : 4);
        c.put8(line + 0x1d, line == starter ? -4 : 6);
        c.put8(line + 0x32, line == starter ? -1 : 65);
        c.put8(line + 0x35, line == starter ? 9 : 5);
    }
    c.put8(writer + Member::format, rules::compressed);
    c.put8(writer + Member::mode, 1);
    c.put32(writer + Member::members, 1);
    c.put8(reader + Member::format, rules::compressed);
    c.put32(reader + Member::members, 1);
    c.put32(Member{reader}.entry(0) + Directory::length, bytes);
    c.put32(reader + Member::available, bytes + 1);
    const Word input = reader + Member::in;
    c.put32(input, 2);
    row(input + 4, 2, 2, 9);
    row(input + 16, 3, 2, 5);
    c.put8(input + 28, 11);
    c.put8(input + 29, 7);
    // 2001 is 0x07d1. Escape the last byte in the compressed member.
    c.put8(input + 30, 0x81);
    c.put8(input + 31, 0xd1);
}

void exercise(State& initial) {
    seed(initial);
    World world(initial);
    guest::Cpu c(world.state());
    require(world.invoke(0x10443850, {table, reader}) == table, "Load monthly archive");
    const Word rows = c.u32(table);
    require(rows && c.u32(table + 4) == 2 && c.u32(table + 8) == 2 && c.u8(table + 12) == 11 &&
                c.u16(table + 14) == 2001 && c.u32(rows) == 2 && c.u32(rows + 12) == 3, "Monthly records");
    const auto pick = [&](Word h, Word league, Word age) {
        const Word row = world.invoke(0x10444180, {h, league, age});
        return row ? c.u32(row) : Word(-1);
    };
    // With two games each, the comparator returns equality. The real
    // heapsort reverses two equal rows on every selection.
    require(pick(table, 11, -1) == 3 && pick(table, 11, -1) == 2, "Two appearances, averages 9 and 5");
    world.invoke(0x10443e20, {table, 0, results});
    require(c.u8(rows + 10) == 3 && c.u16(rows + 8) == 27 && c.u8(rows + 22) == 3 &&
                c.u16(rows + 20) == 15, "Starter and substitute both receive credit");
    require(pick(table, 11, -1) == 2 && pick(table, 11, -1) == 2, "Three appearances, averages 9 and 5");
    require(pick(young, 11, 21) == Word(-1) && pick(table, 11, 21) == 3,
            "A single older candidate counts on successive passes");
    require(pick(moved, 11, -1) == Word(-1) && pick(moved, 12, -1) == Word(-1) && pick(moved, -1, -1) == 4,
            "Changed divisions exclude the previous and current league until reset");
    world.compare("Monthly selection and sort callback");

    require(world.invoke(0x10443c20, {table, writer}) == 1 && c.u32(writer + Member::position) == bytes &&
                c.u32(Member{writer}.entry(0) + Directory::length) == bytes, "Monthly archive size");
    // Finish the pending byte of the first table with the next table's count.
    world.invoke(0x10443c20, {table, writer});
    world.compare("Compressed monthly archive");
    const Word length = c.u32(writer + Member::buffered);
    require(length && length < 128, "Compressed length");
    const auto encoded = world.state().memory.copy_out(writer + Member::out, length);
    const auto expected = world.state().memory.copy_out(rows, 24);

    world.invoke(0x10443f70, {table, extra});
    require(c.u32(table + 4) == 3 && c.u32(table + 8) == 302 && pick(table, 12, -1) == 4,
            "Append in current division after reload");
    world.invoke(0x10443f00, {table, 0, 2002});
    require(!c.u32(table) && !c.u32(table + 4) && !c.u32(table + 8) && !c.u8(table + 12) &&
                c.u16(table + 14) == 2002, "January rollover");
    world.invoke(0x10443e20, {table, 0, results});
    require(c.u32(table + 4) == 2 && c.u32(table + 8) == 300, "New monthly table");
    world.invoke(0x104438b0, {table, 0});
    world.compare("Monthly rollover and destruction");
    std::cout << "Monthly history " << world.checked_calls() << " calls before reload\n";
    world.check_corruption(table + 14);

    initial.memory.copy_in(reader + Member::in, encoded);
    guest::Cpu(initial).put32(reader + Member::available, length);
    World restored(initial);
    restored.invoke(0x10443850, {table, reader});
    guest::Cpu loaded(restored.state());
    require(loaded.u8(table + 12) == 11 && loaded.u16(table + 14) == 2001 && loaded.u32(table + 4) == 2 &&
                restored.state().memory.copy_out(loaded.u32(table), 24) == expected, "Monthly round trip");
    restored.invoke(0x104438b0, {table, 0});
    restored.compare("Reload monthly ratings");
}
} // namespace cm::checks::monthly

int main(int argc, char** argv) try {
    using namespace cm::checks::monthly;
    require(argc == 2, "Expected a captured week");
    auto initial = std::make_unique<State>();
    load_match_snapshot(*initial, argv[1]);
    exercise(*initial);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
