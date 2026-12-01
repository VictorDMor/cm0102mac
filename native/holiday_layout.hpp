#pragma once
#include "ui_kit.hpp"

namespace cm::aot {
// The holiday dialog's pure geometry (holiday_layout.cpp): the kit's dialog at the classic panel's top and height with
// `buttons` footer cells, the list inside it and the shifts that carry the settings' texts with the panel's edges.
struct HolidayGeometry {
    ui::Dialog dialog;
    ScreenRect list{};
    int lead = 0, trail = 0;
};
HolidayGeometry holiday_geometry(GuiCanvas, unsigned buttons);
}
