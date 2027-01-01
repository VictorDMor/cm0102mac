#pragma once
#include "screen.hpp"

namespace cm::aot::award_screens {

// The compact month list links directly to staff. The annual archive
// can also show a saved name after the corresponding staff ID was reused.
struct Results : Screen {
    using Screen::Screen;
    Manager manager{};
    Word clubs{}, staffCount{}, staff{}, dateInk{}, accent{}, ordinary{}, message{}, pool{};

    void data(unsigned first) {
        clubs = load(first, -0x7be8);
        staffCount = load(first + 1, -0x7be4);
    }
    void palette(unsigned first) {
        staff = load(first, -0x7be0);
        c.set(3, manager.base);
        dateInk = load(first + 1, -0x7bdc);
        accent = load(first + 2, -0x7bd0);
        ordinary = load(first + 3, -0x7bc8);
        message = load(first + 4, -0x7bb8);
    }

    void cell(Word grid, Word col, Word row, Word style, Word align, Word font, Word back) {
        invoke<0x107445a0>(back, {manager.base, grid, col, row, style, 0, align, font});
    }
    void caption(Word grid, Word col, Word row, Word text, Word ink, Word back) {
        c.set(0, c.u16(ordinary));
        c.set({{4, grid}, {6, row}, {5, col}});
        c.put32(c.sp() + 0x38, c.r(0));
        c.set({{7, 48}, {9, 12}, {10, 1}});
        c.put32(c.sp() + 0x3c, text);
        c.set(3, manager.base);
        c.set(8, c.u16(ink));
        invoke<0x107445a0>(back);
    }
    void link(Word grid, Word col, Word row, Word style, Word font, Word text, Word action,
              Word item, Word colour, Word back) {
        c.set({{0, action}, {3, manager.base}, {4, grid}});
        c.put32(c.sp() + 0x38, colour);
        c.set({{6, row}, {5, col}, {7, style}});
        c.put32(c.sp() + 0x3c, text);
        c.set({{8, 0}, {9, 1}, {10, font}});
        c.put32(c.sp() + 0x40, action);
        c.put32(c.sp() + 0x44, item);
        invoke<0x107444e0>(back);
    }

    bool highlight(Word person, Word back) {
        for (Word slot : {36, 32}) {
            c.set(3, c.u32(person + slot));
            if (present(c.r(3)) && flag(invoke<0x1014c2e0>(back, {c.r(3), 0, 1, 0, 0}))) return true;
            back += 0x28;
        }
        c.set(3, c.u32(staffCount));
        c.set(4, c.u32(person));
        c.set(0, c.r(3) - 16);
        c.compare(0, Int(c.r(4)), Int(c.r(0)));
        return Int(c.r(4)) >= Int(c.r(0));
    }

    void personCell(Word grid, Word row, Word person, bool large, Word check, Word special, Word plain, bool archived = false) {
        const bool chosen = highlight(person, check);
        if (!chosen && archived) present(person);
        c.set(5, c.u16(chosen ? accent : ordinary));
        link(grid, 1, row, large ? 1 : 2, large ? 3 : 2, message, 2007, person, c.r(5), chosen ? special : plain);
    }

    void clubCell(Word grid, Word row, Word id, Word back) {
        c.set(5, id * 584);
        c.set(6, c.u32(clubs));
        const Word colour = keep(4, c.u16(accent));
        const Word club = keep(11, c.r(6) + c.r(5));
        link(grid, 2, row, 1, 2, club + 545, 2005, club, colour, back);
    }

    // The annual caller keeps the lower edge in its parameter area
    // and rereads it after localization. All layouts truncate the
    // number of lines to one byte.
    enum class List { annual, monthly, team };
    void empty(Word top, Word bottom, List kind, Word back) {
        const bool annual = kind == List::annual;
        const bool team = kind == List::team;
        const Word height = invoke<0x1076d470>(back, {3});
        if (annual) {
            bottom = keep(5, c.u32(bottom));
            c.set(4, pool + 0x98);
            c.set(6, c.u32(top));
        } else {
            c.set(5, c.u32(top));
            c.set(4, pool + 0x98);
        }
        c.set(0, c.u32(bottom));
        c.set(5, c.r(0) - c.r(annual ? 6 : 5));
        c.set(0, c.r(5) - 16);
        c.set(0, lines(c.r(0), height, annual ? 0x10001164 : team ? 0x1000200c : 0x100014a0));
        const Word rows = keep(annual ? 16 : team ? 13 : 18, c.r(0) & 255);
        invoke<0x10727890>(back + (annual ? 0x28 : 0x24), {message});
        c.set(4, c.u16(ordinary));
        c.set(0, 0);
        if (annual) bottom = keep(6, c.u32(c.sp() + 0x18c));
        c.set(9, rows);
        c.put32(c.sp() + 0x38, c.r(4));
        c.set({{3, 110}, {5, 780}, {7, 2}, {8, 0}, {10, 3}});
        c.put32(c.sp() + 0x3c, message);
        c.put32(c.sp() + 0x40, 0);
        c.set(4, c.u32(top));
        c.set(6, c.u32(bottom));
        invoke<0x1074a350>(back + (annual ? 0x64 : 0x5c));
    }
};

struct Monthly : Results {
    using Results::Results;

    void winner(Word grid, Word row, Word record, Word id) {
        c.set(0, id * 112);
        c.set(3, c.u32(staff));
        const Word person = keep(16, c.r(3) + c.r(0));
        invoke<0x100caeb0>(0x10001318, {person, c.sp() + 0x4c, 200, 1});
        invoke<0x1077b720>(0x10001328, {message, pool + 0x92, c.sp() + 0x4c});
        personCell(grid, row, person, true, 0x10001348, 0x100013c8, 0x10001408);
        const Word club = keep(0, c.u32(record + 4));
        c.compare(0, Int(club), -1);
        if (Int(club) >= 0) clubCell(grid, row, club, 0x10001460);
    }

    void draw(Award current, Word top, Word bottom) {
        const Word height = invoke<0x1076d470>(0x10001240, {3});
        c.set(5, c.u32(top));
        c.set(6, 0);
        c.set(7, c.u32(bottom));
        c.set({{4, 2}, {0, Word(-1)}, {9, c.sp() + 0x48}, {8, c.r(7) - c.r(5)}});
        c.put32(c.sp() + 0x38, 0);
        c.set(8, c.r(8) - 16);
        c.set(3, lines(c.r(8), height, 0x10001264));
        c.put32(c.sp() + 0x3c, 2);
        c.set(4, 110);
        c.put32(c.sp() + 0x40, 0);
        c.set({{6, 780}, {8, 3}});
        c.put32(c.sp() + 0x44, Word(-1));
        c.set(10, c.r(3) & 255);
        c.set(0, c.i16(manager.active()));
        c.set(0, c.r(0) * 0x2c0);
        c.set(3, manager.base + c.r(0));
        c.set(3, c.u32(c.r(3) + 0x24));
        const Word grid = keep(21, invoke<0x107198c0>(0x10001298));
        for (Word row = 0;; ++row) {
            const Word offset = row * 12;
            c.set({{18, row}, {17, row}, {20, offset}});
            const Word months = keep(0, c.u8(current.base + 0xb0));
            const Word index = keep(3, std::int8_t(row));
            const Word count = keep(0, std::int8_t(months));
            c.compare(0, Int(index), Int(count));
            if (Int(index) >= Int(count)) break;
            const Word base = keep(19, current.base + offset);
            c.set(0, c.u8(base + 40));
            const auto month = invoke<0x107189d0>(0x100012bc, {Word(std::int8_t(c.r(0)))});
            caption(grid, 0, row, month, dateInk, 0x100012ec);
            const auto id = keep(0, c.u32(base + 32));
            c.compare(0, Int(id), -1);
            if (Int(id) >= 0) winner(grid, row, base + 32, id);
        }
    }
};

inline void monthlyHistory(State& s, Port* port) {
    Monthly f(s, 0x100011d0, port);
    auto& c = f.c;
    f.save<16>();
    const Word bottom = f.keep(16, c.r(4));
    f.manager.base = f.load(29, -0x7bb0);
    const Word top = f.keep(17, c.r(3));
    f.data(22);
    c.set(4, 0);
    f.palette(24);
    f.pool = f.load(30, -0x5a10);
    f.push(0x160);
    c.set(5, c.u16(c.r(2) - 0x3b14));
    c.set(0, c.u8(c.r(2) - 0x3b12));
    c.put16(c.sp() + 0x48, c.r(5));
    c.put8(c.sp() + 0x4a, c.r(0));
    const Award current{f.keep(31, f.invoke<0x1073ef70>(0x10001228))};
    c.set(0, c.u32(current.base + 32));
    c.compare(0, Int(c.r(0)), -1);
    if (Int(c.r(0)) >= 0) f.draw(current, top, bottom);
    else f.empty(top, bottom, Results::List::monthly, 0x1000148c);
    f.finish<16>(0x160, c.r(3));
}
} // namespace cm::aot::award_screens
