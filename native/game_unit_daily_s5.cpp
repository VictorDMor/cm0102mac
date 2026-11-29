// GAME.CPP block `daily`, section `s5` (0x10127a1c..0x1012a3a0, 2,657 instructions): not written yet. Entries 0x10127a1c, 0x10128fbc; exits 0x1012a3a0, 0x1012cb38.
// .local/rewrites/game_unit/c330_notes.md has the section's contract (live registers, frame locals, callees, draw sites, stack readers).
// Writing it: replace the body below, set written_s5 to true, add the section's cases in game_unit_checks_daily_s5.cpp.
#include "game_unit_daily.hpp"
#include <stdexcept>

namespace cm::aot::game_unit::daily {
extern const bool written_s5 = false;

std::uint32_t run_s5(Daily&, std::uint32_t entry) {
    throw std::logic_error("0x1011c330 section s5 is not written (entry " + hex_address(entry) + ")");
}
}
