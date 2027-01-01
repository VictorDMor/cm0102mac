#pragma once
#include "news_text.hpp"

namespace cm::aot::player_search {
struct ReportData : NewsText {
    using NewsText::NewsText;
    Word item() const { return c.r(14); }
    Word output() const { return c.r(15); }
    Word pool(Word label) const { return c.r(28) + label; }
    Word cursor() const { return at(96); }
    Word scout() const { return at(164); }
    Word player() const { return at(140); }
    Word game() const { return at(188); }
    Word playerName() const { return at(0x4c8); }
    Word playerShort() const { return at(0x1a8); }
    Word author() const { return at(0x720); }
    Word authorShort() const { return at(0x658); }
    Word position() const { return at(0x590); }
    Word sentence() const { return at(0x9dc); }
    Word place() const { return at(0x270); }
    Word buffer() { return load(3, -0x7bb8); }
    Word employees() { return load(3, -0x7be0); }
    bool equal(Word a, Word b) {
        c.compare(0, Int(a), Int(b));
        return a == b;
    }

    bool enter() {
        save<13>();
        load(27, -0x7be8);
        c.set(14, c.r(3));
        load(13, -0x7ba8);
        c.set(15, c.r(5));
        load(28, -0x5078);
        push(0x1200);
        c.put8(at(0x121f), c.r(4));
        invoke<0x10715880>(0x102f95b0, {scout() + 16});
        invoke<0x10715880>(0x102f95b8, {player() + 16});
        invoke<0x10715880>(0x102f95c0, {game()});
        if (present(item()) && present(output())) return true;
        alert(0x15ec, 0x102f95e8, 108, 100, 28, 13);
        reject(load(4, -0x7bac));
        return false;
    }
    void read() {
        c.set(26, std::int8_t(begin(item(), cursor(), 0x102f9648)));
        invoke<0x1030e2a0>(0x102f965c, {item(), cursor(), scout()});
        field(item(), cursor(), 0x102f9670);
        field(item(), cursor(), 0x102f9688, [&] { c.set(25, std::int8_t(c.r(3))); });
        c.set(21, std::int16_t(c.r(3)));
        invoke<0x1030e2a0>(0x102f969c, {item(), cursor(), player()});
        field(item(), cursor(), 0x102f96b0);
        // Employer, current and potential ratings, three destination
        // selectors, local flag and the three news flags.
        constexpr unsigned fields[] = {29, 24, 23, 30, 22, 31, 13, 20, 19, 18};
        for (Word i = 0; i < std::size(fields); ++i) {
            const unsigned reg = fields[i];
            field(item(), cursor(), 0x102f96c8 + i * 24, [&] {
                const Word value = c.r(3);
                c.set(reg, reg >= 29 ? value : Word(std::int8_t(value)));
            });
        }
        field(item(), cursor(), 0x102f97bc, [&] { c.put8(at(0x11ae), keep(0, std::int8_t(c.r(3)))); });
        field(item(), cursor(), 0x102f97d8, [&] { c.put8(at(0x11af), keep(0, std::int8_t(c.r(3)))); });
        field(item(), cursor(), 0x102f97f4, [&] { c.put16(at(0x11ac), keep(0, std::int16_t(c.r(3)))); });
        const bool match = flag(c.r(20));
        c.set(16, std::int16_t(c.r(3)));
        if (match) invoke<0x1030dee0>(0x102f9810, {item(), cursor(), game()});
        const Word code = field(item(), cursor(), 0x102f9824);
        constexpr Word standard = 0x420e9;
        c.set(5, 0x40000);
        const Word index = keep(4, c.u8(cursor()));
        c.set({{6, standard}, {5, standard - code}, {0, index + 1}, {3, code - standard}});
        c.put8(cursor(), index + 1);
        c.set({{0, code != standard}, {3, item()}, {17, code != standard}});
        const Word value = keep(0, invoke<0x102cb570>(0x102f9854));
        c.set({{3, output()}, {14, value}});
        invoke<0x1074c570>(0x102f9864);
        name(player(), playerShort(), 0x102f9884, 5);
        name(player(), playerName(), 0x102f98a4);
    }
    bool highlyRated() {
        const Word stars = keep(0, (c.r(24) - 4) & 255);
        c.compare_logical(0, stars, 1);
        return stars <= 1;
    }
    void prepare() {
        name(scout(), author(), 0x102f98d0);
        name(scout(), authorShort(), 0x102f98f0, 5);
        const Word type = invoke<0x100d6300>(0x102f9904, {c.r(21), position(), 200, 1});
        const bool variant = flag(c.r(17));
        c.set(13, type);
        if (variant || !(highlyRated() || equal(c.r(24), 3))) return;
        c.set(13, invoke<0x100d6af0>(0x102f9948,
              {c.u32(player() + 12), c.r(21), c.r(14), position(), 200, type, 1}));
    }

    bool confirmed(Word identity, Word back) {
        const Word id = keep(0, c.u32(identity + 12));
        if (!validId(id)) return false;
        const Word cell = employees();
        c.set(0, id * 112);
        c.set(4, c.u32(identity));
        c.set(7, identity + 16);
        const Word table = keep(3, c.u32(cell));
        c.set(5, c.u32(identity + 4));
        c.set(6, c.u32(identity + 8));
        return flag(invoke<0x100cbde0>(back, {table + id * 112}));
    }
    void personLink(Word identity, Word label, Word back) {
        const Word id = keep(0, c.u32(identity + 12));
        c.set(3, output());
        const Word cell = load(4, -0x7be0);
        c.set(5, 0x7d7);
        const Word offset = keep(0, id * 112);
        const Word base = keep(6, c.u32(cell));
        invoke<0x1074bab0>(back, {output(), label, 0x7d7, base + offset});
    }
    void people() {
        if (confirmed(scout(), 0x102fd16c)) {
            personLink(scout(), author(), 0x102fd198);
            personLink(scout(), authorShort(), 0x102fd1bc);
        }
        if (confirmed(player(), 0x102fd1ec)) {
            personLink(player(), playerName(), 0x102fd218);
            personLink(player(), playerShort(), 0x102fd23c);
        }
    }

    Word resolve(Word identity, unsigned reg) {
        const Word id = keep(0, c.u32(identity + 12));
        const Word cell = employees();
        const Word offset = keep(0, id * 112);
        return keep(reg, keep(3, c.u32(cell)) + offset);
    }
    void insert(Word back) {
        const Word label = load(4, -0x7bb8);
        invoke<0x1074b830>(back, {output(), label});
    }
    void linkPlace(Word back) {
        insert(back);
        if (!confirmed(scout(), back + 48)) return;
        const Word manager = load(3, -0x7b1c);
        c.set({{4, c.r(26)}, {5, 0}});
        const Word owner = keep(13, invoke<0x1030f2a0>(back + 76, {c.u32(manager)}));
        const Word identity = owner + 376;
        const Word current = confirmed(identity, back + 128) ? resolve(identity, 4) : keep(4, 0);
        const Word original = resolve(scout(), 0);
        c.compare_logical(0, current, original);
        if (current == original) invoke<0x1074bab0>(back + 212, {output(), place(), 0x7e4, c.r(26)});
    }
    void location(int slot, Word type, Word offset, Word back) {
        const Word cell = load(3, slot);
        c.set({{4, pool(offset)}, {7, place()}});
        const Word table = keep(0, c.u32(cell));
        const Word dest = buffer();
        const Word entry = keep(5, table + c.r(13));
        const Word code = keep(5, c.i8(entry + type));
        phrase(back, {dest, pool(offset), code, code, place()});
        linkPlace(back + 12);
    }
    void headline() {
        if (flag(c.r(18))) {
            phrase(0x102fd258, {buffer(), pool(0x4d91), playerShort()});
            insert(0x102fd264);
        } else if (validId(c.r(30))) {
            const Word cell = load(3, -0x7b98);
            const Word offset = keep(13, c.r(30) * 296);
            c.set(4, place());
            const Word table = keep(0, c.u32(cell));
            invoke<0x10168a00>(0x102fd290, {table + offset, place(), 200, 1});
            location(-0x7b98, 277, 0x4dbf, 0x102fd2b8);
        } else if (validId(c.r(22))) {
            invoke<0x10167590>(0x102fd3b8, {c.r(22), place(), 200, 1});
            phrase(0x102fd3d0, {buffer(), pool(0x4df3), 100, 100, place()});
            linkPlace(0x102fd3dc);
        } else if (validId(c.r(31))) {
            const Word offset = keep(13, c.r(31) * 108);
            const Word table = keep(0, c.u32(load(3, -0x7bbc)));
            invoke<0x1077dbf0>(0x102fd4d8, {place(), table + offset + 26});
            location(-0x7bbc, 106, 0x4e27, 0x102fd500);
        } else if (flag(c.r(13))) {
            phrase(0x102fd5f8, {buffer(), pool(0x4e5b)});
            insert(0x102fd604);
        } else {
            phrase(0x102fd614, {buffer(), pool(0x4e74)});
            insert(0x102fd620);
        }
    }
};
} // namespace cm::aot::player_search
