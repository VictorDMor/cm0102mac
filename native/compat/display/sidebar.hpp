#pragma once
#include "adaptive_gui.hpp"

namespace cm::aot {
// The generated draw hook and the native control renderer restore the
// same sidebar bitmap after the original image draw.
void draw_sidebar_background(State&, std::uint32_t control, GuiCanvas);
}
