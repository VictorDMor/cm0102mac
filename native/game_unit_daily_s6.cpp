// GAME.CPP block `daily`, section `s6` (0x1012a3a0..0x1012d948, 3,434 instructions): not written yet. Entries 0x1012a3a0, 0x1012cb38; exits 0x1012d948, 0x1012faa4.
// .local/rewrites/game_unit/c330_notes.md has the section's contract (live registers, frame locals, callees, draw sites, stack readers).
// Writing it: replace the body below, set written_s6 to true, add the section's cases in game_unit_checks_daily_s6.cpp.
#include "game_unit_daily.hpp"
#include <stdexcept>

namespace cm::aot::game_unit::daily {
extern const bool written_s6 = false;

std::uint32_t run_s6(Daily&, std::uint32_t entry) {
    throw std::logic_error("0x1011c330 section s6 is not written (entry " + hex_address(entry) + ")");
}
}
