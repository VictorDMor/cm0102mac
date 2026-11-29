// GAME.CPP block `daily`, section `s3` (0x10121b50..0x10124eac, 3,287 instructions): not written yet. Entries 0x10121b50, 0x10122498; exits 0x10124eac.
// .local/rewrites/game_unit/c330_notes.md has the section's contract (live registers, frame locals, callees, draw sites, stack readers).
// Writing it: replace the body below, set written_s3 to true, add the section's cases in game_unit_checks_daily_s3.cpp.
#include "game_unit_daily.hpp"
#include <stdexcept>

namespace cm::aot::game_unit::daily {
extern const bool written_s3 = false;

std::uint32_t run_s3(Daily&, std::uint32_t entry) {
    throw std::logic_error("0x1011c330 section s3 is not written (entry " + hex_address(entry) + ")");
}
}
