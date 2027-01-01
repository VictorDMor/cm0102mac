#pragma once
#include "results.hpp"

namespace cm::aot::award_screens {

struct Annual : Results {
    using Results::Results;
    Award current{};
    Word top{}, valueInk{};
    Word archive() const { return c.sp() + 0x118; }
    Word lower() const { return c.sp() + 0x18c; }

    void year(Word season, bool latest) {
        c.set(4, c.u8(current.base + 32));
        if (flag(c.r(4))) {
            c.set(3, 0x51ec0000);
            const Word end = keep(latest ? 7 : 0, c.u16(season));
            const Word centuries = high(0x51eb851f, end);
            carry(centuries, 5);
            const Word base = (end / 100) * 100;
            if (latest) c.set(0, base);
            else c.set(7, 0);
            invoke<0x1077b720>(latest ? 0x100007ec : 0x10000cc4,
                              {message, pool + 0x87, end - Word(std::int8_t(c.r(4))), end - base});
        } else {
            c.set(5, c.u16(season));
            invoke<0x1077b720>(latest ? 0x10000800 : 0x10000cd8, {message, pool + 0x8f});
        }
    }

    // The archive is a temporary list. The current podium is formatted
    // in place by copying the runner-up and bronze fields over the winner.
    void selectPlace(Word season, Word row) {
        c.compare(0, row, 1);
        if (row != 1) c.compare(0, row, 2);
        if (!row) return;
        for (Word offset : {16, 4, 8, 12, 24, 20}) {
            c.set(0, c.u32(season + offset + row * 24));
            c.put32(season + offset, c.r(0));
        }
    }

    // Compare the archived name before making a live link. The text
    // itself is built from the three original name keys in both cases.
    Word name(Word season, bool latest) {
        const auto id = keep(0, c.u32(season + 16));
        c.compare(0, Int(id), -1);
        Word person = 0;
        if (Int(id) >= 0) {
            c.set(0, id * 112);
            c.set(3, c.u32(staff));
            c.set(5, c.u32(season + 8));
            c.set(7, 0);
            c.set(6, c.u32(season + 12));
            c.set(3, c.r(3) + c.r(0));
            if (flag(invoke<0x100cbde0>(latest ? 0x10000998 : 0x10000d3c))) {
                c.set(0, c.u32(season + 16));
                c.set(3, c.u32(staff));
                c.set(0, c.r(0) * 112);
                person = c.r(3) + c.r(0);
            }
        }
        c.set(latest ? 16 : 14, person);
        c.set(3, c.u32(season + 4));
        c.set(6, c.sp() + 0x50);
        c.set(4, c.u32(season + 8));
        c.set(7, 200);
        c.set(5, c.u32(season + 12));
        c.set(8, 1);
        c.set(9, c.u32(season + 16));
        invoke<0x100cb590>(latest ? 0x100009d8 : 0x10000d7c);
        invoke<0x1077b720>(latest ? 0x100009e8 : 0x10000d8c, {message, pool + 0x92, c.sp() + 0x50});
        return person;
    }

    void personLink(Word grid, Word row, Word person, bool latest) {
        if (present(person)) {
            if (latest) personCell(grid, row, person, true, 0x10000a10, 0x10000a90, 0x10000ad8, true);
            else personCell(grid, row, person, false, 0x10000db4, 0x10000e34, 0x10000e7c, true);
        } else {
            present(person);
            c.set(0, c.u16(ordinary));
            c.put32(c.sp() + 0x38, c.r(0));
            c.put32(c.sp() + 0x3c, message);
            cell(grid, 1, row, latest ? 1 : 2, 1, latest ? 3 : 2, latest ? 0x10000b0c : 0x10000eb0);
        }
    }

    void blank(Word grid, Word col, Word row, Word back) {
        c.set(5, c.u16(col == 2 ? accent : ordinary));
        c.set(0, pool + 0x97);
        c.put32(c.sp() + 0x38, c.r(5));
        c.put32(c.sp() + 0x3c, c.r(0));
        if (col == 3) {
            c.set({{3, manager.base}, {4, grid}, {6, row}, {5, col}, {7, 48}, {9, 12}, {10, 1}});
            c.set(8, c.u16(valueInk));
            invoke<0x107445a0>(back);
        } else cell(grid, col, row, 2, 1, 2, back);
    }

    void olderClub(Word grid, Word row, Word id) {
        Word club = 0;
        if (Int(id) >= 0) {
            c.set(0, id * 584);
            c.set(3, c.u32(clubs));
            club = c.r(3) + c.r(0);
        }
        c.set(11, club);
        if (present(club)) {
            const Word colour = keep(4, c.u16(accent));
            link(grid, 2, row, 2, 2, club + 545, 2005, club, colour, 0x10000f18);
        } else blank(grid, 2, row, 0x10000f50);
    }

    void result(Word season, Word grid, Word row, bool latest) {
        const Word first = keep(4, c.u32(season + 4));
        c.compare(0, Int(first), -1);
        if (Int(first) < 0) {
            if (!latest) {
                blank(grid, 1, row, 0x10000fe0);
                blank(grid, 2, row, 0x10001014);
            }
            blank(grid, 3, row, latest ? 0x10000bf4 : 0x10001048);
            return;
        }
        personLink(grid, row, name(season, latest), latest);
        const auto club = keep(0, c.u32(season + 24));
        c.compare(0, Int(club), -1);
        if (!latest) olderClub(grid, row, club);
        else if (Int(club) >= 0) clubCell(grid, row, club, 0x10000b64);

        if (flag(c.u8(current.base + 33))) {
            c.set(5, c.u32(season + 20));
            invoke<0x1077b720>(latest ? 0x10000b80 : 0x10000f6c, {message, pool + 0x8f});
        } else {
            c.set(0, 0);
            c.put8(message, 0);
        }
        caption(grid, 3, row, message, valueInk, latest ? 0x10000bbc : 0x10000fa8);
    }

    Word grid(Word back) {
        c.set(0, c.i16(c.r(14)));
        c.set(3, c.r(0) * 0x2c0);
        c.set(0, c.r(3) + 0x24);
        c.set(3, c.u32(manager.base + c.r(0)));
        return invoke<0x107198c0>(back);
    }
    void heading() {
        c.set(5, c.u32(top));
        c.set(0, 3);
        load(8, -0x7bd8);
        c.set(3, manager.base);
        c.put32(c.sp() + 0x38, 3);
        c.set({{4, 110}, {7, c.r(5) + 35}, {6, 780}});
        c.set(0, c.u16(c.r(8)));
        c.set({{8, 2}, {9, 0}, {10, 12}});
        c.put32(c.sp() + 0x3c, c.r(0));
        c.put32(c.sp() + 0x40, message);
        invoke<0x10744390>(0x1000083c);
        c.set(4, c.u32(top));
        c.set(3, 3);
        c.set(0, c.r(4) + 40);
        c.put32(top, c.r(0));
    }
    void podium(Word season) {
        year(season, true);
        heading();
        const Word height = invoke<0x1076d470>(0x10000850);
        c.set(5, c.u32(top));
        const Word size = keep(18, 3 * height + 16);
        c.put32(c.sp() + 0x38, 0);
        c.put32(c.sp() + 0x3c, 2);
        c.set(14, manager.active());
        c.put32(c.sp() + 0x40, 0);
        c.put32(c.sp() + 0x44, Word(-1));
        c.set({{4, 110}, {6, 780}, {7, c.r(5) + size}, {8, 4}, {9, c.sp() + 0x4c}, {10, 3}});
        const Word table = keep(19, grid(0x100008a8));
        c.set(17, 0);
        for (Word row = 0; row < 3; ++row) {
            const Word place = invoke<0x107467a0>(0x100008c0, {row + 1, Word(-1)});
            caption(table, 0, row, place, dateInk, 0x100008f0);
            selectPlace(season, row);
            result(season, table, row, true);
            c.set(17, row + 1);
            c.compare(0, Int(row + 1), 3);
        }
        c.set(0, c.u32(top));
        c.set(3, 2);
        c.set(4, size + c.r(0));
        c.set(0, c.r(4) + 5);
        c.put32(top, c.r(0));
    }

    struct ListArea {
        Word rows, next, table;
    };

    ListArea startList() {
        const Word height = invoke<0x1076d470>(0x10000c18);
        c.set(4, c.u32(lower()));
        c.set(6, 0);
        c.set(5, c.u32(top));
        c.set(0, Word(-1));
        c.set(7, c.u32(c.r(4)));
        c.set({{4, 1}, {9, c.sp() + 0x48}, {8, c.r(7) - c.r(5)}});
        c.put32(c.sp() + 0x38, 0);
        c.set(3, lines(c.r(8), height, 0x10000c3c));
        c.put32(c.sp() + 0x3c, 1);
        c.set({{4, 110}, {8, 4}});
        c.put32(c.sp() + 0x40, 0);
        c.set(6, 780);
        c.put32(c.sp() + 0x44, Word(-1));
        const Word rows = keep(16, c.r(3) & 255);
        c.set(10, rows);
        const Word table = keep(18, grid(0x10000c74));
        c.set(17, 0);
        return {rows, 0, table};
    }

    void padding(ListArea area) {
        const Word blank = keep(13, pool + 0x97);
        for (Word row = area.next;; ++row) {
            c.set(17, row);
            c.compare(0, Int(row), Int(area.rows));
            if (Int(row) >= Int(area.rows)) break;
            for (Word col = 0; col < 4; ++col) {
                const bool edge = col == 0 || col == 3;
                c.set(0, c.u16(col == 2 ? accent : ordinary));
                c.put32(c.sp() + 0x38, c.r(0));
                c.put32(c.sp() + 0x3c, blank);
                cell(area.table, col, row, 2, edge ? 12 : 1, edge ? 1 : 2, 0x10001098 + col * 48);
            }
        }
    }

    void draw(Word records) {
        c.set(0, c.u32(records + 8));
        c.set(13, 0);
        c.put32(records + 12, c.r(0));
        // The first record initializes the table. An empty but non-null
        // list leaves the caller's padding parameters untouched.
        ListArea area{c.r(16), c.r(17), c.r(18)};
        for (Word index = 0;; ++index) {
            c.set(13, index);
            const Word season = invoke<0x10738e30>(0x10001058, {c.u32(archive())});
            record(keep(31, season));
            if (!season) break;
            c.compare(0, Int(index), 0);
            if (!index) {
                podium(season);
                area = startList();
            } else {
                year(season, false);
                caption(area.table, 0, area.next, message, dateInk, 0x10000d08);
                result(season, area.table, area.next, false);
                c.set(17, ++area.next);
            }
        }
        padding(area);
        invoke<0x10738c20>(0x10001140, {c.u32(archive()), 1});
    }
};

inline void annualHistory(State& s, Port* port) {
    Annual f(s, 0x10000710, port);
    auto& c = f.c;
    f.save<13>();
    f.manager.base = f.load(28, -0x7bb0);
    f.top = f.keep(15, c.r(3));
    f.valueInk = f.load(20, -0x7bec);
    f.clubs = f.load(21, -0x7be8);
    c.set(3, f.manager.base);
    f.staffCount = f.load(22, -0x7be4);
    f.palette(23);
    f.pool = f.load(29, -0x5a10);
    f.push(0x170);
    for (Word i = 0; i < 4; ++i) c.set(i == 3 ? 0 : 7 - i, c.u16(c.r(2) - 0x3b1c + 2 * i));
    c.put32(f.lower(), c.r(4));
    c.set(4, 0);
    c.put16(c.sp() + 0x4c, c.r(7));
    c.put16(c.sp() + 0x4e, c.r(6));
    c.put16(c.sp() + 0x48, c.r(5));
    c.put16(c.sp() + 0x4a, c.r(0));
    f.current = Award{f.keep(30, f.invoke<0x1073ef70>(0x1000077c))};
    const Word records = f.invoke<0x1044d210>(0x10000784);
    f.record(f.keep(0, records));
    c.put32(f.archive(), records);
    if (records) f.draw(records);
    else f.empty(f.top, f.lower(), Results::List::annual, 0x1000114c);
    f.finish<13>(0x170, c.r(3));
}
} // namespace cm::aot::award_screens
