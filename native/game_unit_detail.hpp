#pragma once
// GAME.CPP: the records, globals and shared pieces its routines read (game_unit.hpp has the routines). Field meanings come
// from how this module and its callers use them; "(inferred)" marks a name no reader has confirmed. The person record is the
// game database's (database_detail.hpp).
#include "database_detail.hpp"
#include "game_unit.hpp"
#include <cstdint>

namespace cm::aot::game_unit {

// TOC slots (`lwz rX,slot(r2)`, `c.toc(slot)`): a slot holds the address of the variable.
namespace toc {
inline constexpr std::int32_t fixture_queue = -0x7420;  // cell: the day's fixture queue (human_manager_schedule.cpp, adaptive_gui.cpp)
}

// Routines of other units this one calls through the dispatcher, and the address after each original `bl` (the callee's
// saved link register; the match engine's adapter identifies its caller by it).
namespace callee {
inline constexpr std::uint32_t advance_watched = 0x101ccdb0;
}
namespace call_site {
inline constexpr std::uint32_t advance_watched = 0x10131df8;
}

// The frame of 0x10131dd0 (`stwu r1,-0x40(r1)`): the stack pointer its callee runs on.
inline constexpr std::uint32_t watched_frame_size = 0x40;

// An object with a table of person pointers (0x1013ef40): 0x32 slots from +0x98 (a null slot is empty).
namespace slot_table {
inline constexpr std::uint32_t first = 0x98, count = 0x32;
}

// The prologue's `stw r0,8(r1)`: the saved link register in the caller's frame. A routine that can call a generated
// dependency writes it first, as the original does, so that the production proof (a run with no generated instruction
// budget) sees the C++ routine entered and framed when the dependency stops. Its bytes are the callee's part of the
// caller's frame, free under the native contract; no reader reads them (tools/stack_contract.py module GAME.CPP).
inline void save_link(Cpu& c) { c.put32(c.sp() + 8, c.lr()); }

inline std::int32_t sext8(std::uint32_t v) { return std::int32_t(std::int8_t(v & 0xff)); }
inline std::int32_t sext16(std::uint32_t v) { return std::int32_t(std::int16_t(v & 0xffff)); }
}
