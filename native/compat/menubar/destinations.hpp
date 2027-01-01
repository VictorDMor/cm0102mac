#pragma once
#include "navigation.hpp"

namespace cm::aot::menubar {
struct Destinations : Navigation {
    using Navigation::Navigation;
    bool find() {
        for (Word category = 1; category <= 6; ++category) {
            if (!is(0x3f3 + category)) continue;
            const Word item = value(id(), c.r(3), 13);
            const Word back = 0x102a78fc + 136 * (category - 1);
            if (category == 4 || category == 5) {
                const Word region = invoke<0x10192250>(back);
                invoke<0x10103600>(back + 20, {category, region, item, 0});
            } else {
                const Word nation = invoke<0x101922e0>(back);
                invoke<0x10103600>(back + 20, {category, item, nation, 0});
            }
            return true;
        }
        return false;
    }
    bool switchManager() {
        const Word person = value(id(), c.r(3), 13);
        c.put16(at(82), invoke<0x10355d30>(0x102a7cfc, {1}));
        c.put16(at(80), invoke<0x10355d30>(0x102a7d08, {0}));
        if (flag(invoke<0x1073fd60>(0x102a7d18, {directory(), person})) ||
            flag(invoke<0x1073fdf0>(0x102a7d2c, {directory(), person}))) {
            invoke<0x1073fe80>(0x102a7d44, {directory(), person, 0});
            if (present(keep(0, c.u32(person + 36))) || present(keep(0, c.u32(person + 32))))
                invoke<0x1001dae0>(0x102a7d74, {person, 0, 0, 0, 0});
            else invoke<0x102ce710>(0x102a7d84, {person, 0});
        }
        invoke<0x1073fc20>(0x102a7d90, {directory(), person});
        invoke<0x10740070>(0x102a7d98, {directory()});
        const Word slot = keep(3, c.i16(active()));
        c.set({{5, Word(-1)}, {0, 0}, {4, 0}, {3, slot * 704}});
        c.set(3, directory() + c.r(3));
        c.put32(c.r(3) + 40, -1);
        c.put8(current() + 245, 0);
        if (!flag(invoke<0x10147e70>(0x102a7dc0, {manager()}))) return false;
        staffQuestion(true);
        return true;
    }
    void consume(Int command) {
        c.set(3, directory() + 0x260000);
        const Word field = directory() + 0x25819e;
        c.set(0, c.i16(field));
        c.set(3, field);
        if (equal(c.r(0), command)) c.put16(field, keep(0, 0));
    }
    bool saveAs() {
        if (!fresh(0x3fe, 4) || !equal(keep(0, c.i16(directory() + c.r(4))), 0) ||
            flag(invoke<0x103557e0>(0x102a7ed4)) || modal(0x102a7ee4)) return false;
        consume(0x3fe);
        const Word config = keep(17, c.u32(options()));
        c.set({{3, 0}, {16, config + 268}});
        c.set(15, std::int16_t(invoke<0x10355d30>(0x102a7f14)));
        c.set(14, std::int16_t(invoke<0x10355d30>(0x102a7f20, {1})));
        c.set(13, format(0x102a7f30, at(0x20c), 0x580));
        format(0x102a7f40, at(0x2d4), 0x3d2);
        put(56, c.r(15));
        c.set({{4, 7}, {11, 0}, {0, 1}});
        put(60, 7);
        c.set(4, c.r(13));
        load(9, -0x63c4);
        c.set(8, c.r(16));
        put(64, 0);
        c.set({{10, c.r(14)}, {6, config + 12}, {7, pool() + 0x590}});
        put(68, 0);
        c.set(5, 1);
        put(72, 0);
        put(76, 1);
        invoke<0x100edf20>(0x102a7f84);
        return true;
    }
    void confirmExit(bool exit) {
        const Word base = exit ? 0x102a8338 : 0x102a8264;
        c.set(15, std::int16_t(invoke<0x10355d30>(base, {0})));
        c.set(14, std::int16_t(invoke<0x10355d30>(base + 12, {1})));
        c.set(13, format(base + 28, at(exit ? 124 : 324), 0x5d5));
        const Word face = invoke<0x10355cf0>(base + 36);
        invoke<0x100f05a0>(base + 64, {face, c.r(13), text(), 1, c.r(14), c.r(15), exit ? 11u : 61u});
    }
    Word navigate() {
        if (auto result = personalLinks()) return *result;
        if (is(0x414)) invoke<0x102d02b0>(0x102a77e8, {value(id(), c.r(3), 3), 0});
        else if (is(0x3f3)) invoke<0x10074550>(0x102a7838);
        else if (is(0x40c)) invoke<0x10074d00>(0x102a7888);
        else if (find()) return -4;
        else if (is(0x3fa)) {
            const Word region = value(id(), c.r(3), 0);
            invoke<0x10106530>(0x102a7c30, {Word(std::int8_t(region))});
        } else if (is(0x429)) invoke<0x101451d0>(0x102a7c84, {1});
        else if (is(0x3fd) && switchManager()) return -4;
        else if (saveAs()) return -4;
        else if (fresh(0x3fb, 5, 4)) {
            c.set(3, directory() + c.r(5));
            if (!present(keep(0, c.u32(c.r(3) + 4)))) invoke<0x10339920>(0x102a7ff0);
            else {
                load(4, -0x63d4);
                c.set(3, directory());
                load(5, -0x63d8);
                c.set(6, 0);
                invoke<0x1073f860>(0x102a800c);
                return -11;
            }
        } else if (is(0x3fc)) invoke<0x10338a90>(0x102a805c);
        else if (is(0x421)) invoke<0x102aa430>(0x102a80ac);
        else if (is(0x431)) invoke<0x10335330>(0x102a80fc);
        else if (is(0x42a)) invoke<0x1033fc60>(0x102a814c);
        else if (is(0x42b)) {
            consume(0x42b);
            invoke<0x105e9a40>(0x102a81b4);
        } else if (is(0x42c)) invoke<0x1062c300>(0x102a8204);
        else if (is(0x42f)) {
            format(0x102a825c, text(), 0x7f0);
            confirmExit(false);
        } else if (is(0x402, 3) && !modal(0x102a82f8)) {
            if (!local()) format(0x102a8320, text(), 0x803);
            else format(0x102a8330, text(), 0x81b);
            confirmExit(true);
        } else return 0;
        return -4;
    }
};
} // namespace cm::aot::menubar
