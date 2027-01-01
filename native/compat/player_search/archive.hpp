#pragma once
#include "records.hpp"
#include <bit>

namespace cm::aot::player_search {
struct Header {
    Word base;
    static constexpr Word bytes = 364;
    Word password() const { return base + 308; }
};

inline void checkHeader(State& s, Port* port) {
    Setup f(s, 0x102fdd20, port);
    auto& c = f.c;
    f.save<27>();
    const Header header{f.keep(28, c.r(4))};
    const Word path = f.keep(27, c.r(3));
    const Word kind = f.keep(29, c.r(5));
    f.load(30, -0x7ba8);
    const Word pool = f.load(31, -0x5078);
    c.set({{3, header.base}, {4, 0}, {5, Header::bytes}});
    f.push(0x80);
    f.invoke<0x10778300>(0x102fdd54);
    const auto done = [&](Word result) { f.finish<27>(0x80, result); };
    if (!f.present(path)) {
        f.alert(0x1ec3, 0x102fdd74);
        f.reject(f.load(4, -0x7bac));
        return done(0);
    }
    const Word file = f.keep(30, f.invoke<0x10739de0>(0x102fddc4, {path, pool + 156}));
    f.record(file);
    if (!file) return done(0);
    const Word read = f.invoke<0x10775fe0>(0x102fdde8, {header.base, Header::bytes, 1, file});
    c.compare_logical(0, read, 1);
    f.invoke<0x107766f0>(read == 1 ? 0x102fde08 : 0x102fddf8, {file});
    if (read != 1) return done(0);
    const Word marker = f.keep(3, c.u32(header.base));
    const Word revision = f.keep(0, marker - 0x20000);
    c.compare_logical(0, revision, 0x4a9e);
    if (revision != 0x4a9e) return done(0);
    const Word version = f.keep(0, c.u8(header.base + 4));
    c.compare(0, version, 1);
    if (version != 1) return done(0);
    const Word found = f.keep(3, c.i8(header.base + 5));
    const Word difference = Word(std::int8_t(kind)) - found;
    done(f.keep(0, std::countl_zero(difference)) >> 5);
}

template<Word kind> void classifyFile(State& s, Port* port) {
    static_assert(kind >= 1 && kind <= 4);
    constexpr Word entry = 0x102fde60 + (kind - 1) * 144;
    Search f(s, entry, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    c.set({{31, 2}, {5, kind}});
    f.push(0x1b0);
    const Header header{c.sp() + 0x38};
    c.set(4, header.base);
    const auto done = [&](Word status) { f.restore<31>(0x1b0, f.keep(31, status)); };
    if (!f.flag(f.invoke<0x102fdd20>(entry + 32))) return done(2);
    const Word password = f.keep(31, header.password());
    if (!f.present(f.invoke<0x1077dbd0>(entry + 52, {password}))) return done(1);
    const Word cell = f.load(3, -0x7a54);
    c.set(4, 0);
    f.invoke<0x10148eb0>(entry + 76, {c.u32(cell)});
    c.set(4, password);
    const Int compared = f.invoke<0x1077dc90>(entry + 84);
    c.compare(0, compared, 0);
    done(compared ? 5 : 9);
}

enum class Stream { archiveRead, fileRead, archiveWrite, fileWrite };
struct BookTransfer {
    Word entry, line, split, service, back;
    bool read, file;
};
constexpr BookTransfer transfers[] = {
    {0x102fe1b0, 0x1f90, 0x102fe204, 0x10747a80, 0x102fe1e4, true, false},
    {0x102fe280, 0x1fa5, 0x102fe2e4, 0x10775fe0, 0x102fe2bc, true, true},
    {0x102fe3c0, 0x1fc8, 0x102fe40c, 0x10747cc0, 0x102fe3ec, false, false},
    {0x102fe470, 0x1fdd, 0x102fe4cc, 0x10776360, 0x102fe4a4, false, true},
};

template<Stream mode> void transferBook(State& s, Port* port) {
    constexpr BookTransfer route = transfers[unsigned(mode)];
    constexpr bool read = route.read, file = route.file;
    constexpr unsigned first = 30 - file - read;
    Setup f(s, route.entry, port);
    auto& c = f.c;
    const Book book{c.r(3)};
    const Word quiet = c.r(5);
    f.save<32>();
    f.spill(31);
    c.set(6, c.r(4));
    f.load(31, -0x5078);
    f.spill(30);
    c.set(4, Book::bytes);
    f.load(30, -0x7ba8);
    if constexpr (file) {
        f.spill(29);
        c.set(29, quiet);
    }
    c.set(5, 1);
    if constexpr (read) {
        f.spill(first);
        c.set(first, book.base);
    }
    f.push(0x70);
    const Word count = f.invoke<route.service>(route.back);
    if constexpr (file) c.compare_logical(0, count, 1);
    else c.compare(0, Int(count), 1);
    if (count == 1) {
        if constexpr (read) book.attach(f, file ? 0x102fe338 : 0x102fe258);
    } else if (!file || !f.flag(quiet)) {
        f.alert(route.line, route.split);
        const Word running = f.load(file ? 3 : 4, -0x7bac);
        c.set(0, 0);
        if constexpr (!file) c.set(3, read ? book.base : 0);
        c.put8(running, 0);
    }
    // Both readers return their receiver even on a short read.
    f.restore<first>(0x70, read ? book.base : Word(count == 1));
}

inline void nationByCode(State& s, Port* port) {
    Search f(s, 0x102f2d80, port);
    auto& c = f.c;
    f.save<27>();
    const Word nations = f.load(30, -0x7b98);
    const Word name = f.keep(27, c.r(3));
    const Word count = f.load(31, -0x7b04);
    c.set({{28, 0}, {29, 0}});
    f.push(0x50);
    for (Word i = 0; ; ++i) {
        const Int n = f.keep(0, c.u32(count));
        c.compare(0, Int(i), n);
        if (Int(i) >= n) return f.finish<27>(0x50, -1);
        const Word base = f.keep(0, c.u32(nations));
        const Int compared = f.invoke<0x1077dc90>(0x102f2dbc, {name, base + i * 296 + 225});
        c.compare(0, compared, 0);
        if (!compared) return f.finish<27>(0x50, i);
        c.set({{29, (i + 1) * 296}, {28, i + 1}});
    }
}
} // namespace cm::aot::player_search
