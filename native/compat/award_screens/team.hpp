#pragma once
#include "results.hpp"

namespace cm::aot::award_screens {
// An archived team has twenty 28-byte places, then the two dates.
// Only the first eleven can have a marker on the tactics diagram.
struct TeamSheet {
    Word base;
    Word begin() const { return base + 560; }
    Word end() const { return base + 568; }
    Word member(Word offset) const { return base + offset; }
};

struct Teams : Results {
    using Results::Results;
    Word top{}, bottom{}, archive{}, page{};
    Award current{};
    TeamSheet sheet{};
    Word formation() const { return c.sp() + 0x220; }

    void prepare() {
        if (!flag(c.u8(c.r(2) - 0x3b06))) {
            const auto reserve = invoke<0x1076bb20>(0x10001558, {0, 0, 64, 0});
            c.set(0, 1);
            c.put16(c.r(2) - 0x3b04, reserve);
            c.put8(c.r(2) - 0x3b06, 1);
        }
        c.set(4, c.u16(c.r(2) - 0x3b10));
        c.set(3, formation());
        c.set(0, c.u16(c.r(2) - 0x3b0e));
        c.put16(c.sp() + 0x6c, c.r(4));
        c.put16(c.sp() + 0x6e, c.r(0));
        invoke<0x10110c80>(0x1000157c);
        const auto award = invoke<0x1073ef70>(0x10001588, {manager.base, 0});
        c.set(0, award);
        current = Award{keep(19, award)};
        page = invoke<0x1073ef70>(0x1000159c, {manager.base, 1});
        c.set({{0, page}, {3, award}, {16, page}});
        archive = keep(18, invoke<0x1044b650>(0x100015ac));
        record(archive);
    }

    void select() {
        const Word count = keep(0, c.i16(archive));
        c.compare(0, Int(page), Int(count));
        if (Int(page) >= Int(count)) page = keep(16, 0);
        c.set(0, 0);
        load(3, -0x5a1c);
        c.put32(c.sp() + 0x38, 0);
        c.set(0, Word(-1));
        c.set_f(1, c.f32(c.r(3)));
        c.set(7, c.sp() + 0x84);
        c.put32(c.sp() + 0x3c, Word(-1));
        c.set({{8, c.sp() + 0x80}, {9, c.sp() + 0x7c}, {10, c.sp() + 0x78}});
        c.set(4, c.u32(top));
        c.set(3, 480);
        c.set(6, c.u32(bottom));
        c.set(5, 780);
        invoke<0x103cbb30>(0x10001600);
        c.set(0, c.u32(archive + 8));
        c.set(21, 0);
        c.put32(archive + 12, c.r(0));
        // Preserve the signed byte comparison. With 129 or more
        // records a valid page 128 can never satisfy this stop test.
        for (Word step = 0;; ++step) {
            c.set(21, step);
            const Word cursor = keep(0, std::int8_t(step));
            c.compare(0, Int(cursor), Int(page));
            if (Int(cursor) >= Int(page)) break;
            invoke<0x10738e30>(0x10001618, {archive});
        }
        sheet = TeamSheet{keep(31, invoke<0x10738ff0>(0x10001630, {archive}))};
    }

    void season() {
        if (flag(c.u8(current.base + 40))) {
            c.set(3, 0x51ec0000);
            const auto year = keep(7, c.u16(sheet.end() + 2));
            c.set(0, 0x51eb851f);
            c.set(5, c.u16(sheet.begin() + 2));
            carry(high(0x51eb851f, year), 5);
            c.set(0, year - year % 100);
            invoke<0x1077b720>(0x10001680, {message, pool + 0x87, c.r(5), year % 100});
        } else {
            c.set(5, c.u16(sheet.begin() + 2));
            invoke<0x1077b720>(0x10001694, {message, pool + 0x8f});
        }
    }

    void dates() {
        const Word copy = c.sp() + 0x88;
        c.set(0, c.u32(sheet.end()));
        c.set(4, 0);
        c.set(5, c.u32(sheet.end() + 4));
        c.put32(copy, c.r(0));
        c.set(0, c.u16(sheet.begin() + 2));
        c.set(3, c.u16(copy + 2));
        c.put32(copy + 4, c.r(5));
        c.compare_logical(0, c.r(3), c.r(0));
        if (c.r(3) == c.r(0)) {
            c.set(0, c.i16(copy));
            c.compare(0, Int(c.r(0)), Int(c.r(6)));
            if (c.r(0) == c.r(6)) c.set(4, 1);
        }
        c.compare(0, Int(c.r(4)), 0);
        if (c.r(4)) invoke<0x10716eb0>(0x100018c4, {sheet.begin(), message, 2000, 255});
        else {
            invoke<0x10715e00>(0x100018dc, {sheet.begin(), c.sp() + 0x158, 200, 255});
            invoke<0x10715e00>(0x100018f0, {sheet.end(), c.sp() + 0x90, 200, 255});
            invoke<0x1077b720>(0x10001904, {message, pool + 0xc3, c.sp() + 0x158, c.sp() + 0x90});
        }
    }

    void pageButton(bool annual, bool previous) {
        const Word shift = annual ? 0 : 0x270;
        const Word label = c.sp() + 0x158;
        invoke<0x10727890>((previous ? 0x10001744 : 0x100017e4) + shift,
                           {label, pool + (annual ? 0xb2 : 0xcb)});
        invoke<0x1077b720>((previous ? 0x10001754 : 0x100017f4) + shift,
                           {message, pool + (previous ? 0xb7 : 0xbd), label});
        bool enabled;
        if (previous) {
            const Word count = keep(3, c.i16(archive));
            const Word last = keep(0, count - 1);
            c.compare(0, Int(page), Int(last));
            enabled = Int(page) < Int(last);
        } else {
            c.compare(0, Int(page), 0);
            enabled = Int(page) > 0;
        }
        const Word colour = keep(enabled ? 4 : 0, c.u16(ordinary));
        if (enabled) c.set({{8, previous ? 4u : 5u}, {0, 0}});
        c.set(3, manager.base);
        c.put32(c.sp() + 0x38, colour);
        c.set({{4, c.r(15)}, {5, previous ? 0u : 1u}, {6, 0}});
        c.put32(c.sp() + 0x3c, message);
        c.set({{7, 48}, {9, enabled ? 12u : 44u}, {10, 1}});
        if (enabled) {
            c.put32(c.sp() + 0x40, c.r(8));
            c.put32(c.sp() + 0x44, 0);
        }
        c.set(8, c.u16(c.r(13)));
        if (enabled) invoke<0x107444e0>((previous ? 0x100017a4 : 0x1000183c) + shift);
        else invoke<0x107445a0>((previous ? 0x100017d8 : 0x10001870) + shift);
    }

    void header() {
        c.set(6, c.i16(sheet.begin()));
        c.compare(0, Int(c.r(6)), -1);
        const bool annual = c.r(6) == Word(-1);
        if (annual) season();
        else dates();
        c.set(5, c.u32(top));
        c.set({{0, 3}, {3, manager.base}, {4, 110}});
        c.put32(c.sp() + 0x38, 3);
        c.set({{7, c.r(5) + 35}, {6, 470}, {8, 2}});
        c.set(0, c.u16(c.r(15)));
        c.set({{9, 0}, {10, 12}});
        c.put32(c.sp() + 0x3c, c.r(0));
        c.put32(c.sp() + 0x40, message);
        invoke<0x10744390>(annual ? 0x100016cc : 0x1000193c);
        c.set(3, c.u32(top));
        c.set(0, c.r(3) + 40);
        c.put32(top, c.r(0));
        c.set(0, c.i16(archive));
        c.compare(0, Int(c.r(0)), 1);
        if (Int(c.r(0)) <= 1) return;
        c.set(4, c.u32(top));
        c.set({{10, 0}, {3, 1}, {0, Word(-1)}});
        c.put32(c.sp() + 0x38, 0);
        c.set({{5, c.r(4) - 65}, {7, c.r(4) - 45}, {4, 530}});
        c.put32(c.sp() + 0x3c, 1);
        c.set({{6, 780}, {8, 2}, {9, 0}});
        c.put32(c.sp() + 0x40, 0);
        c.set(10, 1);
        c.put32(c.sp() + 0x44, Word(-1));
        display();
        c.set(15, invoke<0x107198c0>(annual ? 0x10001734 : 0x100019a4));
        pageButton(annual, true);
        pageButton(annual, false);
    }

    void display() {
        c.set(0, c.i16(manager.active()));
        c.set(0, c.r(0) * 0x2c0);
        c.set(3, manager.base + c.r(0));
        c.set(3, c.u32(c.r(3) + 36));
    }

    void grid() {
        const Word height = invoke<0x1076d470>(0x10001ae8, {2});
        c.set(5, c.u32(top));
        c.set(6, 0);
        c.set(7, c.u32(bottom));
        c.set({{4, 2}, {0, Word(-1)}, {21, manager.active()}, {8, c.r(7) - c.r(5)}});
        c.put32(c.sp() + 0x38, 0);
        c.set({{8, c.r(8) - 16}, {9, c.sp() + 0x6c}});
        c.set(3, lines(c.r(8), height, 0x10001b10));
        c.put32(c.sp() + 0x3c, 2);
        c.set(4, 110);
        c.put32(c.sp() + 0x40, 0);
        c.set({{6, 470}, {8, 4}});
        c.put32(c.sp() + 0x44, Word(-1));
        c.set(10, c.r(3) & 255);
        display();
        c.set(25, invoke<0x107198c0>(0x10001b44));
    }

    void number(Word member, Word index, bool pitch) {
        c.set(5, c.u8(member + 20));
        const bool assigned = flag(c.r(5));
        const Word value = assigned ? Word(std::int8_t(c.r(5))) : index + 1;
        const Word back = pitch ? (assigned ? 0x10001e64 : 0x10001e7c) : (assigned ? 0x10001b78 : 0x10001b8c);
        invoke<0x1077b720>(back, {message, pool + 0x8f, value});
    }

    bool member(Word record, unsigned clubRegister) {
        c.set(3, c.u32(record));
        c.compare(0, Int(c.r(3)), -1);
        if (Int(c.r(3)) < 0) return false;
        c.set(0, c.u32(record + 16));
        c.set(4, c.r(3) * 112);
        load(3, -0x7be0);
        c.compare(0, Int(c.r(0)), -1);
        c.set(3, c.u32(c.r(3)));
        c.set(17, c.r(3) + c.r(4));
        if (Int(c.r(0)) >= 0) {
            c.set(0, c.r(0) * 584);
            c.set(3, c.u32(clubs));
            c.set(clubRegister, c.r(3) + c.r(0));
        } else c.set(clubRegister, 0);
        return true;
    }

    bool name(Word record, bool pitch) {
        c.set(3, c.u32(record + 4));
        c.set(6, message);
        c.set(4, c.u32(record + 8));
        c.set(7, 2000);
        c.set(5, c.u32(record + 12));
        c.set(8, pitch ? 5 : 1);
        c.set(9, c.u32(record));
        invoke<0x100cb590>(pitch ? 0x10001f1c : 0x10001c78);
        c.set(4, c.u32(record + 4));
        c.set(3, c.r(17));
        c.set(5, c.u32(record + 8));
        c.set(7, 0);
        c.set(6, c.u32(record + 12));
        return flag(invoke<0x100cbde0>(pitch ? 0x10001f34 : 0x10001c90));
    }

    void rosterRow(Word record, Word row) {
        number(record, row, false);
        c.set(0, c.u16(ordinary));
        c.set(22, row);
        c.compare(0, Int(row), 11);
        c.set(3, manager.base);
        c.put32(c.sp() + 0x38, c.r(0));
        c.set({{4, c.r(25)}, {6, row}, {5, 0}});
        c.put32(c.sp() + 0x3c, message);
        c.set(7, 48);
        if (Int(row) < 11) {
            load(8, -0x7bdc);
            c.set(8, c.u16(c.r(8)));
        } else c.set(8, c.u16(c.r(2) - 0x3b04));
        c.set({{9, 12}, {10, 1}});
        invoke<0x107445a0>(0x10001bd4);
        if (!member(record, 16)) return;
        const auto club = c.r(16);
        if (present(club) && flag(invoke<0x1014c2e0>(0x10001c30, {club, 0, 1, 0, 0}))) c.set(15, c.u16(accent));
        else {
            c.set(0, row);
            c.compare(0, Int(row), 11);
            c.set(15, c.u16(Int(row) < 11 ? ordinary : c.r(13)));
        }
        if (name(record, false)) link(c.r(25), 2, row, 1, 2, message, 2007, c.r(17), c.r(15), 0x10001cd0);
        else {
            c.put32(c.sp() + 0x38, c.r(15));
            c.put32(c.sp() + 0x3c, message);
            cell(c.r(25), 2, row, 1, 1, 2, 0x10001d00);
        }
        if (present(club)) {
            c.set(4, c.u16(accent));
            link(c.r(25), 3, row, 1, 2, club + 545, 2005, club, c.r(4), 0x10001d48);
        }
    }

    void roster() {
        grid();
        for (Word index = 0;; ++index) {
            const Word offset = index * 28;
            c.set({{20, index}, {24, offset}});
            const Word reserves = keep(0, c.u8(current.base + 0x298));
            const Word row = keep(6, std::int8_t(index));
            const Word total = keep(0, keep(3, std::int8_t(reserves)) + 11);
            c.compare(0, Int(row), Int(total));
            if (Int(row) >= Int(total)) break;
            rosterRow(keep(23, sheet.member(offset)), row);
        }
    }

    void coordinates(Word index) {
        const Word pos = invoke<0x10111240>(0x10001dd0, {formation(), index, 0});
        c.set(19, invoke<0x10111630>(0x10001de0, {formation(), pos, 0}));
        invoke<0x10111240>(0x10001df4, {formation(), index, 0});
        c.set(4, c.u32(c.sp() + 0x84));
        c.set(10, c.r(19));
        c.set(5, c.u32(c.sp() + 0x80));
        c.set(8, c.sp() + 0x74);
        c.set(6, c.u32(c.sp() + 0x7c));
        c.set(9, c.sp() + 0x70);
        c.set(7, c.u32(c.sp() + 0x78));
        invoke<0x103ce330>(0x10001e14);

        if (present(c.r(20)))
            invoke<0x100c7a50>(0x10001e30, {c.r(20), 1, c.sp() + 0x6a, c.sp() + 0x68});
        else {
            load(3, -0x7bdc);
            c.set(4, c.u16(ordinary));
            c.set(0, c.u16(c.r(3)));
            c.put16(c.sp() + 0x6a, c.r(4));
            c.put16(c.sp() + 0x68, c.r(0));
        }
    }

    void shirt() {
        const Word y = keep(8, c.u32(c.sp() + 0x70));
        c.set(3, 0x10000);
        const Word x = keep(7, c.u32(c.sp() + 0x74));
        c.set(4, 0x10030);
        const Word colour = keep(10, c.u16(c.sp() + 0x68));
        c.set({{11, 0}, {3, 1}, {0, Word(-1)}});
        c.put32(c.sp() + 0x38, 0x10030);
        c.set({{5, x - 13}, {6, y - 18}, {7, x + 13}});
        c.put32(c.sp() + 0x3c, colour);
        c.set({{8, y + 8}, {4, 1}, {9, 0}});
        c.put32(c.sp() + 0x40, colour);
        c.set(10, 0);
        c.put32(c.sp() + 0x44, 0);
        c.put32(c.sp() + 0x48, 1);
        c.set(3, c.u16(c.sp() + 0x6a));
        c.put32(c.sp() + 0x4c, c.r(3));
        c.put32(c.sp() + 0x50, message);
        for (Word offset : {0x54, 0x58, 0x5c}) c.put32(c.sp() + offset, 0);
        c.put32(c.sp() + 0x60, Word(-1));
        c.set(0, c.i16(c.r(21)));
        c.set(3, c.r(0) * 0x2c0);
        c.set(0, c.r(3) + 36);
        c.set(3, c.u32(manager.base + c.r(0)));
        invoke<0x10719740>(0x10001efc);
    }

    void playerLabel(bool linked) {
        const auto y = keep(linked ? 7 : 4, c.u32(c.sp() + 0x70));
        if (linked) c.set(4, 1);
        else c.set(0, 1);
        const auto x = keep(6, c.u32(c.sp() + 0x74));
        if (linked) c.set(0, 2007);
        c.set({{3, manager.base}, {5, y + 6}});
        c.put32(c.sp() + 0x38, 1);
        c.set({{4, x - 30}, {6, x + 30}, {7, y + 16}});
        const Word colour = keep(linked ? 11 : 0, c.u16(accent));
        c.set({{8, 1}, {9, 0}, {10, 12}});
        c.put32(c.sp() + 0x3c, colour);
        c.put32(c.sp() + 0x40, message);
        if (linked) {
            c.put32(c.sp() + 0x44, 2007);
            c.put32(c.sp() + 0x48, c.r(17));
            invoke<0x10744430>(0x10001f88);
        } else invoke<0x10744390>(0x10001fcc);
    }

    void pitch() {
        invoke<0x1044bce0>(0x10001d74, {current.base, formation()});
        for (Word index = 0;; ++index) {
            const Word offset = index * 28;
            c.set({{16, index}, {13, offset}, {0, index}});
            c.compare(0, Int(index), 11);
            if (index == 11) break;
            const Word place = keep(15, sheet.member(offset));
            if (!member(place, 20)) continue;
            coordinates(index);
            number(place, index, true);
            shirt();
            playerLabel(name(place, true));
        }
    }
};

inline void teamHistory(State& s, Port* port) {
    Teams f(s, 0x10001500, port);
    auto& c = f.c;
    f.save<13>();
    f.clubs = f.load(14, -0x7be8);
    f.top = f.keep(20, c.r(3));
    f.load(15, -0x7bd8);
    f.bottom = f.keep(17, c.r(4));
    f.accent = f.load(26, -0x7bd0);
    f.ordinary = f.load(27, -0x7bc8);
    f.load(13, -0x7bc4);
    f.message = f.load(28, -0x7bb8);
    f.manager.base = f.load(29, -0x7bb0);
    f.pool = f.load(30, -0x5a10);
    f.push(0x1b50);
    f.prepare();
    if (f.archive) {
        f.select();
        f.header();
        f.roster();
        f.pitch();
        f.invoke<0x10738c20>(0x10001fec, {f.archive, 1});
    } else f.empty(f.top, f.bottom, Results::List::team, 0x10001ff8);
    f.finish<13>(0x1b50, c.r(3));
}
} // namespace cm::aot::award_screens
