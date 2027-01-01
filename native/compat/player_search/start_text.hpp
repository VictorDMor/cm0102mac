#pragma once
#include "news_text.hpp"

namespace cm::aot::player_search {
struct StartText : NewsText {
    using NewsText::NewsText;
    Word cursor() const { return at(56); }
    Word identity() const { return at(180); }
    Word place() const { return at(204); }
    Word author() const { return at(404); }
    Word output() const { return c.r(28); }
    Word buffer() const { return c.r(30); }
    Word text(Word offset) const { return c.r(27) + offset; }
    bool fail(Word line, Word split, Word path, Word ext) {
        alert(line, split, path, ext, 27, 26);
        reject(c.r(19));
        return false;
    }
    void read() {
        const Word article = c.r(20);
        c.set(22, std::int8_t(begin(article, cursor(), 0x102f777c)));
        invoke<0x1030e2a0>(0x102f7790, {article, cursor(), identity()});
        const Word nation = field(article, cursor(), 0x102f77a4);
        const Word region = field(article, cursor(), 0x102f77bc, [&] { c.set(17, nation); });
        const Word cup = field(article, cursor(), 0x102f77d4, [&] { c.set(16, std::int8_t(region)); });
        const Word local = field(article, cursor(), 0x102f77ec, [&] { c.set(18, cup); });
        c.set(20, std::int8_t(local));
        invoke<0x1074c570>(0x102f77f8, {output()});
    }
    void location(Word label, Word back, Word cell, Word type, bool full) {
        Word gender = 100;
        if (cell) {
            const Word table = keep(0, c.u32(cell));
            c.set({{3, buffer()}, {4, text(label)}, {7, full ? author() : place()}, {5, table + c.r(16)}});
            if (full) c.set(8, place());
            gender = keep(5, std::int8_t(c.u8(c.r(5) + type)));
        }
        if (full) phrase(back, {buffer(), text(label), gender, gender, author(), place()});
        else phrase(back, {buffer(), text(label), gender, gender, place()});
    }
    bool show(bool full) {
        const Links links{output(), buffer(), c.r(25), identity(), c.r(22), author(), place(), 16};
        if (full) name(identity(), author(), 0x102f7820);
        if (validId(c.r(17))) {
            const Word offset = keep(16, c.r(17) * 296);
            const Word table = keep(0, c.u32(c.r(24)));
            invoke<0x10168a00>(full ? 0x102f7844 : 0x102f7d50, {table + offset, place(), 200, 1});
            location(full ? 0xde : 0x2a1, full ? 0x102f786c : 0x102f7d74, c.r(24), 277, full);
            append(links, full ? 0x102f7878 : 0x102f7d80, full, c.r(31));
        } else if (validId(c.r(16))) {
            invoke<0x10167590>(full ? 0x102f7978 : 0x102f7e60, {c.r(16), place(), 200, 1});
            location(full ? 0x148 : 0x2c7, full ? 0x102f7994 : 0x102f7e78, 0, 0, full);
            append(links, full ? 0x102f79a0 : 0x102f7e84, full, c.r(31));
        } else if (validId(c.r(18))) {
            const Word offset = keep(16, c.r(18) * 108);
            const Word table = keep(0, c.u32(c.r(23)));
            invoke<0x1077dbf0>(full ? 0x102f7aa4 : 0x102f7f68, {place(), table + offset + 26});
            location(full ? 0x1b2 : 0x2ed, full ? 0x102f7acc : 0x102f7f8c, c.r(23), 106, full);
            append(links, full ? 0x102f7ad8 : 0x102f7f98, full, c.r(31));
        } else if (flag(c.r(20))) {
            if (full) {
                phrase(0x102f7bd0, {place(), text(0x21c)});
                phrase(0x102f7be4, {buffer(), text(0x235), author(), place()});
                append(links, 0x102f7bf0, true, c.r(31));
            } else {
                phrase(0x102f8070, {buffer(), text(0x313)});
                invoke<0x1074b830>(0x102f807c, {output(), buffer()});
            }
        } else if (full) return fail(0x1314, 0x102f7cec, 116, 68);
        else return fail(0x1375, 0x102f8098, 84, 60);
        return true;
    }
    bool run() {
        save<16>();
        load(30, -0x7bb8);
        c.set(20, c.r(3));
        load(31, -0x7b1c);
        c.set(21, c.r(4));
        load(23, -0x7bbc);
        c.set(28, c.r(5));
        load(24, -0x7b98);
        load(25, -0x7be0);
        load(19, -0x7bac);
        load(26, -0x7ba8);
        load(27, -0x5078);
        push(0x2a0);
        invoke<0x10715880>(0x102f76f8, {keep(29, identity() + 16)});
        if (!present(c.r(20)) || !present(output())) return fail(0x127b, 0x102f7720, 148, 76);
        read();
        return show(flag(c.r(21)));
    }
};

inline void formatStart(State& s, Port* port) {
    StartText f(s, 0x102f76b0, port);
    const bool ok = f.run();
    f.finish<16>(0x2a0, ok);
}
} // namespace cm::aot::player_search
