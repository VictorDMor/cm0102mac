#include "award_base_adapter.hpp"
#include "match_replay.hpp"
#include "support/award_history.hpp"
#include "support/world_scratch.hpp"
#include <algorithm>

namespace cm::checks::recognition {
using namespace cm::checks::isolated;
using World = DeterministicWorld<award_base::entries, award_base_diagnostics, RandomDraws::compare>;
constexpr Word object = world_scratch;

#include "league.hpp"

void player(const State& snapshot, bool foreign) {
    auto initial = clone(snapshot);
    map_world_scratch(*initial, object, 4096);
    guest::Cpu cpu(*initial);
    cpu.set(2, toc);
    const auto staff = cpu.u32(cpu.toc(-0x7be0)), club = cpu.u32(staff + 36), profile = cpu.u32(staff + 20);
    const auto home = cpu.u32(staff + 12), other = cpu.u32(staff + 1142 * 112 + 12);
    require(profile && cpu.u32(club) == 1580 && cpu.u32(club + 44) == home && home != other && other,
            "Newcastle player and a second nationality");
    require(cpu.u32(cpu.u32(cpu.toc(-0x7b40)) + 0x988), "Active recruitment service");
    if (foreign) cpu.put32(staff + 12, other);
    World world(*initial);
    world.invoke(0x10435ba0, {object, 7, 2, 19, 4000, 500, 7, 0}, {1});
    guest::Cpu c(world.state());
    require(c.u32(object) == c.toc(-0x6208) && c.u32(c.u32(object + 8)) == 19 &&
                c.u32(c.u32(object + 12)) == 7 && c.u16(object + 24) == 4000 &&
                c.u16(object + 26) == 500 && c.u8(object + 28) == 1, "Construct the weekly prize");
    for (Word entry : {0x10436050, 0x10436060, 0x10436070})
        require(world.invoke(entry, {object, 0, 0, 0}) == object, "Base virtual method");
    auto check = [&](Word national, Word current, Word international) {
        require(c.u16(profile + 8) == national && c.u16(profile + 10) == current &&
                    c.u16(profile + 12) == international, "Reputation after recognition");
    };
    check(7450, 7450, 3000);
    world.invoke(0x10435c50, {staff, club, 4000, 500, 1});
    check(foreign ? 7562 : 7850, 7850, 3025);
    world.compare("Premier League team of the week");
    // With no club, even the home player follows the foreign rule.
    // The world prize raises the international figure to its floor.
    world.invoke(0x10435c50, {staff, 0, 9000, 8000, 1});
    check(8500, 9000, 8000);
    world.compare("World honour without a club");
    world.invoke(0x10435c50, {staff, club, 9000, 8000, 1});
    check(foreign ? 8925 : 9400, 9900, 8400);
    world.invoke(0x10435c50, {staff, club, 9000, 8000, 1});
    check(foreign ? 9350 : 10000, 10000, 8800);
    world.invoke(0x10435c00, {object, 0});
    world.compare("Reputation caps and base destructor");
    std::cout << "Shared award " << world.checked_calls() << " calls, foreign=" << foreign << '\n';
    world.check_corruption(profile + 10);
}
} // namespace cm::checks::recognition

int main(int argc, char** argv) try {
    using namespace cm::checks::recognition;
    require(argc == 2 || (argc == 3 && std::string_view(argv[2]) == "--league"), "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    if (argc == 3) {
        for (Word rank : {0, 1, 2}) election(*state, rank, 317);
        election(*state, 0, 318);
        for (Word value : {5499, 5500, 5501, 9700}) election(*state, 0, 317, value);
    } else {
        player(*state, false);
        player(*state, true);
    }
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
