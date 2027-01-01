#pragma once
#include "preference_lists.hpp"

namespace cm::aot::setup_start {
struct PreferenceChoices : PreferenceLists {
    using PreferenceLists::PreferenceLists;
    void title(Word offset, Word captionBack, Word labelBack, Word line) {
        caption(captionBack, offset);
        label(labelBack, grid, row + line);
    }
    enum class Caption { plain, program, literal };
    struct Button {
        Word option, offset;
        Caption format;
        Word captionBack, selectedBack, selectBack, lockedBack = 0;
    };
    void button(Word line, Word column, const Button& choice) {
        if (choice.format == Caption::literal)
            formatted(base + choice.captionBack, choice.offset, c.r(5));
        else {
            if (choice.format == Caption::program) c.set(5, pool + 0x130);
            caption(choice.captionBack, choice.offset);
        }
        // The current value has priority over a disabled row. Menus opened
        // in an existing game lock database size and retained match data.
        const auto flags = c.u32(edit + 4);
        bool active = (flags & choice.option) != 0;
        // Without either safe-save flag the original marks Yes.
        if (choice.option == 0x20000000 && !(flags & 0x40000000)) active = true;
        if (active) {
            const auto colour = c.u16(selected);
            args({colour, text});
            invoke<0x107445a0>(base + choice.selectedBack,
                               {manager.base, grid, column, row + line, 0x221, colour, 12, 2});
        } else if (choice.lockedBack && locked(line)) {
            args({normal(), text});
            invoke<0x107445a0>(base + choice.lockedBack, {manager.base, grid, column, row + line, 1, 0, 44, 2});
        } else {
            args({normal(), text, 44, choice.option});
            invoke<0x107444e0>(base + choice.selectBack, {manager.base, grid, column, row + line, 1, 0, 12, 2});
        }
    }
    bool locked(Word line) {
        if (line == 6 || line == 7) {
            c.compare_logical(0, mode, 2);
            if (mode == 2) return true;
        }
        return readOnly();
    }
    void formattingChoices() {
        using enum Caption;
        // Wage period.
        title(0x92a, 0xdd60, 0xdd94, 2);
        button(2, 1, {0x200000, 0x931, plain, 0xdda0, 0xddd8, 0xde20});
        button(2, 2, {0x400000, 0x938, plain, 0xde2c, 0xde64, 0xdeac});
        button(2, 3, {0x800000, 0x940, plain, 0xdeb8, 0xdef0, 0xdf38});

        // Display, background pictures and sound.
        title(0x947, 0xdf44, 0xdf78, 3);
        button(3, 1, {8, 0x954, program, 0xdf88, 0xdfc0, 0xe004});
        button(3, 2, {16, 0x97a, plain, 0xe010, 0xe048, 0xe08c});
        title(0x983, 0xe098, 0xe0cc, 4);
        button(4, 1, {32, 0x997, program, 0xe0dc, 0xe114, 0xe158});
        button(4, 2, {64, 0x9bd, program, 0xe168, 0xe1a0, 0xe1e4});
        title(0x9e4, 0xe1f0, 0xe224, 5);
        button(5, 1, {128, 0x9eb, program, 0xe234, 0xe26c, 0xe2b0});
        button(5, 2, {256, 0xa04, program, 0xe2c0, 0xe2f8, 0xe33c});
    }
    void databaseChoices() {
        using enum Caption;
        title(0xa1e, 0xe348, 0xe37c, 6);
        button(6, 1, {1, 0xa28, program, 0xe38c, 0xe3c4, 0xe44c, 0xe408});
        button(6, 2, {2, 0xa54, program, 0xe45c, 0xe494, 0xe51c, 0xe4d8});
        button(6, 3, {4, 0xa82, plain, 0xe528, 0xe560, 0xe5e8, 0xe5a4});
        title(0xa8a, 0xe5f4, 0xe628, 7);
        button(7, 1, {0x200, 0xa9a, literal, 0xe634, 0xe66c, 0xe6f4, 0xe6b0});
        button(7, 2, {0x400, 0xaa0, literal, 0xe700, 0xe738, 0xe7c0, 0xe77c});
        button(7, 3, {0x800, 0xaa5, literal, 0xe7cc, 0xe804, 0xe88c, 0xe848});
    }
    void choices() {
        lists();
        formattingChoices();
        databaseChoices();
        grid = keep(13, gridPanel(0xe8f0, languageWidths));
    }
};
} // namespace cm::aot::setup_start
