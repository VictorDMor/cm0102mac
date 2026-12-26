#include "fixture.hpp"
#include "match_replay.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"
#include "compat/officials_manager/access.hpp"

namespace cm::checks::officials_manager {
namespace {
using World = DeterministicWorld<owner::entries, officials_manager_diagnostics, RandomDraws::compare>;

// Use an active domestic league with a real list large enough to exercise
// the batch reset, and a real table of officials, names and nations.
Word domestic_league(guest::Cpu& c, Word manager) {
    const auto table = c.u32(c.toc(-0x7b5c));
    const auto competitions = c.u32(c.toc(-0x7bbc));
    for (Word i = 0; i < c.u32(c.toc(-0x7b60)); ++i) {
        const Word item = competitions + 108 * i;
        const Word nation = c.u32(item + 8);
        const Word league = c.u32(table + 4 * i);
        if (!nation || !league || c.i8(league + 66) != 1) continue;
        const auto group = c.u32(manager + 12) + 260 * c.u32(nation + 104);
        for (int j = 0; j < c.i16(group + 16); ++j) {
            const auto row = group + 16 * j;
            if (c.u32(row + 32) == i && c.i32(row + 24) > 8) return item;
        }
    }
    throw std::runtime_error("Expected a domestic officials group");
}

// Limit a private copy to one country and two leagues. Reuse its
// allocated table so the allocator really frees and grows the pool.
void rebuild(State& initial) {
    guest::Cpu c(initial);
    const Word manager = owner::current(c).at, rows = c.u32(c.toc(-0x7ab4));
    const Word event = domestic_league(c, manager);
    const Word source = c.u32(event + 8), leagues = c.u32(c.toc(-0x7b5c));
    const Word all = c.u32(c.toc(-0x7bbc)), nation = c.u32(c.toc(-0x7b98));
    const Word group = c.u32(manager + 12) + 260 * c.u32(source + 104);
    require(c.u32(nation + 104) == 0 && c.u32(nation + 116), "Expected a continental nation");
    constexpr Word fresh = world_scratch + 0x8100, table = fresh + 64;
    Word selected = 0;
    for (int i = 0; i < c.i16(group + 16) && selected < 2; ++i) {
        const Word id = c.u32(group + 16 * i + 32);
        require(id < c.u32(c.toc(-0x7b60)) && id < 0x7000 / 4, "League outside scratch table");
        const Word league = c.u32(leagues + id * 4);
        if (!league || c.i8(league + 66) != 1) continue;
        c.put32(table + id * 4, league);
        c.put32(all + id * 108 + 8, nation);
        ++selected;
    }
    require(selected == 2, "Expected two occupied domestic competition slots");
    c.put32(c.toc(-0x7b5c), table);
    c.put32(c.toc(-0x7b04), 1);
    c.put32(c.toc(-0x7528), 6);
    for (Word i = 0; i < 6; ++i) {
        c.put32(rows + 44 * i + 12, nation);
        c.put16(rows + 44 * i + 26, 0);
    }
    World world(initial);
    world.invoke(0x102d1600, {fresh});
    guest::Cpu current(world.state());
    const auto rebuilt = current.u32(fresh + 12), n = current.u32(fresh + 4);
    require(n > 6 && n == current.u32(rebuilt + 4) && current.u16(rebuilt + 16) == 2, "Rebuilt pool");
    const Word expanded = current.u32(current.toc(-0x7ab4));
    for (Word i = 0; i < n; ++i)
        require(current.u32(expanded + i * 44) == i && !current.u8(current.u32(fresh + 8) + i), "Pool index");
    world.compare("Rebuilt pool");
    world.invoke(0x102d0dc0, {fresh, 0});
    world.compare("Freed pool");
    const auto& d = officials_manager_diagnostics(world.state());
    const auto& calls = match_pc_profile_enabled() ? d.profile_original_calls : d.returns;
    for (Word entry : {0x102d36c0u, 0x102d1e30u, 0x102d58f0u, 0x102d5970u, 0x102d59e0u})
        require(calls.at(owner::Index::find(entry)), "Missing nested call " + hex_address(entry));
    std::cout << "Rebuilt " << n << " officials with all three sort callbacks\n";
}

void exercise_world(State& initial) {
    guest::Cpu c(initial);
    c.set(2, toc);
    constexpr Word submitted = world_scratch;
    map_world_scratch(initial, submitted, 0x10000);
    const Word manager = owner::current(c).at, rows = c.u32(c.toc(-0x7ab4));
    require(manager && c.u32(manager + 4) > 1 && rows && c.u32(rows) == 0, "Expected loaded officials");
    c.put32(submitted, 0);
    c.put32(submitted + 4, 0x01070800);
    const Word event = domestic_league(c, manager);
    constexpr Word game = submitted + 0x40, club = game + 0x40, selection = game + 0x100, report = game + 0x200;
    c.put32(game + 20, event);
    c.put32(game + 28, club);
    c.put32(game + 32, club);
    c.put32(club + 44, c.u32(event + 8));
    c.put16(selection, 0xffff);
    c.put32(c.toc(-0x7b84), c.u32(c.toc(-0x7b88))); // refill on the next draw
    World world(initial);
    guest::Cpu current(world.state());
    world.invoke(0x102d15d0, {manager});
    world.invoke(0x102d36b0, {manager, rows});
    world.invoke(0x102d5a50, {rows});
    world.invoke(0x102d51a0, {manager, rows});
    world.invoke(0x102d4590, {manager, submitted});
    require(world.invoke(0x102d5880, {manager, rows}) == 8, "Grade submission");
    world.invoke(0x102d58c0, {manager, rows});
    require(current.f(1) == 8, "Grade average");
    world.invoke(0x102d5970, {rows, rows + 44});
    world.invoke(0x102d59e0, {rows, rows + 44});
    world.invoke(0x102d23b0, {90000});
    require(world.invoke(0x102d2930, {manager, game, selection}) == 1 &&
            current.u16(selection) < c.u32(manager + 4), "Domestic appointment");
    const auto number = world.invoke(0x102d55f0, {manager, event});
    const auto copied = world.invoke(0x102d5220, {manager, event, report});
    require(number > 8 && number <= 100 && number == std::min<Word>(100, copied), "Competition grades");
    require(world.invoke(0x102d46c0, {manager, event}) == 1, "Season turnover");
    require(world.state().rng_calls != decltype(State::rng_calls){}, "No pool refill");
    world.compare("Officials");
    world.check_corruption(c.u32(manager) + 16);
}
} // namespace
} // namespace cm::checks::officials_manager
int main(int argc, char** argv) try {
    using namespace cm::checks::officials_manager;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise_world(*state);
    rebuild(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
