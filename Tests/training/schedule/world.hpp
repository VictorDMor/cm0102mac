#pragma once
#include "fixture.hpp"
#include "training/world_run.hpp"
#include "training_schedule_adapter.hpp"

namespace cm::checks::schedule::world {
using training::world::World;
using Bytes = std::vector<std::uint8_t>;
inline constexpr Word space = training::world::work + 0x2000, record = space, rows = space + 0x400,
                      list = space + 0x600, output = space + 0x800, pathname = space + 0xa00;
inline constexpr Word initial_manager = 0x103d4820, advance_player = 0x103d0990;

using Session = training::world::WorldRun;

void check_files(const State& initial);
} // namespace cm::checks::schedule::world
