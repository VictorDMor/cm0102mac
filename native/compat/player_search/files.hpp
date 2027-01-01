#pragma once
#include "archive.hpp"
#include "results.hpp"

namespace cm::aot::player_search {
// Standalone search files carry a header, optional results, filters,
// two nation names and an optional club observation book. They also
// use a file type checked separately from the versioned header.
struct File : Storage {
    using Storage::Storage;
    static constexpr Word type = 0xf1fffff1;
    Word file() const { return c.r(30); }
    bool persistent(Assignment a) {
        const Int scope = keep(0, c.i8(a.scope()));
        c.compare(0, scope, 2);
        if (scope == 2) return false;
        c.compare(0, scope, 3);
        return scope != 3;
    }
    void ready(Assignment a) {
        c.set({{5, 1}, {3, 1}});
        c.put8(a.base + 684, 1);
        const Word raw = keep(0, c.u8(a.password()));
        const Word value = keep(4, std::int8_t(raw));
        c.put8(a.base + 685, keep(0, value != 0));
        c.put8(a.base + 686, 1);
    }
    void stop(Word running, Word quiet, Word line, Word split, Word name, Word ext) {
        if (!flag(quiet)) {
            alert(line, split, name, ext, 31, 29);
            c.put8(running, keep(0, 0));
        }
    }
    void close(Word back) { invoke<0x107766f0>(back, {file()}); }
    void label(Word path, Assignment a, Word back) {
        invoke<0x10739890>(back, {path, 0, 0, a.base + 14, 0});
    }
};

struct FileWriter : File {
    using File::File;
    Assignment list() const { return {c.r(24)}; }
    void error(Word line, Word split, Word index) {
        stop(c.r(28), c.r(26), line, split, 0x274 - index * 32, 0xac - index * 8);
    }
    bool write(Word data, Word size, Word back, Word line, Word index) {
        const Word result = invoke<0x10776360>(back, {data, size, 1, file()});
        c.compare_logical(0, result, 1);
        if (result == 1) return true;
        error(line, back + 40, index);
        return false;
    }
    bool results() {
        if (!persistent(list())) return true;
        if (!write(list().capacity(), 4, 0x102f26d4, 0xad7, 3) ||
            !write(list().count(), 4, 0x102f274c, 0xada, 4)) return false;
        const Int count = keep(5, c.i32(list().count()));
        c.compare(0, count, 0);
        if (count <= 0) return true;
        const Word rows = keep(3, c.u32(list().results()));
        const Word n = invoke<0x10776360>(0x102f27cc, {rows, Result::size, Word(count), file()});
        const Word expected = keep(0, c.u32(list().count()));
        c.compare_logical(0, expected, n);
        if (n == expected) return true;
        error(0xae1, 0x102f27f8, 5);
        return false;
    }
    bool nation(bool second) {
        const Word field = list().base + (second ? 544 : 536);
        const Word id = keep(0, c.u32(field));
        c.compare(0, Int(id), -1);
        const Word size = c.sp() + 56;
        const Word shift = second ? 0x1a0 : 0;
        const Word index = second ? 10 : 7;
        if (id == Word(-1)) {
            c.set({{0, 0}, {6, file()}});
            c.put32(size, 0);
            return write(size, 4, 0x102f29e8 + shift, second ? 0xb01 : 0xaf4, index + 2);
        }
        const Word offset = keep(23, id * 296);
        const Word people = keep(0, c.u32(c.r(27)));
        const Word n = invoke<0x1077dbd0>(0x102f28cc + shift, {people + offset + 225});
        c.set({{0, n + 1}, {6, file()}});
        c.put32(size, n + 1);
        if (!write(size, 4, 0x102f28e8 + shift, second ? 0xafb : 0xaee, index)) return false;
        const Word table = keep(0, c.u32(c.r(27)));
        c.set(3, offset + 225);
        const Word bytes = keep(4, c.u32(size));
        return write(table + offset + 225, bytes, 0x102f2968 + shift, second ? 0xafc : 0xaef, index + 1);
    }
    bool writeSearch(Word path) {
        if (!path) {
            error(0xaca, 0x102f2584, 0);
            return false;
        }
        const Word handle = keep(30, invoke<0x10739de0>(0x102f25cc, {path, c.r(31) + 219}));
        record(handle);
        if (!handle) {
            error(0xace, 0x102f25f4, 1);
            return false;
        }
        const auto a = list();
        if (!write(a.base + 8, Header::bytes, 0x102f2644, 0xad1, 2) || !results() ||
            !write(a.base + 512, 156, 0x102f2848, 0xae6, 6) || !nation(false) || !nation(true) ||
            !write(a.base + 668, 16, 0x102f2c00, 0xb05, 13) || !write(a.club(), 4, 0x102f2c78, 0xb08, 14))
            return false;
        const Int club = keep(0, c.i32(a.club()));
        c.compare(0, club, -1);
        // The original requests a quiet history write and ignores
        // its result, even if the stream accepted only a partial book.
        if (club >= 0) invoke<0x102fe470>(0x102f2cf8, {c.u32(a.history()), handle, 1});
        invoke<0x107465a0>(0x102f2d08, {handle, type});
        close(0x102f2d10);
        label(path, a, 0x102f2d28);
        ready(a);
        return true;
    }
};

inline void saveFile(State& s, Port* port) {
    FileWriter f(s, 0x102f2530, port);
    auto& c = f.c;
    f.save<23>();
    const Word path = f.keep(25, c.r(4));
    f.record(path);
    f.load(27, -0x7b98);
    f.load(28, -0x7bac);
    c.set(24, c.r(3));
    f.load(29, -0x7ba8);
    c.set(26, c.r(5));
    f.load(31, -0x5078);
    c.set(30, 0);
    f.push(0x2c0);
    const bool ok = f.writeSearch(path);
    if (!ok && f.present(f.file())) f.close(0x102f2d64);
    f.finish<23>(0x2c0, ok);
}
} // namespace cm::aot::player_search
