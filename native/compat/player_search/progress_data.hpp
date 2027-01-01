#pragma once
#include "news_text.hpp"

namespace cm::aot::player_search {
struct ProgressData : NewsText {
    using NewsText::NewsText;
    Word article() const { return c.r(15); }
    Word output() const { return c.r(16); }
    Word buffer() const { return c.r(24); }
    Word cursor() const { return at(65); }
    Word identity() const { return at(0x108); }
    Word author() const { return at(0x33c); }
    Word place() const { return at(0x274); }
    Word rows() const { return at(0x1e8); }
    Word pool(Word offset) const { return c.r(30) + offset; }
    Links links() const { return {output(), buffer(), c.r(26), identity(), c.r(21), author(), place(), 13}; }
    bool fail(Word line, Word back, Word path, Word ext) {
        alert(line, back, path, ext, 30, 29);
        reject(c.r(28));
        return false;
    }

    bool enter() {
        save<13>();
        load(24, -0x7bb8);
        c.set(15, c.r(3));
        load(25, -0x7bbc);
        c.set(16, c.r(5));
        load(26, -0x7be0);
        load(27, -0x7be4);
        load(28, -0x7bac);
        load(29, -0x7ba8);
        load(30, -0x5078);
        push(0x460);
        c.put8(at(0x47f), c.r(4));
        invoke<0x10715880>(0x102f8130, {identity() + 16});
        const bool item = present(article());
        c.set({{23, 0}, {22, 0}});
        if (!item || !present(output())) return fail(0x139b, 0x102f8160, 232, 92);
        return true;
    }
    Word nextField(Word back, auto commit) { return field(article(), cursor(), back, commit); }
    void read() {
        c.set(21, std::int8_t(begin(article(), cursor(), 0x102f81bc)));
        invoke<0x1030e2a0>(0x102f81d0, {article(), cursor(), identity()});
        field(article(), cursor(), 0x102f81e4);
        nextField(0x102f81fc, [&] { c.set(19, c.r(3)); });
        nextField(0x102f8214, [&] { c.set(18, std::int8_t(c.r(3))); });
        nextField(0x102f822c, [&] { c.set(14, c.r(3)); });
        nextField(0x102f8244, [&] { c.set(20, std::int8_t(c.r(3))); });
        nextField(0x102f825c, [&] { c.set(13, c.r(3)); });
        nextField(0x102f8278, [&] { c.put8(at(0x405), keep(0, std::int8_t(c.r(3)))); });
        nextField(0x102f8294, [&] { c.put8(at(0x404), keep(0, std::int8_t(c.r(3)))); });
        nextField(0x102f82ac, [&] { c.put32(at(0x408), c.r(3)); });
        const Word special = keep(0, c.u8(at(0x404)));
        c.set(31, c.r(3));
        static constexpr Word offsets[] = {101, 100, 102, 110, 105, 106, 107, 109, 103, 104, 111};
        if (flag(special)) {
            c.set({{17, 0}, {23, 0}});
            while (below(c.r(17), c.r(31))) readPlayer();
            field(article(), cursor(), 0x102f839c);
            for (Word i = 0; i < std::size(offsets); ++i)
                nextField(0x102f83b4 + i * 24, [&] { c.put8(at(offsets[i]), c.r(3)); });
            nextField(0x102f84bc, [&] { c.set(22, c.r(3)); });
            field(article(), cursor(), 0x102f84d0);
            nextField(0x102f84e8, [&] { c.set(17, std::int8_t(c.r(3))); });
            const Word id = keep(0, c.u32(at(0x408)));
            const Word cell = load(4, -0x7be8);
            const Word offset = keep(5, id * 584);
            c.put8(at(112), c.r(3));
            const Word base = keep(4, c.u32(cell));
            const Word own = keep(0, c.r(22) * 584);
            c.set({{22, base + offset}, {23, base + own}});
        } else {
            c.set({{0, 0}, {17, 0}});
            for (Word offset : offsets) c.put8(at(offset), 0);
        }
        invoke<0x1074c570>(0x102f8548, {output()});
    }
    void readPlayer() {
        field(article(), cursor(), 0x102f82dc);
        nextField(0x102f82fc, [&] {
            const Word row = keep(22, rows() + c.r(23));
            c.set(0, c.r(4) + 1);
            c.put32(row, c.r(3));
        });
        for (Word i = 1; i <= 5; ++i)
            nextField(0x102f82fc + i * 24, [&] { c.put32(c.r(22) + 4 * i, c.r(3)); });
        c.put16(c.r(22) + 24, c.r(3));
        c.set({{23, c.r(23) + 28}, {17, c.r(17) + 1}});
    }

    void linkPlayer() {
        const Word row = keep(15, rows() + c.r(14));
        const Int id = keep(9, c.i32(row + 4));
        if (below(id, 0) || aboveLimit(id)) {
            alert(0x1516, 0x102f8ea4, 180, 84, 30, 29);
            c.put8(c.r(28), keep(0, 0));
            return;
        }
        const Word ids = keep(3, at(212));
        const Int selected = keep(0, c.i32(ids + c.r(13)));
        c.compare(0, id, selected);
        if (id != selected) return;
        const Word offset = keep(0, Word(id) * 112);
        const Word base = keep(7, c.u32(c.r(26)));
        c.set(3, c.u32(row + 8));
        c.set(6, at(288));
        c.set(4, c.u32(row + 12));
        c.set({{8, 1}, {19, base + offset}});
        c.set(5, c.u32(row + 16));
        c.set(7, 200);
        invoke<0x100cb590>(0x102f8f18);
        c.set(4, c.u32(row + 8));
        c.set(3, c.r(19));
        c.set(5, c.u32(row + 12));
        c.set(7, 0);
        c.set(6, c.u32(row + 16));
        if (flag(invoke<0x100cbde0>(0x102f8f30)))
            invoke<0x1074bab0>(0x102f8f4c, {output(), at(288), 0x7d7, c.r(19)});
    }
    bool aboveLimit(Int id) {
        const Int limit = keep(0, c.i32(c.r(27)));
        c.compare(0, id, limit);
        return id > limit;
    }
    void opponent() {
        const Word id = keep(0, c.u32(at(0x408)));
        const Word clubs = load(3, -0x7be8);
        const Word offset = keep(4, id * 584);
        const Word base = keep(0, c.u32(clubs));
        invoke<0x1077dbf0>(0x102f8e14, {place(), base + offset + 545});
        c.set({{3, 0}, {0, at(64)}});
        c.put8(at(64), 0);
        c.set({{3, buffer()}, {4, c.r(23)}, {5, c.r(22)}});
        c.put32(at(56), c.r(0));
        invoke<0x102ffd00>(0x102f8e48, {buffer(), c.r(23), c.r(22), c.r(17), at(100),
                                       Word(std::int8_t(c.r(31))), rows(), at(212)});
        invoke<0x1074b830>(0x102f8e54, {output(), buffer()});
        c.set({{17, 0}, {14, 0}});
        while (below(c.r(17), c.r(31))) {
            c.set({{18, 0}, {13, 0}});
            while (below(c.r(18), keep(0, c.i8(at(64))))) {
                linkPlayer();
                c.set({{13, c.r(13) + 4}, {18, c.r(18) + 1}});
            }
            c.set({{14, c.r(14) + 28}, {17, c.r(17) + 1}});
        }
        activate(links(), 0x102f8fa0, true);
    }
};
} // namespace cm::aot::player_search
