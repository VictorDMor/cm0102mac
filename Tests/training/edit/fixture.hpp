#pragma once
#include "support/isolated_oracle.hpp"
#include "guest_abi.hpp"

namespace cm::aot {
bool training_edit_session_reference(State&, std::uint32_t root, bool first);
}

namespace cm::checks::edit {
using namespace cm::checks::isolated;
inline Suite<training_edit_session_reference> suite("Edit");
inline constexpr Word draft = fixture + 0x803, other = fixture + 0x1203, club = fixture + 0x1c00;
inline constexpr Word grid = fixture + 0x1e00, path = fixture + 0x1f00, plans = fixture + 0x2003;
inline constexpr Word messages = fixture + 0x3000, literals = fixture + 0x3400, running = fixture + 8;
inline constexpr Word manager = fixture + 0x3780, human = fixture + 0x3800, end = fixture + 0x4000;
inline constexpr Word create = 0x103cf5f0, discard = 0x103cf7f0, element = 0x103cf850, apply = 0x103cf890;
inline constexpr Word select_plan = 0x103cf9f0, replace = 0x103cfaa0, coaches = 0x103cfba0, count = 0x103cfbf0;
inline constexpr Word roster = 0x103cfc60, assign = 0x103cfd00, load = 0x103cfd50, save = 0x103cfde0;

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
    c.set({{1, stack}, {2, toc}, {3, draft}, {4, path}, {5, 0x4321}});
    c.set_lr(return_sentinel);
    for (unsigned i = 0; i < 0x890; ++i) c.put8(draft + i, 29 + i * 47);
    for (unsigned i = 0; i < 10 * 152; ++i) c.put8(plans + i, 17 + i * 73);
    c.put32(draft + 0x86c, club);
    c.put32(club + 0x90, 0x9a0018);
    c.put32(toc - 0x4c8c, literals);
    c.put32(toc - 0x7ba8, messages);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x7a7c, fixture + 0x10);
    c.put32(toc - 0x7a54, fixture + 0x14);
    c.put32(toc - 0x621c, 0x108b9324);
    c.put32(toc - 0x6220, 0x108b930c);
    c.put32(fixture + 0x10, manager);
    c.put32(fixture + 0x14, human);
    c.put8(running, 1);
    c.put8(draft + 0x860, 3);
    c.put8(draft + 0x86b, 0);
    return state;
}

inline constexpr auto reply = [](State&, Word, unsigned n) -> Word { return 0x8300 + 13 * n; };

void check_session();
void check_plans();
void check_roster();
void check_files();
} // namespace cm::checks::edit
