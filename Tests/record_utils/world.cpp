#include "fixture.hpp"
#include "match_replay.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"
#include "record_utils_adapter.hpp"

namespace cm::checks::record_utils {
namespace {
// Use the loaded name tables, NEWS storage, calendar and localizer.
// Only the controlled fixture, messages and destinations occupy new memory.
void exercise_world(State& initial) {
    constexpr Word base = world_scratch, match = base, home = base + 0x100, away = base + 0x200, win = base + 0x300,
                   loss = base + 0x340, person = base + 0x380, total = base + 0x3c0, item = base + 0x400,
                   put = base + 0x500, get = base + 0x501, restored = base + 0x600, label = base + 0x800,
                   duration = base + 0x900;
    guest::Cpu c(initial);
    c.set(2, toc);
    map_world_scratch(initial, base, 0x1000);
    const auto people = c.u32(c.toc(-0x7be0));
    const auto staff_count = c.u32(c.toc(-0x7be4));
    Word id = 0;
    while (id < staff_count && (!c.u32(people + id * 0x70 + 0x2c) || !c.u16(people + id * 0x70 + 0x36))) ++id;
    const Word staff = people + id * 0x70;
    require(id < staff_count && c.u32(staff) == id, "No dated staff identity in the capture");
    c.put32(home, 31);
    c.put32(away, 32);
    c.put32(home + 0x3c, 1);
    c.put32(match, 17);
    c.put32(match + 8, 43);
    c.put32(match + 0xc, 31);
    c.put32(match + 0x10, 32);
    c.put32(match + 0x18, 0);
    c.put32(match + 0x1c, home);
    c.put32(match + 0x20, away);
    c.put16(match + 0x28, 2002);
    c.put16(match + 0x2a, 44);
    c.put16(match + 0x30, 2);
    c.put16(match + 0x32, 7);
    c.put16(match + 0x43, 0x0401);
    c.put16(match + 0x47, 0xffff);
    c.put32(total, 57);
    c.put16(total + 4, 110);
    c.put16(total + 6, 2000);
    c.put16(total + 12, 44);
    c.put16(total + 14, 2002);
    c.put8(put, 1);
    c.put8(get, 1);
    c.put32(item + 8, 0x12241224);
    c.put32(item + 8 + 4 * 23, 0x56655665);
    for (unsigned i = 0; i < 0x100; ++i) c.put8(restored + i, 0xa5);

    DeterministicWorld<owner::entries, record_utils_diagnostics> world(initial);
    guest::Cpu current(world.state());
    require(world.invoke(0x1030d4a0, {match, home, win}) && world.invoke(0x1030d4a0, {match, away, loss}), "Fixture sides");
    require(current.u16(win + 28) == 0x0401 && current.u16(loss + 28) == 0x0104 && current.u8(win + 16) == 1 &&
                current.u8(loss + 16) == 2,
            "Score orientation " + hex_address(current.u16(win + 28)) + " " + hex_address(current.u16(loss + 28)) +
                " venues " + hex_address(current.u8(win + 16)) + " " + hex_address(current.u8(loss + 16)));
    require(world.invoke(0x1030e790, {win}) == 3 && std::int8_t(world.invoke(0x1030e790, {loss})) == -3, "Result codes");
    require(world.invoke(0x1030d860, {win, loss}) && world.invoke(0x1030d960, {loss, win}) && !world.invoke(0x1030da60, {win, loss}),
            "Margins and tied totals");
    require(world.invoke(0x1030d6e0, {staff, person}) && current.u32(person + 12) == id &&
                current.u32(person + 4) == c.u32(c.u32(staff + 0x2c) + 0x20),
            "Staff name directory");
    world.compare("Summaries");
    require(world.invoke(0x1030dcd0, {win, item, put}) && current.u8(put) == 12, "Write match");
    require(world.invoke(0x1030e110, {person, item, put}) && current.u8(put) == 18, "Write person");
    require(world.invoke(0x1030e450, {total, item, put}) && current.u8(put) == 23, "Write dated total");
    require(current.u32(item + 8) == 0x12241224 && current.u32(item + 8 + 4 * 23) == 0x56655665,
            "Changed adjacent news word");
    world.compare("Written news");
    require(world.invoke(0x1030dee0, {item, get, restored}) && current.u8(get) == 12, "Read match");
    require(world.invoke(0x1030e2a0, {item, get, restored + 0x40}) && current.u8(get) == 18, "Read person");
    require(world.invoke(0x1030e5d0, {item, get, restored + 0x80}) && current.u8(get) == 23, "Read dated total");
    const auto same = [&](Word from, Word to, unsigned bytes) {
        const auto& memory = world.state().memory;
        require(memory.copy_out(from, bytes) == memory.copy_out(to, bytes), "Round trip " + hex_address(from));
    };
    same(win, restored, 5);
    same(win + 8, restored + 8, 9);
    same(win + 20, restored + 20, 10);
    same(win + 32, restored + 32, 4);
    same(person, restored + 0x40, 20);
    same(total, restored + 0x80, 8);
    same(total + 12, restored + 0x8c, 4);
    for (auto pad : {5, 6, 7, 17, 18, 19, 30, 31, 0x55, 0x56, 0x57, 0x89, 0x8a, 0x8b, 0x91, 0x92, 0x93})
        require(current.u8(restored + pad) == 0xa5, "Overwrote date or field padding");
    world.compare("Decoded news");
    for (auto venue : {1u, 2u, 3u})
        require(world.invoke(0x1030db50, {venue, label, 128}) && current.u8(label), "Venue label");
    require(world.invoke(0x1030e880, {60, duration, 128, 0}) && current.u8(duration), "Numeric duration");
    require(world.invoke(0x1030e880, {60, duration + 128, 128, 1}) && current.u8(duration + 128), "Approximate duration");
    world.compare("Text");
    std::cout << "Record world: " << owner::entries.size() << " entries, " << world.checked_calls()
              << " calls, 22 news words round-tripped\n";
    world.check_corruption(restored + 28);
}
} // namespace
} // namespace cm::checks::record_utils
int main(int argc, char** argv) try {
    using namespace cm::checks::record_utils;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise_world(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
