#pragma once
#include "lists.hpp"

namespace cm::aot::menubar {
struct Controls : ListMenu {
    using ListMenu::ListMenu;
    static constexpr Word controlSize = 380, index = 0x2c58;
    static constexpr Word controlText = 0xc0000 - 0x5724;
    // -1 means an event without a control. A zero command falls back
    // to the screen's current command even with a valid control index.
    Int command(Word directory, Int id, Word screen, unsigned buffer = 3) {
        if (id == -1) c.set(0, 0);
        else {
            const Word offset = keep(0, Word(id) * controlSize);
            c.set(buffer, screen + 0xc0000);
            c.set(buffer, c.r(buffer) + offset);
            c.set(0, c.u32(c.r(buffer) - 0x5794));
        }
        const Int value = keep(0, std::int16_t(c.r(0)));
        record(value);
        if (!value) {
            c.set(buffer, directory + 0x260000);
            c.set(0, c.i16(c.r(buffer) - 0x7e62));
        }
        return keep(0, std::int16_t(c.r(0)));
    }
    Word value(Int id, Word screen, unsigned destination, unsigned address = 3) {
        c.set(0, id);
        c.compare(0, id, -1);
        if (id == -1) return keep(destination, 0);
        const Word offset = keep(0, Word(id) * controlSize);
        c.set(address, screen + 0xc0000);
        c.set(address, c.r(address) + offset);
        return keep(destination, c.u32(c.r(address) - 0x5754));
    }
};
} // namespace cm::aot::menubar
