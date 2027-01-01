#include "compat/zipdir/member.hpp"
#include "match_replay.hpp"
#include "support/award_history.hpp"
#include "support/world_scratch.hpp"
#include "year_ratings_adapter.hpp"

namespace cm::checks::annual {
using namespace cm::checks::isolated;
using namespace cm::aot::zipdir;
using World = DeterministicWorld<year_ratings::entries, year_ratings_diagnostics>;

#include "french_calendar.hpp"

void exercise(State& initial) {
    constexpr Word table = world_scratch, before = table + 32, today = before + 4, slot = table + 64,
                   staff = table + 128, recent = staff + 0x400, team = recent + 64, country = team + 0x200,
                   match = table + 0x1000, result = table + 0x2000, reader = table + 0x4000,
                   writer = reader + Member::bytes;
    map_world_scratch(initial, table, 0x150000);
    guest::Cpu c(initial);
    c.set(2, toc);
    c.put16(before, 169);
    c.put16(today, 170);

    // One 24-byte row in a compressed archive, initially all literal bytes.
    constexpr Word size = 28;
    c.put8(reader + Member::format, rules::compressed);
    c.put32(reader + Member::members, 1);
    c.put32(Member{reader}.entry(0) + Directory::length, size);
    c.put32(reader + Member::available, size);
    c.put32(reader + Member::in, 1);
    c.put32(reader + Member::in + 4, 2);
    c.put8(reader + Member::in + 18, 9);
    c.put8(reader + Member::in + 27, 0x56);
    c.put8(writer + Member::mode, 1);
    c.put8(writer + Member::format, rules::compressed);
    c.put32(writer + Member::members, 1);

    c.put32(toc - 0x7be0, slot);
    c.put32(toc - 0x7be4, slot + 4);
    c.put32(slot, staff);
    c.put32(slot + 4, 10);
    c.put16(recent + 10, 2001);
    c.put32(match, Word(-2));
    c.put32(match + 0x1c, team);
    c.put32(team + 0x2c, country);
    c.put16(team + 0x1ec, 8000);
    c.put16(country + 0xac, 7001);
    for (Word side = 0; side < 2; ++side)
        for (Word i = 0; i < 20; ++i) c.put32(result + side * 0x664 + 0x194 + i * 0x4c, Word(-1));
    // Both players pass the actual awards filter. Only the starter who
    // left the field is credited, even though the replacement has a grade.
    constexpr Word starter = result + 0x194 + 10 * 0x4c, substitute = starter + 0x4c;
    for (Word id : {2, 3}) {
        c.put32(staff + 0x70 * id, id);
        c.put32(staff + 0x70 * id + 0x14, recent);
        const Word line = id == 2 ? starter : substitute;
        c.put32(line, id);
        c.put8(line + 0x1d, id == 2 ? -4 : 6);
        c.put8(line + 0x35, 7);
    }
    constexpr Word ranking = table + 0x3000, rows = ranking + 32, outputs = ranking + 0x200;
    c.put32(ranking, rows);
    c.put32(ranking + 4, 5);
    c.put32(ranking + 8, 5);
    for (Word i = 0; i < 5; ++i) {
        const Word player = staff + (i + 1) * 112, row = rows + i * 24;
        c.put32(player, i + 1);
        c.put32(player + 36, team);
        c.put32(row, i + 1);
        c.put8(row + 14, i < 3 ? 30 : i == 3 ? 15 : 5);
        for (Word field : {8, 10, 12, 16, 18, 20}) c.put16(row + field, 15 - 3 * i);
    }
    World world(initial);
    guest::Cpu live(world.state());
    require(world.invoke(0x1044e220, {table, 170, reader}) == table, "Read annual table");
    const auto first = live.u32(table);
    require(first && live.u32(table + 4) == 1 && live.u32(table + 8) == 1 && live.u32(first) == 2 &&
                live.u8(first + 14) == 9, "Loaded player and appearances");
    world.invoke(0x1044e5a0, {table, match, result, c.toc(-0x6200)});
    require(live.u32(table + 4) == 1 && live.u8(first + 14) == 10 && live.u16(first + 8) == 4,
            "Starter and substitute boundary");
    world.compare("Annual appearance");
    require(world.invoke(0x1044e480, {table, writer}) == 1 && live.u32(writer + Member::position) == size &&
                live.u32(Member{writer}.entry(0) + Directory::length) == size, "Annual save size");
    // The next count starts with a zero, ending the pending nonzero
    // padding byte of the first table. Reuse exactly that first member.
    world.invoke(0x1044e480, {table, writer});
    world.compare("Compressed annual tables");
    const auto bytes = live.u32(writer + Member::buffered);
    require(bytes && bytes < 128, "Compressed data");
    const auto encoded = world.state().memory.copy_out(writer + Member::out, bytes);
    const auto expected = world.state().memory.copy_out(first, 24);

    world.invoke(0x1044e6c0, {table, substitute, match, team});
    require(live.u32(table + 4) == 2 && live.u32(table + 8) == 401 && live.u32(live.u32(table) + 24) == 3,
            "Append after reload grows the table");
    world.invoke(0x1044ec10, {table, before});
    require(live.u32(table + 4) == 2, "Premature reset");
    world.invoke(0x1044ec10, {table, today});
    require(!live.u32(table) && !live.u32(table + 4) && !live.u32(table + 8), "Release at reset day");
    world.invoke(0x1044e5a0, {table, match, result, c.toc(-0x6200)});
    require(live.u32(table + 4) == 1 && live.u32(table + 8) == 400 && live.u8(live.u32(table) + 14) == 1,
            "First match of the next year");
    world.invoke(0x1044e270, {table, 0});
    world.compare("Growth, reset and destruction");
    constexpr Word all = Word(-1);
    for (Word order = 0; order < 6; ++order) {
        const auto out = outputs + 24 * order;
        const auto verify = [&](Word at) {
            unsigned chosen = 0;
            for (Word i = 0; i < 3; ++i) {
                const auto row = live.u32(at + 4 * i), id = live.u32(row);
                require(live.u8(row + 14) == 30 && id > 0 && id <= 3, "Only first-pass players");
                chosen |= 1u << id;
            }
            require(chosen == 14, "Three distinct players");
        };
        require(world.invoke(0x1044ec90, {ranking, out, 3, all, all, all, all, all}, {order, all}) == 3,
                "Country selection");
        verify(out);
        // A second sort can move tied records. Check the IDs at each return.
        require(world.invoke(0x1044efb0, {ranking, out + 12, 3, all, 0, order, 0}) == 3, "Regional selection");
        verify(out + 12);
    }
    world.compare("All six annual orders through both sort calls");
    std::cout << "Annual history and selection " << world.checked_calls() << " calls before reload\n";
    world.check_corruption(table + 12);

    initial.memory.copy_in(reader + Member::in, encoded);
    c.put32(reader + Member::available, bytes);
    World restored(initial);
    restored.invoke(0x1044e220, {table, 364, reader});
    guest::Cpu loaded(restored.state());
    require(loaded.u16(table + 12) == 364 && loaded.u32(table + 4) == 1 &&
                restored.state().memory.copy_out(loaded.u32(table), 24) == expected, "Annual archive round trip");
    restored.invoke(0x1044e270, {table, 0});
    restored.compare("Annual reload");
}
} // namespace cm::checks::annual

int main(int argc, char** argv) try {
    using namespace cm::checks::annual;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    frenchCalendar(*state, false);
    frenchCalendar(*state, true);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
