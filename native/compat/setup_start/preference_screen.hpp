#pragma once
#include "preference_choices.hpp"
#include "adaptive_gui.hpp"
#include "form_layout.hpp"

namespace cm::aot::setup_start {
struct PreferenceScreen : PreferenceChoices {
    using PreferenceChoices::PreferenceChoices;

    void autosave() {
        title(0xaab, 0xe900, 0xe934, 8);
        const auto menu = dropdown(grid, row + 8, 0xe97c, 0xe9c8, 0xea08);
        if (mode != 3) keep(14, menu);
        struct Interval {
            Word days, offset, captionBack, itemBack, copyBack;
        };
        constexpr Interval intervals[] = {
            {0,   0xab6, 0xea14, 0xea94, 0xeaac},
            {7,   0xabc, 0xeab8, 0xeb38, 0xeb5c},
            {14,  0xac7, 0xeb68, 0xebe8, 0xec0c},
            {30,  0xad7, 0xec18, 0xec98, 0xecbc},
            {90,  0xae3, 0xecc8, 0xed48, 0xed6c},
            {180, 0xaf6, 0xed78, 0xedf8, 0xee1c},
            {360, 0xb07, 0xee28, 0xeea8, 0xeecc},
        };
        for (auto period : intervals) {
            caption(period.captionBack, period.offset);
            if (!readOnly())
                item(period.itemBack, {menu, text, period.days ? 45u : 44u, period.days ? period.days : 0x1000, false, 15});
            const auto flags = c.u32(edit + 4);
            const bool active = period.days ? ((flags & 0x2000) && c.u16(edit + 10) == period.days)
                                            : (flags & 0x1000);
            if (active) invoke<0x1077dbf0>(base + period.copyBack, {choiceName(), text});
        }
        // No fallback clears the preceding currency or font name if the
        // stored interval has no matching row.
        chosen(0xeedc, 0xef0c, grid, row + 8);
    }
    void savingOptions() {
        using enum Caption;
        grid = keep(13, gridPanel(0xef70, optionWidths));
        title(0xb12, 0xef80, 0xefb4, 9);
        button(9, 1, {0x4000, 0x239, plain, 0xefc0, 0xeff8, 0xf03c});
        button(9, 2, {0x8000, 0x23d, plain, 0xf048, 0xf080, 0xf0c8});
        grid = keep(13, gridPanel(0xf12c, optionWidths));
        title(0xb23, 0xf13c, 0xf170, 10);
        button(10, 1, {0x20000000, 0x239, plain, 0xf17c, 0xf1bc, 0xf204});
        button(10, 2, {0x40000000, 0x23d, plain, 0xf210, 0xf248, 0xf290});
    }
    void presentationOptions() {
        using enum Caption;
        grid = keep(13, gridPanel(0xf2f4, optionWidths));
        title(0xb30, 0xf304, 0xf338, 11);
        button(11, 1, {0x10000, 0xb3f, program, 0xf348, 0xf380, 0xf3c8});
        button(11, 2, {0x20000, 0xb61, program, 0xf3d8, 0xf410, 0xf458});
        title(0xb82, 0xf464, 0xf498, 12);
        button(12, 1, {0x40000, 0xb96, program, 0xf4a8, 0xf4e0, 0xf528});
        button(12, 2, {0x80000, 0xbc0, program, 0xf538, 0xf570, 0xf5b8});
        button(12, 3, {0x100000, 0xbe7, program, 0xf5c8, 0xf600, 0xf648});
        title(0xc0f, 0xf654, 0xf688, 13);
        button(13, 1, {0x1000000, 0xc19, plain, 0xf694, 0xf6cc, 0xf714});
        button(13, 2, {0x2000000, 0xc21, plain, 0xf720, 0xf758, 0xf7a0});
        button(13, 3, {0x4000000, 0xc26, plain, 0xf7ac, 0xf7e4, 0xf82c});
    }
    void run() {
        choices();
        autosave();
        savingOptions();
        presentationOptions();
        append_debugging_option(c.s);
        append_new_screens_option(c.s);
        append_parallel_matches_option(c.s);
        layout_game_settings(c.s, gui_canvas(c.s));
        finish<13>(0x1b0, c.r(3));
    }
};
inline void buildPreferences(State& s, Port* port) {
    if (!build_debugging_options_screen(s)) PreferenceScreen(s, 0x1033d030, port).run();
}
} // namespace cm::aot::setup_start
