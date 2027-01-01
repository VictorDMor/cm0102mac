#pragma once
#include "files.hpp"

namespace cm::aot::player_search {
struct FileReader : File {
    using File::File;
    Assignment list() const { return {c.r(28)}; }
    Word quiet() const { return c.r(25); }
    Word running() const { return c.r(27); }
    Word at(Word offset) const { return c.sp() + offset; }

    bool error(Word line, Word split, Word index) {
        stop(running(), quiet(), line, split, 0x2c8 - index * 32, 0xc0 - index * 8);
        if (present(file())) close(0x102f2510);
        return false;
    }
    bool read(Word data, Word size, Word back, Word line, Word index) {
        const Word n = invoke<0x10775fe0>(back, {data, size, 1, file()});
        c.compare_logical(0, n, 1);
        return n == 1 || error(line, back + 40, index);
    }
    bool header() {
        const Word path = c.r(26);
        if (!path) return error(0x9dd, 0x102f1af0, 0);
        const Word handle = keep(30, invoke<0x10739de0>(0x102f1b38, {path, c.r(31) + 156}));
        record(handle);
        if (!handle) return error(0x9e1, 0x102f1b60, 1);
        const Word marker = invoke<0x107464d0>(0x102f1ba0);
        c.compare_logical(0, keep(0, marker + 0x0e010000), 0xfff1);
        if (marker != type) {
            if (!flag(quiet())) invoke<0x10769b60>(0x102f1bc4, {c.r(31) + 31, c.r(31) + 159, 0});
            close(0x102f1bcc);
            return false;
        }
        const Header header{at(0x304)};
        if (!read(header.base, Header::bytes, 0x102f1be8, 0x9f3, 2)) return false;
        const Word word = keep(3, c.u32(header.base));
        c.compare_logical(0, keep(0, word - 0x20000), 0x4a9e);
        if (word != 0x24a9e) return error(0x9f7, 0x102f1c7c, 3);
        const Word version = keep(0, c.u8(header.base + 4));
        c.compare(0, version, 1);
        if (version != 1) return error(0x9fb, 0x102f1ce4, 4);
        const Word kind = keep(3, c.u8(header.base + 5));
        const Word scope = keep(0, c.u8(list().scope()));
        c.set({{3, Word(std::int8_t(kind))}, {0, Word(std::int8_t(scope))}});
        c.compare(0, std::int8_t(kind), std::int8_t(scope));
        if (kind != scope) return error(0x9ff, 0x102f1d58, 5);
        move(0x102f1da4, header.base, list().base + 8, Header::bytes);
        const Word cell = load(3, -0x7450);
        const Word stored = keep(0, c.u32(list().base + 368));
        const Word current = keep(3, c.u32(cell));
        c.put32(list().base + 368, current);
        c.set(0, std::countl_zero(current - stored));
        // The comparison is consumed after re-reading the live scope.
        return true;
    }

    bool results() {
        const auto a = list();
        const Word raw = keep(3, c.u8(a.scope()));
        c.set(24, c.r(0) >> 5);
        const Int kind = keep(0, std::int8_t(raw));
        c.compare(0, kind, 2);
        if (kind == 2) return true;
        c.compare(0, kind, 3);
        if (kind == 3) return true;
        if (!read(a.capacity(), 4, 0x102f1df4, 0xa0c, 6) ||
            !read(a.count(), 4, 0x102f1e6c, 0xa0f, 7)) return false;
        dropResults(a, 0x102f1ee0);
        const Int capacity = keep(0, c.i32(a.capacity()));
        c.compare(0, capacity, 0);
        if (capacity <= 0) return true;
        c.put32(a.results(), invoke<0x10775130>(0x102f1efc, {Word(capacity) * Result::size}));
        if (!present(keep(0, c.u32(a.results())))) {
            alert(0xa20, 0x102f1f24, 0x1c8, 0x80, 31, 29);
            c.set({{0, 0}, {3, Word(-1)}});
            c.put8(running(), 0);
            invoke<0x1076f7d0>(0x102f1f64);
        }
        const Int count = keep(5, c.i32(a.count()));
        c.compare(0, count, 0);
        if (count <= 0) return true;
        const Word rows = keep(3, c.u32(a.results()));
        const Word n = invoke<0x10775fe0>(0x102f1f80, {rows, Result::size, Word(count), file()});
        const Word expected = keep(0, c.u32(a.count()));
        c.compare_logical(0, expected, n);
        return n == expected || error(0xa27, 0x102f1fac, 9);
    }
    template<bool second> bool nation() {
        constexpr Word shift = second ? 0x118 : 0;
        constexpr Word index = second ? 13 : 11;
        if (!read(at(56), 4, 0x102f2074 + shift, second ? 0xa40 : 0xa30, index)) return false;
        const Word size = keep(4, c.u32(at(56)));
        c.set(3, -1);
        // Out-of-range lengths leave the stream where it is.
        if (present(size)) {
            c.compare_logical(0, size, 26);
            if (size <= 26) {
                if (!read(at(0x2e8), size, 0x102f2100 + shift, second ? 0xa46 : 0xa36, index + 1)) return false;
                invoke<0x102f2d80>(0x102f216c + shift, {at(0x2e8)});
            }
        }
        invoke<second ? 0x10318be0 : 0x103189c0>(0x102f2178 + shift, {list().base + 512, c.r(3)});
        return true;
    }
    void assignClub() {
        const Int id = keep(0, c.i32(at(60)));
        c.compare(0, id, -1);
        const auto forget = [&] { c.put32(list().club(), keep(0, -1)); };
        if (id < -1) return forget();
        if (id >= 0) {
            const Word clubs = load(3, -0x7be8);
            const Word offset = keep(0, Word(id) * 584);
            const Word cell = load(5, -0x7b1c);
            const Word base = keep(4, c.u32(clubs));
            if (flag(invoke<0x10310f70>(0x102f23c4, {c.u32(cell), base + offset}))) return forget();
        }
        if (flag(c.r(24))) c.put32(list().club(), keep(0, c.u32(at(60))));
        else forget();
    }

    void history() {
        assignClub();
        const Int id = keep(0, c.i32(list().club()));
        c.compare(0, id, -1);
        const Word previous = keep(3, c.u32(list().history()));
        if (id < 0) {
            if (present(previous)) dropBook(list(), 0x102f244c);
            return;
        }
        if (present(previous)) invoke<0x102fe360>(0x102f2414, {previous, 1});
        const Word book = keep(25, invoke<0x10773520>(0x102f241c, {Book::bytes}));
        record(book);
        // Failure inside the quiet reader does not cancel the load.
        if (book) invoke<0x102fe280>(0x102f2430, {book, file(), 1});
        c.put32(list().history(), book);
    }

    bool readSearch() {
        const auto a = list();
        if (!header() || !results() || !read(a.base + 512, 156, 0x102f1ffc, 0xa2d, 10) ||
            !nation<false>() || !nation<true>() || !read(a.base + 668, 16, 0x102f22a4, 0xa52, 15))
            return false;
        const Word count = invoke<0x10775fe0>(0x102f231c, {at(60), 4, 1, file()});
        c.compare_logical(0, count, 1);
        if (count != 1) {
            stop(running(), quiet(), 0xa58, 0x102f2344, 0xc8, 0x40);
            close(0x102f2384);
            return false;
        }
        history();
        close(0x102f245c);
        label(c.r(26), a, 0x102f2474);
        c.set(3, -1);
        const bool same = flag(c.r(24));
        c.put8(a.region(), -1);
        c.put32(a.competition(), -1);
        if (persistent(a)) invoke<0x102efcb0>(same ? 0x102f24d4 : 0x102f24ac, {a.base, !same});
        ready(a);
        return true;
    }
};

inline void loadFile(State& s, Port* port) {
    FileReader f(s, 0x102f1aa0, port);
    auto& c = f.c;
    f.save<24>();
    f.record(f.keep(26, c.r(4)));
    f.load(27, -0x7bac);
    f.load(29, -0x7ba8);
    c.set(28, c.r(3));
    f.load(31, -0x5078);
    c.set(25, c.r(5));
    c.set(30, 0);
    f.push(0x490);
    f.finish<24>(0x490, f.readSearch());
}
} // namespace cm::aot::player_search
