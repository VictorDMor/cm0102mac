#include "setup_start_adapter.hpp"
#include "match_replay.hpp"
#include "support/deterministic_world.hpp"

namespace cm::checks::new_game {
using namespace cm::checks::isolated;
void exercise(State& initial) {
    guest::Cpu c(initial);
    c.set(2, toc);
    const Word nations = c.u32(c.toc(-0x7b98));
    const Word count = c.u32(c.toc(-0x7b04));
    require(nations && count && count < 1000, "Missing captured nations");
    constexpr int slots[] = {-0x7a10, -0x7a10, -0x7a00, -0x7af4, -0x7a14, -0x7a18,
                             -0x750c, -0x7a28, -0x7504, -0x79fc, -0x7514};
    for (Word language = 0; language < std::size(slots); ++language) {
        const auto id = c.u32(c.toc(slots[language]));
        require(id < count, "Invalid nation ID");
        c.put8(toc - 0x35ac, language);
        if (!language) c.put16(c.toc(-0x7bb0) + 0x25819e, 10); // Select All via the fallback command.
        DeterministicWorld<setup_start::entries, setup_start_diagnostics> world(initial);
        require(world.invoke(0x10343200, {}) == 1, "Selection result");
        guest::Cpu current(world.state());
        require(current.u32(c.toc(-0x64c4)) == nations + id * 0x128 && current.u32(c.toc(-0x62b8)) == 1 &&
                    current.u32(c.toc(-0x62b4)) == 1,
                "Selection totals");
        for (Word i = 0; i < count; ++i)
            require(current.u8(nations + i * 0x128 + 0x120) == (i == id ? 2 : 0), "Selected nation");
        world.compare("Default nation");
        if (!language) {
            world.invoke(0x10335330, {});
            world.compare("New Game with resident database");
            world.invoke(0x10341730, {nations + id * 0x128});
            world.compare("Nation in use");
            require(world.invoke(0x103366f0, {Word(-1)}) == Word(-11), "Select All result");
            world.compare("League selection");
            require(current.u32(c.toc(-0x62b4)) > 1, "Select All missed available leagues");
            world.invoke(0x10337360, {});
            world.compare("Select Start Season opener");
            world.check_corruption(nations + id * 0x128 + 0x120);
        }
    }
    std::cout << "New Game: compared resident database and 11 language choices over " << count << " nations\n";
}
} // namespace cm::checks::new_game
int main(int argc, char** argv) try {
    using namespace cm::checks::new_game;
    require(argc == 2, "Expected captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
