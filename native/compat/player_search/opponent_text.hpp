#pragma once
#include "phrases.hpp"

namespace cm::aot::player_search {
struct OpponentText : Phrases {
    using Phrases::Phrases;
    static constexpr Word frame = 0x19f0;
    Word us() const { return c.r(30); }
    Word them() const { return c.r(31); }
    Word traits() const { return c.r(28); }
    Word pool(Word offset) const { return c.r(29) + offset; }
    Word intro() const { return at(0x14c8); }
    Word comparison() const { return at(0xfe4); }
    Word advice() const { return at(0x61c); }
    Word title(Word club, unsigned reg) {
        return keep(reg, std::int8_t(keep(reg, c.u8(club + 571))));
    }

    bool enter() {
        save<18>();
        const Word dest = keep(21, c.r(3));
        record(dest);
        load(18, -0x7ba8);
        load(29, -0x5078);
        c.set({{30, c.r(4)}, {31, c.r(5)}, {20, c.r(6)}, {28, c.r(7)}, {22, c.r(8)}, {27, c.r(9)},
               {26, c.r(10)}, {23, 0}, {25, 0}, {19, 0}});
        push(frame);
        c.set(24, c.u32(at(frame + 56)));
        if (!dest) {
            alert(0x2483, 0x102ffd64, 72, 64, 29, 18);
            const Word running = load(3, -0x7bac);
            c.put8(running, keep(0, 0));
            return false;
        }
        if (!present(us()) || !present(them()) || !present(c.r(27))) {
            invoke<0x1077b720>(0x102ffdc8, {dest, pool(0x5814)});
            return false;
        }
        if (!present(c.r(26))) {
            invoke<0x1077b720>(0x102ffddc, {dest, pool(0x5814)});
            return false;
        }
        c.put8(c.r(24), keep(0, 0));
        return true;
    }
    void style(Word data) {
        const Int code = keep(0, c.i8(data + 67));
        static constexpr Word labels[] = {0x58d1, 0x58df, 0x58e5, 0x58eb, 0x58f1, 0x58f7, 0x58fd, 0x5907, 0x590d};
        for (Int i = 1; i <= 9; ++i) {
            c.compare(0, code, i);
            if (code == i) return phrase(0x102ffe28 + 24 * (i - 1), {at(224), pool(labels[i - 1])});
        }
        phrase(0x102ffef8, {at(224), pool(0x58e5)});
    }
    void tendency(Word label, Word back) {
        phrase(back, {at(0xb00), pool(label), pool(0x4d0a)});
        c.set(19, 1);
    }
    void tendencies(Word coach) {
        const Word data = keep(3, c.u32(coach + 28));
        const Word first = keep(4, c.u8(data + 46));
        auto a = [&] { return Int(keep(0, std::int8_t(first))); };
        auto b = [&] { return Int(keep(0, c.i8(data + 51))); };
        auto high = [&](Int value) { return !below(value, 15); };
        auto low = [&](Int value) {
            c.compare(0, value, 5);
            return value <= 5;
        };
        if (high(a()) && high(b())) return tendency(0x5913, 0x102fff2c);
        if (high(a()) && low(b())) return tendency(0x593d, 0x102fff60);
        if (low(a()) && high(b())) return tendency(0x5972, 0x102fff94);
        if (low(a()) && low(b())) return tendency(0x59a5, 0x102fffc8);
        if (high(a())) return tendency(0x5913, 0x102fffec);
        if (low(std::int8_t(first))) return tendency(0x59da, 0x1030000c);
        const Int second = b();
        if (high(second)) return tendency(0x5a03, 0x10300034);
        if (low(second)) tendency(0x5a29, 0x10300054);
    }

    void coach() {
        Word person = keep(18, c.u32(them() + 144));
        if (!present(person)) person = keep(18, c.u32(them() + 148));
        if (present(person) && present(keep(3, c.u32(person + 28)))) {
            style(c.r(3));
            tendencies(person);
        } else phrase(0x10300068, {intro(), pool(0x5a50)});
        if (!present(person)) return club(them(), intro(), 0x5b90, 0x10300108);
        invoke<0x100caeb0>(0x10300084, {person, at(104), 120, 1});
        if (flag(c.r(19))) {
            const Word code = title(them(), 6);
            c.set({{0, at(224)}, {3, intro()}, {4, pool(0x5a58)}});
            c.put32(at(56), c.r(0));
            phrase(0x103000bc, {intro(), pool(0x5a58), 100, code, code, at(104), them() + 545, at(0xb00)});
        } else {
            const Word code = title(them(), 6);
            phrase(0x103000e8, {intro(), pool(0x5b03), 100, code, code, at(104), them() + 545, at(224)});
        }
    }
    void club(Word team, Word buffer, Word label, Word back) {
        const Word code = title(team, 5);
        phrase(back, {buffer, pool(label), code, code, team + 545});
    }

    bool attribute(Word index) { return flag(c.u8(traits() + index)); }
    bool weak() { return below(keep(0, c.i8(traits() + 12)), -3); }
    int ranking() {
        const Int opponent = keep(3, c.i16(them() + 492));
        const Int own = keep(0, c.i16(us() + 492));
        c.compare(0, opponent, own);
        return opponent - own;
    }
    void analysis(Word label, Word back) {
        club(them(), comparison(), label, back);
        c.set(23, 1);
    }
    bool outlook(Word stop) {
        const Word level = keep(0, std::int8_t(c.r(20)));
        c.compare_logical(0, level, 6);
        if (level > 6) return true;
        const Word table = load(3, -0x5094);
        const Word target = keep(3, c.u32(table + keep(0, level * 4)));
        count(target);
        // A caller can redirect a slot to another case. Dispatch the
        // actual destination, preserving the original link and frame.
        switch (target) {
        case 0x10300128:
            if (weak()) analysis(0x5bdd, 0x10300154);
            else analysis(0x5c50, 0x10300174);
            break;
        case 0x1030017c:
            if (attribute(11) && ranking() < 0) analysis(0x5c94, 0x103001b4);
            else if (weak()) analysis(0x5cef, 0x103001e4);
            else analysis(0x5d68, 0x10300204);
            break;
        case 0x1030020c:
            if (attribute(11) && ranking() < 0) analysis(0x5daa, 0x10300244);
            else if (weak()) analysis(0x5dec, 0x10300274);
            else analysis(0x5e65, 0x10300294);
            break;
        case 0x1030029c:
            if (attribute(11)) analysis(0x5ea1, 0x103002c4);
            else analysis(0x5ee6, 0x103002e4);
            break;
        case 0x103002ec:
            if (weak()) analysis(0x5f27, 0x10300318);
            else if (!attribute(11) && ranking() > 0) analysis(0x5fb3, 0x10300354);
            else analysis(0x5fff, 0x10300374);
            break;
        case 0x1030037c:
            if (!attribute(11) && ranking() > 0) analysis(0x6041, 0x103003b4);
            else analysis(0x608f, 0x103003d4);
            break;
        case 0x103003dc: analysis(0x60d1, 0x103003f8); break;
        default: resume(target, stop); return false;
        }
        return true;
    }

    void conclude() {
        const Word output = c.r(21);
        if (flag(c.r(23)) && flag(c.r(25)))
            invoke<0x1077b720>(0x10301260, {output, pool(0x8097), intro(), comparison(), advice()});
        else if (flag(c.r(23)))
            invoke<0x1077b720>(0x10301280, {output, pool(0x4bde), intro(), comparison()});
        else if (flag(c.r(25)))
            invoke<0x1077b720>(0x103012a0, {output, pool(0x4bde), intro(), advice()});
        else invoke<0x1077b720>(0x103012b4, {output, pool(0x4be5), intro()});
    }
};
} // namespace cm::aot::player_search
