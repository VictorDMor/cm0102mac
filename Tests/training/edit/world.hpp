#pragma once
#include "fixture.hpp"
#include "training/world_run.hpp"

namespace cm::checks::edit::world {
using training::world::World;
using training::world::WorldRun;
inline constexpr Word space = training::world::work + 0x2000, session = space + 0x2000;
inline constexpr Word replacement = session + 0x900, output = session + 0xa00, changed_grid = session + 0xb00;
inline constexpr Word constructor = 0x103d5f10, manager_plan = 0x103d42b0;

inline Word invoke(WorldRun& run, Word entry, Word arg, Word option = 0, bool monitored = true) {
    auto& s = *run.state;
    guest::Cpu c(s);
    c.set({{3, session}, {4, arg}, {5, option}});
    const auto before = run.count(entry);
    try {
        run.run(entry, monitored);
    } catch (const std::exception& e) {
        throw std::runtime_error(hex_address(entry) + " " + e.what());
    }
    require(run.count(entry) == before + 1, "missing edit root " + hex_address(entry));
    return c.r(3);
}
void check_files(const State&, const World&);
} // namespace cm::checks::edit::world
