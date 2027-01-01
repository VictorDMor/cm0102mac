#pragma once
#include "chat.hpp"

namespace cm::aot::menubar {
struct ChatAction : Chat {
    using Chat::Chat;
    Int control() const { return std::int16_t(c.r(22)); }
    Word contents(Word buffer, Word id) {
        if (Int(id) == -1) return 0;
        const Word offset = keep(3, id * controlSize);
        c.set(3, offset + 0xc0000);
        return buffer + c.r(3) - 0x5724;
    }
    Word messageLine(Word value) {
        const Word first = keep(0, std::int16_t(invoke<0x1073ef70>(0x102aa990 + value, {directory(), 0})));
        c.set(3, directory());
        return Word(std::int16_t(keep(0, first + c.r(15))));
    }
    void refreshLine() {
        const Word first = invoke<0x1073ef70>(0x102aa92c, {directory(), 0});
        const Word active = keep(0, c.i16(c.r(26)));
        c.set({{4, Word(std::int16_t(first))}, {15, Word(std::int16_t(c.r(24)))}, {3, active * 704}});
        c.set(0, c.r(15) + c.r(4));
        const Int line = keep(4, std::int16_t(c.r(0)));
        c.set(0, c.r(3) + 36);
        c.compare(0, line, -1);
        const Word screen = keep(0, c.u32(directory() + c.r(0)));
        c.set(4, contents(screen, line));
        c.set(16, c.r(21) + c.r(17));
        const Word row = keep(16, c.r(28) + c.r(16));
        const Word changed = invoke<0x1077dc90>(0x102aa97c, {row});
        c.compare(0, changed, 0);
        if (!changed) return;
        const Word target = messageLine(0);
        invoke<0x10741da0>(0x102aa9a8, {directory(), target, row});
        c.set(16, palette(row, c.r(23), 18));
        const Word colorTarget = messageLine(0x4c);
        invoke<0x10741a80>(0x102aa9f4, {directory(), colorTarget, c.r(16)});
    }
    void refresh(Word offset) {
        c.set(3, directory() + offset);
        const Word count = load(4, -0x7be4);
        const Word person = keep(3, c.u32(c.r(3) + 4));
        c.set(4, c.u32(count));
        const Word id = keep(0, c.u32(person));
        c.set(3, id - c.r(4));
        const Word author = keep(23, std::int16_t(keep(0, c.r(3) + Sessions::count)));
        if (!flag(keep(0, c.u8(c.r(29) + author)))) return;
        c.set({{21, author * block}, {24, 0}, {17, 0}});
        for (;;) {
            const Int i = keep(0, std::int16_t(c.r(24)));
            c.compare(0, i, rows);
            if (i >= Int(rows)) break;
            refreshLine();
            c.set({{17, c.r(17) + bytes}, {24, c.r(24) + 1}});
        }
        invoke<0x10742ec0>(0x102aaa18, {directory(), 0, 0});
        c.set(0, 0);
        c.put8(c.r(29) + author, 0);
    }

    // Each human manager has a separate rolling log. Copy the author
    // after the text copy and read the active identity again for each log.
    void scroll() {
        c.set(17, bytes);
        c.set({{15, c.r(28) + c.r(19)}, {18, bytes}, {16, 1}});
        for (;;) {
            const Int i = keep(0, std::int16_t(c.r(16)));
            c.compare(0, i, rows);
            if (i >= Int(rows)) break;
            c.set({{3, Word(i)}, {21, c.r(15) + c.r(17)}});
            c.set(0, i - 1);
            const Word dest = c.r(15) + keep(0, c.r(0) * bytes);
            invoke<0x1077dbf0>(0x102aaae0, {dest, c.r(21)});
            c.set(3, c.i16(c.r(21) + 102));
            c.set({{0, c.r(18) - 2}, {16, c.r(16) + 1}, {17, c.r(17) + bytes}});
            c.put16(c.r(15) + c.r(0), c.r(3));
            c.set(18, c.r(18) + bytes);
        }
    }
    void append() {
        const Int count = keep(6, c.i16(c.r(27)));
        c.compare(0, count, rows);
        const bool full = count >= Int(rows);
        if (full) scroll();
        const Word current = keep(3, c.i16(c.r(26)));
        const Int id = keep(0, control());
        c.compare(0, id, -1);
        c.set(3, current * 704);
        const Word manager = keep(5, directory() + c.r(3));
        const Word screen = keep(4, c.u32(manager + 36));
        c.set(7, contents(screen, id));
        const Word person = keep(full ? 6 : 3, c.u32(manager + 4));
        if (!full) c.set(0, Word(count) * bytes);
        const Word start = keep(15, c.r(28) + c.r(19));
        if (full) c.set(4, c.r(30) + 0x91f);
        c.set(5, c.u32(person + 40));
        if (full) c.set(3, start + block - bytes);
        else c.set(4, c.r(30) + 0x91f);
        c.set(6, c.u32(person + 44));
        if (!full) c.set(3, start + c.r(0));
        invoke<0x1077b720>(full ? 0x102aab54 : 0x102aabb0);
        if (full) c.put16(start + block - 2, c.r(23));
        else {
            const Word live = keep(4, c.i16(c.r(27)));
            const Word offset = keep(3, live * bytes);
            c.put16(c.r(27), keep(0, live + 1));
            c.put16(start + keep(0, offset + 102), c.r(23));
        }
    }
    Word process() {
        const Int id = keep(0, control());
        c.compare(0, id, -1);
        allocate_frame(128);
        const Word active = keep(3, c.i16(directory() + index));
        const Word offset = keep(4, active * 704);
        const Word screen = keep(3, c.u32(c.r(25) + offset));
        const Int which = command(directory(), id, screen);
        c.compare(0, which, 0x421);
        if (which == 0x421) return 0;
        refresh(offset);
        const Word menu = invoke<0x102a54b0>(0x102aaa28, {c.r(22)});
        c.compare(0, menu, 0);
        if (menu) return menu;
        const Word keyboard = invoke<0x102a83a0>(0x102aaa3c, {c.r(22)});
        c.compare(0, keyboard, 0);
        if (keyboard) return keyboard;
        const Word current = keep(3, c.i16(c.r(26)));
        c.set(0, id);
        c.compare(0, id, -1);
        const Word live = keep(3, c.u32(c.r(25) + keep(3, current * 704)));
        const Int send = command(directory(), id, live);
        c.compare(0, send, 1);
        if (send != 1) return 0;
        c.set({{20, 0}, {19, 0}});
        for (;;) {
            const Int i = keep(0, std::int16_t(c.r(20)));
            c.compare(0, i, Sessions::count);
            if (i >= Int(Sessions::count)) return -11;
            append();
            c.set({{0, Word(i)}, {3, 1}});
            c.put8(c.r(29) + i, 1);
            c.set({{27, c.r(27) + 2}, {19, c.r(19) + block}, {20, c.r(20) + 1}});
        }
    }
};

inline void chatAction(State& s, Port* port) {
    ChatAction f(s, 0x102aa850, port);
    f.save<15>();
    f.load(31, -0x7bb0);
    f.c.set(22, f.c.r(3));
    f.load(27, -0x63e4);
    f.c.set(25, f.directory() + 36);
    f.load(28, -0x63e0);
    f.load(29, -0x63b8);
    f.c.set(26, f.directory() + Controls::index);
    f.load(18, -0x7bd8);
    f.load(19, -0x7bc8);
    f.load(20, -0x7bd0);
    f.load(30, -0x5150);
    f.save_link();
    f.finish<15>(128, f.process());
}
} // namespace cm::aot::menubar
