#pragma once
#include "archive.hpp"
#include "results.hpp"

namespace cm::aot::player_search {
// Searches embedded in a career have their own field order and older
// versions omit several fields. Each transfer is a separate error boundary.
template<bool read> struct SavedSearch : Storage {
    using Storage::Storage;
    Assignment list() const { return {c.r(read ? 26 : 27)}; }
    Word stream() const { return c.r(read ? 27 : 28); }
    Word running() const { return c.r(29); }

    void issue(Word split, Word line, Word slot) {
        alert(line, split, (read ? 0x478 : 0x428) - slot * 32, (read ? 0x110 : 0x100) - slot * 8);
    }
    bool error(Word split, Word line, Word slot) {
        issue(split, line, slot);
        reject(running());
        return false;
    }
    bool newer(Word back, Int threshold) {
        if constexpr (!read) return true;
        else {
            const Int version = invoke<0x10775550>(back, {c.u32(c.r(28))});
            c.set({{4, 0x40000}, {0, Word(threshold)}});
            c.compare(0, version, threshold);
            return version > threshold;
        }
    }

    bool field(Word at, Word size, Word slot, Word loadBack, Word saveBack, Word loadLine, Word saveLine,
               Word count = 1) {
        const Word back = 0x102f0000 + (read ? loadBack : saveBack);
        const Word done = invoke<read ? 0x10747a80 : 0x10747cc0>(back, {at, size, count, stream()});
        c.compare(0, Int(done), Int(count));
        return done == count || error(back + 32, read ? loadLine : saveLine, slot);
    }
    bool header() {
        const auto a = list();
        if (!field(a.scout(), 4, 1, 0x54, 0xf10, 0x7ff, 0x907) ||
            !field(a.slot(), 1, 2, 0xc8, 0xf84, 0x806, 0x90e) ||
            !field(a.base + 8, Header::bytes, 3, 0x13c, 0xff8, 0x80d, 0x915) ||
            !field(a.identity(), 24, 4, 0x1b0, 0x106c, 0x814, 0x91c) ||
            !field(a.club(), 4, 5, 0x224, 0x10e0, 0x81b, 0x923))
            return false;
        if constexpr (read) {
            const Int id = keep(0, c.i32(a.club()));
            c.compare(0, id, -1);
            if (id < -1) c.put32(a.club(), keep(0, -1));
        }
        if (!field(a.nation(), 4, 6, 0x2ac, 0x1154, 0x825, 0x92a) ||
            !field(a.region(), 1, 7, 0x320, 0x11c8, 0x82c, 0x931) ||
            !field(a.competition(), 4, 8, 0x394, 0x123c, 0x833, 0x938))
            return false;
        if (newer(0x102f03fc, 0x3e010) && !field(a.regional(), 1, 9, 0x420, 0x12b0, 0x83c, 0x93f)) return false;
        if (newer(0x102f0488, 0x3e039) &&
            (!field(a.special(), 1, 10, 0x4ac, 0x1324, 0x846, 0x946) ||
             !field(a.base + 420, 4, 11, 0x520, 0x1398, 0x84c, 0x94e))) return false;
        if (!field(a.base + 432, 8, 12, 0x594, 0x140c, 0x854, 0x955)) return false;
        if (newer(0x102f05fc, 0x3e010) && !field(a.base + 424, 8, 13, 0x620, 0x1480, 0x85d, 0x95c)) return false;
        return field(a.base + 440, 1, 14, 0x694, 0x14f4, 0x865, 0x963) &&
               field(a.base + 444, 8, 15, 0x708, 0x1568, 0x86c, 0x96a) &&
               field(a.base + 452, 8, 16, 0x77c, 0x15dc, 0x873, 0x971) &&
               field(a.base + 460, 4, 17, 0x7f0, 0x1650, 0x87a, 0x978, 10);
    }

    // Pre-0x3e033 rows also occupy 48 bytes, but only selected fields
    // are imported. Padding stays intact and the last byte becomes -1.
    void importRow(Word offset) {
        const auto a = list();
        const Word old = keep(4, c.r(28) + offset);
        const auto rows = [&](unsigned reg) { return keep(reg, c.u32(a.results())); };
        const Word first = rows(6);
        const Word code = keep(7, c.u8(old + 44));
        c.set({{0, offset + 44}, {12, offset + 36}, {23, offset + 24}});
        c.put8(first + offset + 44, code);
        c.set({{11, offset + 45}, {10, offset + 40}, {9, offset + 46}});
        const Word value = keep(24, c.u32(old + 36));
        c.set(8, offset + 32);
        const Word second = rows(25);
        c.set({{6, offset + 47}, {7, Word(-1)}, {5, c.r(5) + 1}});
        c.put32(second + offset + 36, value);
        const Word dest = rows(25);
        const Word year = keep(12, c.u16(old + 26));
        const Word date = keep(23, dest + offset + 24);
        c.put16(date + 2, year);
        c.put16(date, keep(12, c.i16(old + 24)));
        c.put8(date + 4, keep(12, c.u8(old + 28)));
        const Word rating = keep(25, c.u8(old + 45));
        c.put8(rows(12) + offset + 45, rating);
        const Word other = keep(12, c.u32(old + 40));
        c.put32(rows(11) + offset + 40, other);

        const Word table = rows(11);
        const Word id = keep(10, c.u32(old));
        const Result row{keep(11, table + offset)};
        c.set(3, offset + Result::size);
        c.put32(row.base, id);
        for (Word i = 4; i < 16; i += 4) c.put32(row.base + i, keep(10, c.u32(old + i)));
        row.stamp(*this, row.birth(), old + 16, 10);
        const Word last = keep(11, c.u8(old + 46));
        c.put8(rows(10) + offset + 46, last);
        const Word flags = keep(10, c.u8(old + 32));
        c.put8(rows(9) + offset + 32, flags);
        const Word again = keep(8, c.u8(old + 44));
        c.put8(rows(4) + offset + 44, again);
        c.put8(rows(4) + offset + 47, -1);
    }
    bool transferRows(Word base, Word back, Word line, Word slot) {
        const auto a = list();
        const Word done = invoke<read ? 0x10747a80 : 0x10747cc0>(back, {base, Result::size, c.r(5), stream()});
        const Word expected = keep(0, c.u32(a.count()));
        c.compare(0, Int(expected), Int(done));
        return expected == done || error(back + 36, line, slot);
    }
    bool readResults() {
        const auto a = list();
        dropResults(a, 0x102f0948);
        const Int capacity = keep(0, c.i32(a.capacity()));
        c.compare(0, capacity, 0);
        if (capacity <= 0) return true;
        c.put32(a.results(), invoke<0x10775130>(0x102f0964, {Word(capacity) * Result::size}));
        if (!present(keep(0, c.u32(a.results())))) {
            issue(0x102f098c, 0x89a, 20);
            c.set({{0, 0}, {3, Word(-1)}});
            c.put8(running(), 0);
            invoke<0x1076f7d0>(0x102f09cc);
        }
        const Int count = keep(0, c.i32(a.count()));
        c.compare(0, count, 0);
        if (count <= 0) return true;
        if (newer(0x102f09e0, 0x3e032)) {
            const Word rows = keep(3, c.u32(a.results()));
            c.set(6, stream());
            c.set(5, c.u32(a.count()));
            return transferRows(rows, 0x102f0a04, 0x8a4, 21);
        }
        const Word size = keep(0, c.u32(a.capacity())) * Result::size;
        const Word old = invoke<0x10775130>(0x102f0a74, {size});
        c.set(5, c.u32(a.count()));
        c.set(28, old);
        if (!transferRows(old, 0x102f0a88, 0x8ae, 22)) return false;
        c.set({{5, 0}, {3, 0}});
        for (;;) {
            const Int n = keep(0, c.i32(a.count()));
            c.compare(0, Int(c.r(5)), n);
            if (Int(c.r(5)) >= n) break;
            importRow(c.r(3));
        }
        invoke<0x10775170>(0x102f0bf8, {old});
        return true;
    }
    bool results() {
        const auto a = list();
        if constexpr (!read) invoke<0x102efcb0>(0x102f16bc, {a.base, 0});
        if (!field(a.capacity(), 4, 18, 0x864, 0x16d0, 0x881, 0x982) ||
            !field(a.count(), 4, 19, 0x8d8, 0x1744, 0x888, 0x989)) return false;
        if constexpr (read) return readResults();
        else {
            const Int count = keep(5, c.i32(a.count()));
            c.compare(0, count, 0);
            return count <= 0 || transferRows(c.u32(a.results()), 0x102f17c0, 0x993, 20);
        }
    }
    void history() {
        const auto a = list();
        const Int id = keep(0, c.u32(a.club()));
        c.compare(0, id, -1);
        if (id < 0) return;
        if constexpr (read) {
            const Word book = keep(23, invoke<0x10773520>(0x102f0e50, {Book::bytes}));
            record(book);
            if (book) invoke<0x102fe1b0>(0x102f0e60, {book, stream()});
            c.put32(a.history(), book);
        } else {
            const Word book = keep(3, c.u32(a.history()));
            if (present(book)) invoke<0x102fe3c0>(0x102f1a88, {book, stream()});
        }
    }
    bool transfer() {
        if (!stream()) return error(read ? 0x102f0004 : 0x102f0ec0, read ? 0x7f8 : 0x900, 0);
        const Word slot = read ? 23 : 21;
        const Word base = list().base;
        if (!header() || !results() ||
            !field(base + 512, 156, slot, 0xc0c, 0x1838, 0x8c9, 0x99b) ||
            !field(base + 668, 16, slot + 1, 0xc80, 0x18ac, 0x8d0, 0x9a2) ||
            !field(base + 684, 1, slot + 2, 0xcf4, 0x1920, 0x8d7, 0x9a9) ||
            !field(base + 685, 1, slot + 3, 0xd68, 0x1994, 0x8de, 0x9b0) ||
            !field(base + 686, 1, slot + 4, 0xddc, 0x1a08, 0x8e5, 0x9b7)) return false;
        history();
        return true;
    }
};

template<bool read> void saveGame(State& s, Port* port) {
    constexpr Word first = read ? 23 : 27, size = read ? 0x4c0 : 0x460;
    SavedSearch<read> f(s, read ? 0x102effc0 : 0x102f0e80, port);
    auto& c = f.c;
    f.template save<first>();
    f.record(f.keep(read ? 27 : 28, c.r(4)));
    if constexpr (read) f.load(28, -0x7b74);
    f.load(29, -0x7bac);
    f.load(30, -0x7ba8);
    c.set(read ? 26 : 27, c.r(3));
    f.load(31, -0x5078);
    f.push(size);
    f.template finish<first>(size, f.transfer());
}
} // namespace cm::aot::player_search
