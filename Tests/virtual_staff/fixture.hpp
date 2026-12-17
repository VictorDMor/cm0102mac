#pragma once
#include "support/isolated_oracle.hpp"
#include "compat/virtual_staff/selection.hpp"

namespace cm::aot {
bool virtual_staff_reference(State&, std::uint32_t, bool);
}
namespace cm::checks::virtuals {
using namespace cm::checks::isolated;
namespace owner = cm::aot::virtual_staff;
inline Suite<virtual_staff_reference> suite("Virtual staff");
inline constexpr Word club = fixture + 0x81, nation = fixture + 0x800, league = fixture + 0x1000;
inline constexpr Word cells = fixture + 0x1a00, invalid = fixture + 0x200000;

inline auto input(Word entry) {
    auto state = std::make_unique<State>();
    auto& s = *state;
    s.pc = entry;
    s.budget = 500000;
    s.registers.fill(0xa5);
    s.unique.fill(0xb7);
    s.memory.map(fixture, 0x3000);
    s.memory.map(toc - 0x8000, 0x9000);
    s.memory.map(stack - 0x5000, 0x6000);
    guest::Cpu c(s);
    for (unsigned i = 0; i < 32; ++i) {
        c.set(i, 0x868b6f00u + i * 37);
        s.wr<1>(1280 + i, 0);
    }
    c.set({{1, stack}, {2, toc}});
    c.set_lr(return_sentinel);
    return state;
}

void check_match_setup();
void check_clubs();
void check_match_release();
void check_assessment();
void check_fill();
void check_generation();
void check_selection();
void check_positions();
void check_lifetime();
void check_reservations();
void check_relocation();
} // namespace cm::checks::virtuals
