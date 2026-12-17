#include "world.hpp"
#include "match_replay.hpp"
#include "routine_check.hpp"

namespace cm::checks::schedule::world {
namespace {
void setup(State& s, const World& game, Word entry, unsigned variant) {
    if (entry == initial_manager || entry == advance_player) return game.prepare(s, entry, variant);
    guest::Cpu c(s);
    c.set({{3, record}, {4, 2}, {5, 25}, {6, 0}});
    switch (entry) {
    case constructor:
        c.set(4, 0);
        break;
    case preset:
        c.set(5, variant);
        break;
    case position:
        c.set(4, 0x20);
        break;
    case side:
        c.set(4, 0x800);
        break;
    case name:
        c.put8(record + 0x15, variant);
        break;
    case area_name:
    case level_name:
        c.set({{3, variant}, {4, output}, {5, 80}});
        break;
    case roster:
        c.put32(record, 2);
        c.put8(record + 0x15, variant ? 0 : 1);
        c.set({{4, list}, {5, rows}, {6, c.toc(-0x4c88)}});
        for (unsigned i : {2, 7, 49}) {
            c.put32(rows + i * 8, game.person);
            c.put8(rows + i * 8 + 4, i == 7 ? 3 : 2);
        }
        break;
    default:
        require(entry == read_level || entry == write_level || entry == load, "unexpected schedule entry");
    }
}
void check(const State& input, const World& game, Word entry, unsigned variant = 0) {
    const auto label = hex_address(entry) + "/" + std::to_string(variant);
    const auto run = [&](Session& session, bool monitored) {
        setup(*session.state, game, entry, variant);
        session.run(entry, monitored);
        const auto& s = *session.state;
        if (entry == initial_manager) {
            require(session.count(preset) == 167 && session.count(name) == 167, "manager schedule initialization");
        } else if (entry == advance_player) {
            require(session.count(read_level) == 5, "daily intensity queries");
        } else
            require(session.count(entry) == 1, label + " missing production root");
        if (entry == roster) {
            const auto count = s.r<4>(12);
            require(count >= 2 && count <= 3 && s.memory.read<2>(list) == count && s.memory.read<4>(list + 4),
                    "composed sorted roster and list");
        }
    };
    Session reference(input, true);
    run(reference, true);
    {
        Session active(input, false);
        run(active, true);
        reference.compare(active, label);
    }
    if (!match_pc_profile_enabled()) {
        Session plain(input, false);
        run(plain, false);
        reference.compare(plain, label + " direct", false);
    }
    std::cout << "Schedule " << label << " returns=" << reference.trace.events.size() / 2 << std::endl;
}
} // namespace
} // namespace cm::checks::schedule::world

int main(int argc, char** argv) try {
    using namespace cm::checks::schedule;
    require(argc == 2, "Expected a saved world");
    auto initial = std::make_unique<State>();
    load_match_snapshot(*initial, argv[1]);
    const world::World game(*initial);
    guest::Cpu c(*initial);
    cm::checks::map_world_scratch(*initial, world::space, 0x3000);
    initial->memory.copy_in(world::record, initial->memory.copy_out(game.manager + 152, 152));
    for (auto [slot, entry] : {std::pair{-0x621c, constructor}, std::pair{-0x6218, filter}}) {
        const auto vector = c.toc(slot);
        require(c.u32(vector) == entry && c.u32(vector + 4) == toc, "captured transition vector");
    }
    for (auto entry : {constructor, read_level, write_level, load, position, side, roster})
        world::check(*initial, game, entry);
    world::check(*initial, game, roster, 1);
    for (Word i = 0; i < 8; ++i) world::check(*initial, game, preset, i);
    for (Word i : {1, 6, 8}) world::check(*initial, game, name, i);
    world::check(*initial, game, area_name, 4);
    world::check(*initial, game, level_name, 25);
    world::check(*initial, game, world::initial_manager);
    world::check(*initial, game, world::advance_player);
    world::check_files(*initial);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
