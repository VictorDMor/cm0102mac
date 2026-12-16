#pragma once
#include "support/isolated_oracle.hpp"
#include "guest_abi.hpp"

namespace cm::aot {
bool training_schedule_reference(State&, std::uint32_t root, bool first);
}

namespace cm::checks::schedule {
using namespace cm::checks::isolated;
inline Suite<training_schedule_reference> suite("Schedule");
inline constexpr Word plan = fixture + 0x403, table = fixture + 0x800, factors = fixture + 0x900;
inline constexpr Word messages = fixture + 0xc00, running = fixture + 8, pool = fixture + 0x1000;
inline constexpr Word path = fixture + 0x1600, buffer = fixture + 0x1800, end = fixture + 0x4000;
inline constexpr Word constructor = 0x103d5f10, preset = 0x103d5f70, write_level = 0x103d60b0, read_level = 0x103d60d0;
inline constexpr Word load = 0x103d60e0, roster = 0x103d6200, position = 0x103d62f0, side = 0x103d6320;
inline constexpr Word name = 0x103d6350, read_file = 0x103d64b0, write_file = 0x103d66a0;
inline constexpr Word area_name = 0x103d6840, level_name = 0x103d69d0, filter = 0x103d6b40, probe = 0x103d6b80;
inline constexpr std::array<Word, 8> jumps{0x103d5f9c, 0x103d5fb8, 0x103d5fd8, 0x103d6020,
                                           0x103d6044, 0x103d5ffc, 0x103d6068, 0x103d608c};

inline auto input(Word entry) {
    auto state = std::make_unique<State>();
    auto& s = *state;
    s.pc = entry;
    s.registers.fill(0xa5);
    s.unique.fill(0xb7);
    s.budget = 100000;
    s.memory.map(fixture, end - fixture);
    s.memory.map(stack - 0x2000, 0x3000);
    s.memory.map(toc - 0x8000, 0x9000);
    guest::Cpu c(s);
    for (unsigned i = 0; i < 32; ++i) s.wr<1>(1280 + i, 0);
    c.set({{1, stack}, {2, toc}, {3, plan}, {4, path}, {5, 25}});
    c.set_lr(return_sentinel);
    for (unsigned i = 0; i < 152; ++i) c.put8(plan + i, 0x79 + 13 * i);
    for (unsigned i = 0; i < jumps.size(); ++i) c.put32(table + 4 * i, jumps[i]);
    c.put32(toc - 0x4c64, table);
    c.put32(toc - 0x4c68, factors);
    c.put32(toc - 0x4c6c, pool);
    c.put32(toc - 0x7ba8, messages);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 1);
    c.put_f64(factors, 1.3);
    c.put_f64(factors + 8, 0.5);
    c.put_f64(factors + 16, 4503601774854144.0);
    return state;
}
inline constexpr auto reply = [](State&, Word, unsigned n) -> Word { return 0x8300 + 13 * n; };

void check_presets();
void check_load();
void check_roster();
void check_text();
void check_storage();
} // namespace cm::checks::schedule
