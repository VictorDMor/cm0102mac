#pragma once
#include "controls.hpp"
#include "platform.hpp"

namespace cm::aot::menubar {
struct Commands : Controls {
    using Controls::Controls;
    Word directory() const { return c.r(29); }
    Word pool() const { return c.r(28); }
    Word text() const { return c.r(27); }
    Word current() const { return c.r(30); }
    Word options() const { return c.r(25); }
    Word date() const { return c.r(24); }
    Word history() const { return c.r(23); }
    Word active() const { return c.r(21); }
    Word event() const { return c.r(15); }
    Int id() const { return std::int16_t(event()); }
    Word format(Word back, Word destination, Word offset) {
        return invoke<0x10727890>(back, {destination, pool() + offset});
    }
    bool equal(Word a, Int b) {
        c.compare(0, Int(a), b);
        return Int(a) == b;
    }
    bool positive(Word value) {
        c.compare(0, Int(value), 0);
        return Int(value) > 0;
    }
    Word mask(Word value, Word bits) {
        const Word selected = keep(0, value & bits);
        record(selected);
        return selected;
    }
    Word selected(unsigned reg = 0) {
        const Word i = keep(reg, c.i16(active()));
        return keep(reg, i * 704);
    }
    void redraw(Word back) { invoke<0x10742ec0>(back, {directory(), 0, 0}); }
    Word colorDialog(Word back) {
        const Word foreground = load(4, -0x7bc8);
        c.set(9, 0);
        const Word background = load(5, -0x7a80);
        const Word color = keep(6, c.u16(foreground));
        c.set(4, c.r(13));
        const Word fill = keep(0, c.u16(background));
        return invoke<0x100f05a0>(back, {c.r(3), c.r(4), c.r(14), 0, Word(std::int16_t(color)),
                                         Word(std::int16_t(fill))});
    }
};

// Timer-driven save and the separate Command-S transaction share the
// dispatcher's writer, error messages and last-attempt date.
struct AutoSave : Commands {
    using Commands::Commands;
    bool pending() { return c.s.platform && c.s.platform->quick_save_pending(c.s); }
    void selectFile(Word base = 0x102a55d8, Word title = 0x143c, Word prompt = 0x571, Word command = 58) {
        const Word config = keep(17, c.u32(options()));
        c.set({{3, 0}, {16, config + 268}});
        c.set(15, std::int16_t(invoke<0x10355d30>(base)));
        c.set(14, std::int16_t(invoke<0x10355d30>(base + 12, {1})));
        c.set(13, format(base + 28, at(title), 0x580));
        format(base + 44, at(title + 200), prompt);
        put(56, c.r(15));
        c.set({{5, command}, {0, 0}});
        load(9, -0x63c4);
        put(60, command);
        c.set({{4, c.r(13)}, {8, c.r(16)}, {10, c.r(14)}});
        put(64, 0);
        c.set({{6, config + 12}, {7, pool() + 0x590}, {5, 1}});
        put(68, 0);
        put(72, 0);
        put(76, 0);
        invoke<0x100edf20>(base + 108);
    }
    void failed(Word path, bool manual = false) {
        const Word disk = load(3, -0x63cc);
        c.set(4, c.u16(date() + 2));
        const Word error = keep(0, c.u8(disk));
        c.put16(history() + 2, c.r(4));
        c.set(3, c.i16(date()));
        const bool full = flag(error);
        c.set(0, c.u8(date() + 4));
        c.put16(history(), c.r(3));
        c.put8(history() + 4, c.r(0));
        if (full || flag(keep(0, c.u8(c.r(13))))) {
            const Word status = load(4, -0x63cc);
            c.set(0, 0);
            c.put8(c.r(13), 0);
            c.set(3, 2);
            c.put8(status, 0);
            if (full) invoke<0x10340d40>(manual ? 0x102a6708 : 0x102a56dc);
            else invoke<0x103410b0>(manual ? 0x102a6734 : 0x102a5708);
            return;
        }
        if (manual) {
            c.set(14, invoke<0x10727890>(0x102a674c, {text(), pool() + 0x5a4, path}));
            c.set(13, format(0x102a675c, at(0xe8c), 0x595));
            invoke<0x10355cf0>(0x102a6764);
            colorDialog(0x102a6790);
            invoke<0x10773610>(0x102a6798, {path});
            return;
        }
        c.set(14, invoke<0x10727890>(0x102a5720, {text(), pool() + 0x5a4, path}));
        c.set(13, format(0x102a5730, at(0x11ac), 0x595));
        format(0x102a5740, at(0x1274), 0x571);
        colorDialog(0x102a576c);
    }
    bool leave() {
        const Word config = keep(3, c.u32(options()));
        if (!mask(keep(0, c.u32(config + 4)), 0x2000) && !pending()) return false;
        if (!equal(keep(0, c.i16(directory() + selected())), 0)) return false;
        if (flag(invoke<0x103557e0>(0x102a55a0))) return false;
        const Int modal = keep(0, std::int16_t(invoke<0x10744020>(0x102a55b0, {directory()})));
        record(modal);
        if (modal && !pending()) return false;
        if (!flag(keep(0, c.u8(load(3, -0x63c0))))) {
            selectFile();
            return true;
        }
        const Word saved = keep(5, c.u32(options()));
        c.set(3, date());
        c.set(4, c.u32(history()));
        const Int interval = keep(17, c.i16(saved + 10));
        c.set(5, c.u32(history() + 4));
        const Int elapsed = invoke<0x10718130>(0x102a5664);
        c.compare(0, elapsed, interval);
        if (elapsed < interval && !pending()) return false;
        const Word file = keep(5, c.u32(options()));
        const Word path = at(0x133c);
        invoke<0x10739b40>(0x102a5688, {path, 0, file + 12, file + 268, pool() + 0x590});
        auto& s = c.s;
        if (s.platform && !s.platform->quick_save_prepare_path(s)) return false;
        c.set({{3, path}, {4, 22}});
        if (!s.platform || !s.platform->quick_save_call_dispatcher_writer(s)) invoke<0x1034ba30>(0x102a5694);
        if (!flag(c.r(3))) {
            failed(path);
            return true;
        }
        invoke<0x10742ec0>(0x102a5784, {directory(), 1, 0});
        return false;
    }
};
} // namespace cm::aot::menubar
