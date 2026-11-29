// GAME.CPP block `daily`, section `s4` (0x10124eac..0x10127a1c, 2,780 instructions): not written yet. Entries 0x10124eac; exits 0x10127a1c, 0x10128fbc, 0x1012cb38.
// .local/rewrites/game_unit/c330_notes.md has the section's contract (live registers, frame locals, callees, draw sites, stack readers).
// Writing it: replace the body below, set written_s4 to true, add the section's cases in game_unit_checks_daily_s4.cpp.
#include "game_unit_daily.hpp"
#include <stdexcept>

namespace cm::aot::game_unit::daily {
extern const bool written_s4 = false;

std::uint32_t run_s4(Daily&, std::uint32_t entry) {
    throw std::logic_error("0x1011c330 section s4 is not written (entry " + hex_address(entry) + ")");
}
}
