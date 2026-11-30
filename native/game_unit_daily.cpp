// GAME.CPP block `daily`: the driver of 0x1011c330 (game_unit_daily.hpp): the frame, the loop over the people and each person's
// body, section by section.
#include "game_unit_daily.hpp"
#include "game_unit.hpp"
#include <stdexcept>

namespace cm::aot::game_unit::daily {
namespace {
// Runs the section that starts at `pc` (every exit of a section is one of these, or next_person) and returns where it ends.
std::uint32_t run_section(Daily& d, std::uint32_t pc) {
    switch (pc) {
    case 0x1011c598: return run_s2(d, pc);
    case 0x10121b50: case 0x10122498: return run_s3(d, pc);
    case 0x10124eac: return run_s4(d, pc);
    case 0x10127a1c: case 0x10128fbc: return run_s5(d, pc);
    case 0x1012a3a0: case 0x1012cb38: return run_s6(d, pc);
    case 0x1012d948: case 0x1012f430: case 0x1012faa4: return run_s7(d, pc);
    }
    throw std::logic_error("0x1011c330 reached " + hex_address(pc) + ", which is no section entry");
}
}
}

namespace cm::aot::game_unit {
using namespace daily;
void daily_pass(Cpu& c) {
    Daily d(c);
    guest::Frame frame(c, 0x1011c330, frame_size, frame_saves);
    // Invariant at every step: k holds what the registers hold (each step ends synced).
    auto pc = open(d);
    d.sync();
    while (pc != finished) {
        if (pc == next_person) {
            pc = next(d);
        } else {
            d.reload();
            pc = run_section(d, pc);
        }
        d.sync();
    }
    close(d);
}
}
