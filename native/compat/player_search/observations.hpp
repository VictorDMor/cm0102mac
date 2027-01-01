#pragma once
#include "records.hpp"

namespace cm::aot::player_search {
inline void findHistory(State& s, Port* port) {
    Setup f(s, 0x102fe9b0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    f.load(31, -0x5078);
    const Book book{f.keep(9, c.r(3))};
    const Word person = c.r(4), create = c.r(5);
    f.spill(30);
    Word free = f.keep(8, -1);
    f.load(30, -0x7ba8);
    c.set(7, 0);
    f.save_link();
    c.set(6, 0);
    f.allocate_frame(0x70);
    for (Word i = 0; ; ++i) {
        c.compare(0, f.keep(0, i), 50);
        if (i == 50) break;
        const Word offset = f.keep(3, 4 + i * History::size);
        const Word id = f.keep(0, c.u32(person));
        const Word stored = f.keep(3, c.u32(book.base + offset));
        c.compare(0, Int(id), Int(stored));
        if (id == stored) {
            c.set(0, i);
            return f.restore<30>(0x70, book.row(i));
        }
        if (f.flag(create)) {
            c.compare(0, Int(f.keep(0, free)), -1);
            if (free == Word(-1)) {
                c.compare(0, Int(stored), -1);
                if (stored == Word(-1)) free = f.keep(8, i);
            }
        }
        c.set({{6, (i + 1) * History::size}, {7, i + 1}});
    }
    if (!f.flag(create)) return f.restore<30>(0x70, 0);
    c.compare(0, Int(f.keep(0, free)), -1);
    if (free != Word(-1)) {
        const Word offset = f.keep(6, free * History::size);
        const Word history = f.keep(30, book.base + offset + 4);
        f.invoke<0x102feaf0>(0x102fea6c, {book.base, history, person});
        return f.restore<30>(0x70, history);
    }
    f.alert(0x20da, 0x102fea8c);
    f.reject(f.load(4, -0x7bac));
    f.restore<30>(0x70);
}

struct Appearance {
    Word base;
    static constexpr Word stride = 76;
    Word id() const { return base; }
    Word entered() const { return base + 50; }
    Word departed() const { return base + 52; }
    Word dismissal() const { return base + 48; }
};

struct Observations : Setup {
    using Setup::Setup;
    Word match() const { return c.r(28); }
    Word stats() const { return c.r(29); }
    Word team() const { return c.r(30); }
    Book book() const { return {c.r(27)}; }

    bool eligible(Appearance row, Word index) {
        const auto absent = [&](Word address, bool byte) {
            const Int value = keep(0, byte ? c.i8(address) : c.i32(address));
            c.compare(0, value, -1);
            return value == -1;
        };
        if (absent(row.id(), false) || absent(row.base + 4, false)) return false;
        c.compare(0, keep(0, index), 10);
        if (index > 10 && absent(row.entered(), true)) return false;
        const Word id = keep(0, c.u32(row.id()));
        const Word base = keep(3, c.u32(c.r(24)));
        const Word person = keep(18, base + keep(0, id * 112));
        record(person);
        if (!person) return true;
        const Int stored = keep(3, c.u32(person));
        const Int count = keep(0, c.u32(c.r(25)));
        c.compare(0, stored, count);
        return stored < count;
    }

    void observe(Word person) {
        if (!present(keep(0, c.u32(team() + 144)))) return;
        if (!flag(invoke<0x1014c2e0>(0x102fe644, {team(), 0, 1, 0, 0}))) return;
        if (!flag(c.u8(c.r(22)))) return;
        c.set(3, c.u32(c.r(21)));
        c.set(4, c.u32(team() + 144));
        if (!present(invoke<0x106fdb00>(0x102fe664))) return;
        invoke<0x106fec70>(0x102fe678, {c.r(3), person, 0});
    }

    Word append(History h) {
        const Word total = keep(4, c.i16(h.base + 4));
        c.put16(h.base + 4, keep(0, total + 1));
        const Word length = keep(4, c.u8(h.length()));
        c.compare(0, length, 10);
        if (length == 10) {
            const Word first = keep(5, c.u8(h.first()));
            c.put8(h.first(), keep(0, first + 1));
            const Word advanced = keep(0, c.u8(h.first()));
            c.compare(0, advanced, 10);
            if (advanced == 10) c.put8(h.first(), keep(0, 0));
            return first;
        }
        const Int next = keep(5, std::int8_t(keep(0, c.u8(h.first()) + length)));
        c.compare(0, next, 10);
        const Word index = next >= 10 ? keep(5, next - 10) : Word(next);
        const Word n = keep(4, c.u8(h.length()));
        c.put8(h.length(), keep(0, n + 1));
        return index;
    }

    void scores(Appearance row, History h, Word index, Word side) {
        const Word position = keep(0, std::int8_t(index));
        const Word first = keep(4, c.u8(row.base + 39));
        const Word offset = keep(5, position * History::stride);
        flag(side);
        const Word slot = keep(18, h.base + offset);
        c.put8(slot + 27, first);
        const auto copy = [&](Word to, Word from) { c.put8(slot + to, keep(0, c.u8(row.base + from))); };
        copy(28, 34);
        c.put16(slot + 8, keep(0, c.u16(match() + 42)));
        c.put16(slot + 10, keep(0, c.u16(match() + 40)));
        copy(26, 33);
        copy(31, 53);
        copy(30, 45);
        copy(29, 44);
        const Word goals = keep(3, c.u8(match() + 67 + side));
        flag(side);
        c.put8(slot + 16, goals);
        c.put8(slot + 17, keep(0, c.u8(match() + 68 - side)));
        c.set(4, match());
        c.put32(slot + 20, keep(0, c.u32(match() + 8)));
        const Word id = keep(0, c.u32(book().base));
        const Word clubs = keep(3, c.u32(c.r(23)));
        const Word club = clubs + keep(0, id * 584);
        c.put8(slot + 24, invoke<0x10462b80>(0x102fe7e8, {club}));
        c.set(0, 0);
        constexpr Word fields[]{62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 40, 37, 38, 41, 42, 43, 35, 36};
        for (Word i = 0; i < std::size(fields); ++i)
            c.put8(slot + 32 + i, keep(3, c.u8(row.base + fields[i])));
        c.put8(slot + 50, 0);
        const Word competition = keep(3, c.u32(match()));
        const Word special = keep(0, c.u32(c.r(20)));
        c.compare(0, Int(competition), Int(special));
        c.put32(slot + 12, competition == special ? keep(0, 0 - c.r(16)) : c.r(16));
    }

    void minutes(Appearance row, Word index) {
        const Word flags = c.r(18) + 50, played = c.r(18) + 25;
        const auto mark = [&](Word bit) { c.put8(flags, keep(0, c.u8(flags) | bit)); };
        const auto valid = [&](Word minute) {
            const Int value = keep(0, std::int8_t(minute));
            c.compare(0, value, -1);
            return value >= 0;
        };
        c.compare(0, keep(0, index), 11);
        if (index < 11) {
            mark(1);
            if (valid(c.u8(row.departed()))) c.put8(played, c.r(0));
            else if (valid(c.u8(row.dismissal()))) {
                mark(4);
                c.put8(played, keep(0, c.u8(row.dismissal())));
            } else c.put8(played, keep(0, c.i16(stats() + 78)));
            return;
        }
        mark(2);
        const Word start = keep(3, c.u8(row.entered()));
        const Int entered = keep(0, std::int8_t(start));
        c.compare(0, entered, -1);
        if (entered == -1) {
            c.put8(played, keep(0, 0));
            return;
        }
        const Word end = keep(4, c.u8(row.departed()));
        if (valid(end)) c.put8(played, keep(0, end - start));
        else if (valid(c.u8(row.dismissal()))) {
            mark(4);
            const Word from = keep(3, c.u8(row.entered()));
            c.put8(played, keep(0, c.u8(row.dismissal()) - from));
        } else c.put8(played, keep(0, Word(c.i16(stats() + 78)) - start));
    }

    void run() {
        const Word id = keep(0, c.u32(book().base));
        const Word clubs = keep(4, c.u32(c.r(23)));
        c.set(30, clubs + keep(0, id * 584));
        invoke<0x102feb20>(0x102fe580);
        const Word home = keep(3, c.u32(match() + 12));
        const Word ours = keep(0, c.u32(book().base));
        c.compare(0, Int(home), Int(ours));
        const Word side = home == ours ? 0 : 1;
        if (!side) c.set(16, c.u32(match() + 16));
        else c.set(16, home);
        const Word block = side * 1636;
        c.set({{17, side}, {0, side}, {31, 0}, {26, block}, {19, 0}});
        for (Word index = 0; ; ++index) {
            c.compare(0, keep(0, index), 20);
            if (index == 20) return;
            const Word offset = keep(3, block + index * Appearance::stride);
            const Appearance row{keep(15, stats() + offset + 404)};
            if (eligible(row, index)) {
                const Word person = c.r(18);
                observe(person);
                const History h{invoke<0x102fe9b0>(0x102fe688, {book().base, person, 1})};
                if (!present(h.base)) {
                    alert(0x2032, 0x102fe6a8, 0x40, 0x38, 14, 13);
                    const Word running = load(3, -0x7bac);
                    c.put8(running, keep(0, 0));
                    return;
                }
                const Word next = append(h);
                scores(row, h, next, side);
                minutes(row, index);
            }
            c.set({{19, (index + 1) * Appearance::stride}, {31, index + 1}});
        }
    }
};

inline void recordMatch(State& s, Port* port) {
    Observations f(s, 0x102fe530, port);
    auto& c = f.c;
    f.save<13>();
    f.load(23, -0x7be8);
    c.set(28, c.r(4));
    f.load(20, -0x7aa8);
    c.set(27, c.r(3));
    f.load(21, -0x7978);
    c.set(29, c.r(5));
    f.load(22, -0x797c);
    f.load(24, -0x7be0);
    f.load(25, -0x7be4);
    f.load(13, -0x7ba8);
    f.load(14, -0x5078);
    f.push(0xb0);
    f.run();
    f.finish<13>(0xb0, c.r(3));
}
} // namespace cm::aot::player_search
