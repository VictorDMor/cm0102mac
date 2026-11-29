// GAME.CPP block `daily`, section `s2` (0x1011c598..0x10121b50, 5,486 instructions): not written yet. Entries 0x1011c598; exits 0x10121b50, 0x10122498.
// .local/rewrites/game_unit/c330_notes.md has the section's contract (live registers, frame locals, callees, draw sites, stack readers).
// Writing it: replace the body below, set written_s2 to true, add the section's cases in game_unit_checks_daily_s2.cpp.
#include "game_unit_daily.hpp"
#include <stdexcept>

namespace cm::aot::game_unit::daily {
extern const bool written_s2 = false;

std::uint32_t run_s2(Daily&, std::uint32_t entry) {
    throw std::logic_error("0x1011c330 section s2 is not written (entry " + hex_address(entry) + ")");
}
}
