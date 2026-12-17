#pragma once
#include "presentation.hpp"
#include <cstdint>

namespace cm::aot {
struct State;
// Used only within a resize of the currently open local club page.
std::uint32_t visible_club_player(State&, std::uint32_t display, std::uint32_t history);
void restore_club_player(State&, std::uint32_t display, std::uint32_t history, std::uint32_t player);
bool layout_club_squad(State&, std::uint32_t display, GuiCanvas);
bool paint_club_squad(State&, std::uint32_t display, GuiCanvas);
} // namespace cm::aot
