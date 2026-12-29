#pragma once
#include "day.hpp"
#include "match_debugging.hpp"

namespace cm::aot::match_day {
struct Viewer : DayCall {
    using DayCall::DayCall;
    void problem(Word line, Word name, Word ext, Word site) {
        alert(c.r(31), c.r(30), line, name, ext, site);
        c.put8(c.r(29), 0);
    }
    void allocate(Word row, Word site, unsigned reg) {
        Word engine = bind(reg, call(0x10773520, site, {0xe0bc}));
        record(engine);
        if (engine) call(0x101d16a0, site + 12);
        c.put32(row + 88, engine);
    }
    bool summary(Word row, Word site, unsigned reg, bool closing = false) {
        Word stats = bind(reg, call(0x10773520, site, {0xdfc}));
        record(stats);
        if (stats) {
            const auto descriptor = closing ? c.toc(-0x7acc) : c.r(27);
            call(0x10773320, site + 32, {stats + 0x120, descriptor, 0, 0x664, 2});
        }
        c.put32(row + 96, stats);
        return !equal(bind(5, c.u32(row + 96)));
    }
    void complete(Word row, Word site, unsigned counter) {
        for (;;) {
            const Word status = c.u8(row + 104);
            if (equal(status, 2) || equal(status, 8)) break;
            c.put8(row + 104, call(0x101d3f60, site, {c.u32(row + 88), ~Word{}}));
            const auto next = c.i8(row + 104);
            if (next == 2 || next == 8) {
                const Word tally = bind(4, c.u32(c.r(counter)));
                c.put32(tally + 40, c.u32(tally + 40) + 1);
            }
        }
    }
    void release(Word row, Word site) {
        call(0x101d3e50, site, {c.u32(row + 88), 1});
        const Word calendar = c.toc(-0x7b20);
        c.put32(row + 88, 0);
        call(0x10430550, site + 24, {c.u32(calendar), row + 4});
    }
    bool start(Word row) {
        if (!row) {
            problem(0x4a9, 0xb8, 0x50, 0x101cca84);
            return false;
        }
        const Word sessions = c.toc(-0x7bb0);
        const Word viewers = bind(25, c.u32(row + 92));
        const Word seat = viewers + c.i16(sessions + 0x2c58) + 24;
        if (!c.u8(seat)) {
            c.put8(seat, 1);
            c.put8(viewers + 73, c.u8(viewers + 73) + 1);
        }
        if (!equal(byte(c.u8(viewers + 73)), byte(c.u8(viewers + 72)))) return false;
        allocate(row, 0x101ccb18, 23);
        if (equal(c.u32(row + 88))) {
            problem(0x4c1, 0x98, 0x48, 0x101ccb4c);
            return false;
        }
        record(byte(call(0x101d1760, 0x101ccba0, {c.u32(row + 88), row + 4, 0, 0, 1})));
        if (c.cr(0) & 2) {
            complete(row, 0x101ccbbc, 26);
            if (!summary(row, 0x101ccc08, 23)) {
                problem(0x4db, 0x78, 0x40, 0x101ccc50);
                return false;
            }
            call(0x1029e9e0, 0x101ccc9c, {c.u32(c.r(28)), c.u32(row + 88)});
            release(row, 0x101ccca8);
            c.put8(viewers + 86, 1);
            return false;
        }
        if (auto mode = c.u32(c.u32(row + 88) + 0x79f4)) c.put8(mode, 3);
        if (!summary(row, 0x101cccf0, 23)) {
            problem(0x502, 0x58, 0x38, 0x101ccd38);
            return false;
        }
        call(0x1029f920, 0x101ccd88, {c.u32(c.r(28)), c.u32(row + 88), c.r(5), 1});
        return true;
    }
    void close(Word sessions, Word current) {
        const Word manager = bind(23, c.u32(bind(3, sessions + c.i16(current) * 704) + 4));
        if (equal(manager)) return;
        const Word screen = call(0x102aa3d0, 0x101cea5c, {manager});
        if (equal(screen)) return;
        const Word row = bind(22, c.u32(screen + 236));
        if (equal(row)) return;
        c.set(21, 1);
        for (Word i = 0; i < 16; ++i) {
            c.set(20, i);
            const Word count = c.u32(c.r(26)), first = bind(4, c.u32(c.r(27)));
            const Word other = bind(19, first + (count + i - 16) * 112);
            if (!c.u8(other + 107) || other == manager) continue;
            if (c.u32(call(0x102aa3d0, 0x101ceaac, {other}) + 236) != row) continue;
            const auto index = bind(21, c.i16(current));
            if (equal(half(call(0x1073ffe0, 0x101ceac8, {sessions, other})), index)) return;
            c.set(21, 0);
        }
        c.set(20, 16);
        const Word viewers = bind(3, c.u32(row + 92));
        if (equal(viewers)) return;
        for (Word i = 0; i < 4; ++i) {
            const Word seat = bind(4, viewers + c.i16(current)) + 8 + 16 * i;
            if (c.u8(seat)) {
                c.put8(seat, 0);
                const Word value = bind(4, c.u8(viewers + 72 + i));
                c.put8(viewers + 72 + i, value - 1);
            }
        }
        record(byte(c.r(21)));
        if (!c.r(21)) return;
        if (equal(c.u32(row + 88))) {
            allocate(row, 0x101cebb0, 19);
            if (equal(c.u32(row + 88))) {
                problem(0xa3c, 0x68, 0x40, 0x101cebe4);
                return;
            }
            call(0x101d1760, 0x101cec34, {c.u32(row + 88), row + 4, 0, 0, 0});
        }
        complete(row, 0x101cec48, 25);
        if (!equal(c.u8(row + 104), 8)) {
            if (!summary(row, 0x101cecb4, 19, true)) {
                problem(0xa59, 0x48, 0x38, 0x101cecfc);
                return;
            }
            call(0x1029e9e0, 0x101ced48, {cell(-0x7b4c), c.u32(row + 88)});
        }
        release(row, 0x101ced54);
    }
};
inline void openViewer(State& s, Port* port) {
    reset_match_debugging();
    Viewer f(s, 0x101cca40, port);
    f.save<23>();
    const auto row = f.bind(24, f.c.r(4));
    f.constant(26, -0x7420);
    f.constant(27, -0x7acc);
    f.constant(28, -0x7b4c);
    f.constant(29, -0x7bac);
    f.constant(30, -0x7ba8);
    f.constant(31, -0x52f0);
    f.push(0x100);
    f.finish<23>(0x100, f.start(row));
}
inline void closeViewer(State& s, Port* port) {
    Viewer f(s, 0x101cea10, port);
    f.save<19>();
    const auto sessions = f.constant(28, -0x7bb0);
    f.constant(25, -0x7420);
    f.constant(26, -0x7be4);
    const auto current = f.bind(24, sessions + 0x2c58);
    f.constant(27, -0x7be0);
    f.constant(29, -0x7bac);
    f.constant(30, -0x7ba8);
    f.constant(31, -0x52f0);
    f.push(0xc0);
    f.close(sessions, current);
    f.finish<19>(0xc0, f.c.r(3));
}
} // namespace cm::aot::match_day
