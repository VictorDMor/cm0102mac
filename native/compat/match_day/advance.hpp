#pragma once
#include "viewer.hpp"
#include "match_speed.hpp"

namespace cm::aot::match_day {
struct Background : Viewer {
    using Viewer::Viewer;
    bool run(Word queue, bool finishAll) {
        const auto count = global(-0x3918);
        if (!c.u8(count - 2)) {
            c.put32(count, 0);
            c.put8(count - 2, 1);
        }
        const Word next = c.u32(count) + 1;
        c.put32(count, next);
        if (Int(next) > 100) c.put32(count, 0);
        // Only advance every third or sixth tick at the slower speeds.
        if (!finishAll) {
            const Word settings = c.u32(c.u32(c.r(6)) + 4);
            for (Word divisor : {3, 6}) {
                if (!(settings & (divisor == 3 ? 0x40000 : 0x80000))) continue;
                const Int remainder = Int(bind(5, c.u32(count))) % Int(divisor);
                record(remainder);
                if (remainder > 0) return false;
            }
        }
        const auto index = c.u32(queue + 48);
        if (signedValue(index) < 0) return false;
        const auto row = bind(29, c.u32(queue + 28) + index * 108);
        if (equal(c.u32(row + 88))) return false;
        auto done = [&] {
            const auto state = byte(c.u8(row + 104));
            return signedValue(state, 2) == 2 || signedValue(state, 8) == 8;
        };
        if (!finishAll || !done()) {
            do {
                auto state =
                    call(0x101d3f60, finishAll ? 0x101cd6f8 : 0x101cd744, {c.u32(row + 88), finishAll ? Word(-1) : 1});
                c.put8(row + 104, state);
                if (done()) c.put32(queue + 40, c.u32(queue + 40) + 1);
            } while (finishAll && !done());
        }
        if (!done()) return false;
        if (!summary(row, 0x101cd78c, 28, true)) {
            alert(c.r(31), c.r(30), 0x704, 64, 56, 0x101cd7d4);
            c.put8(constant(4, -0x7bac), 0);
            return false;
        }
        call(0x1029e9e0, 0x101cd828, {cell(-0x7b4c), c.u32(row + 88)});
        release(row, 0x101cd834);
        return true;
    }
};
inline void advanceBackground(State& s, Port* port) {
    Background f(s, 0x101cd5c0, port);
    f.save<32>();
    f.spill(31);
    f.constant(6, -0x7ac8);
    f.saved(30, -0x7ba8);
    f.spill(29);
    f.constant(31, -0x52f0);
    f.spill(28);
    const Word queue = f.bind(28, f.c.r(3));
    f.push(0x70);
    f.restore<28>(0x70, f.run(queue, byte(f.c.r(4))));
}

struct Watched : DayCall {
    using DayCall::DayCall;
    const Word queue = c.r(3), row = c.r(4);
    Word viewers, engine;
    Word display() const { return c.u32(engine + 0x79f4); }
    Word stats() const { return c.u32(row + 96); }
    Word seat() const { return viewers + c.i16(c.r(31)); }
    bool waitForViewer(Word site) {
        record(byte(call(0x101cd5c0, site, {queue, 0})));
        if (!(c.cr(0) & 2)) call(0x101cd350, site + 16, {queue});
        return false;
    }
    bool showEvent(Word site) {
        const Word event = bind(26, call(0x10201ef0, site, {display(), 0}));
        if (!event) return false;
        if (byte(call(0x101ff180, site + 20, {display(), Word(c.i16(event))})) == 2) c.put8(viewers + 85, 1);
        c.put8(viewers, 8);
        c.put32(viewers + 4, event);
        call(0x10778300, site + 68, {viewers + 40, 0, 16});
        c.put8(seat() + 40, 1);
        c.put8(viewers + 74, 1);
        c.put32(viewers + 76, 0);
        c.put32(viewers + 80, call(0x10746a30, site + 100, {seat(), 1}));
        return true;
    }
    void flag(Word mask, Word delay = 0) {
        c.put8(viewers, c.u8(viewers) | mask);
        c.put32(viewers + 76, delay);
    }
    bool refresh() {
        c.put8(viewers, 0);
        if (c.u8(row + 104) == 2 || c.u8(row + 104) == 8) flag(64);
        if (c.u8(row + 104) == 4) flag(32);
        if (c.i8(engine + 0xe03d) > c.u8(stats() + 288)) flag(1);
        if (c.i8(engine + 0xe073) > c.u8(stats() + 1924)) flag(2);
        if (c.u8(viewers + 85)) flag(16);
        if (c.u8(engine + 0x7928)) flag(128);
        if (c.i16(engine + 0x7948) / 11 > c.i16(stats() + 78)) flag(4, (11 - c.i16(stats() + 82)) * 50);
        c.put8(viewers + 84, 1);
        record(byte(c.u8(viewers)));
        if (c.cr(0) & 2) {
            c.set(4, c.i16(engine + 0x7948) < 0);
            return false;
        }
        call(0x10778300, 0x101cd144, {viewers + 40, 0, 16});
        c.put8(seat() + 40, 1);
        c.put8(viewers + 74, 1);
        c.put32(viewers + 80, call(0x10746a30, 0x101cd15c, {seat(), 1}));
        call(0x1029f920, 0x101cd178, {cell(-0x7b4c), engine, stats(), 1});
        const Word previous = c.u32(c.u32(queue + 56) + 96);
        if (!equal(previous)) {
            const Word prior = bind(29, byte(call(0x101ce350, 0x101cd194, {Word(c.i16(previous + 80)), 1})));
            const auto current = bind(5, stats());
            const Word index = byte(call(0x101ce350, 0x101cd1a8, {Word(c.i16(current + 80)), 1}));
            if (signedValue(index, Int(prior)) <= Int(prior)) {
                const auto stamp = bind(4, c.i16(stats() + 78));
                const auto last = c.i16(c.u32(c.u32(queue + 56) + 96) + 78);
                if (signedValue(stamp, last) <= last) return true;
            }
        }
        c.put32(queue + 56, row);
        return true;
    }
    bool run() {
        if (!row) return waitForViewer(0x101ccdd4);
        viewers = bind(30, c.u32(row + 92));
        engine = bind(29, c.u32(row + 88));
        const auto flags = bind(4, c.u8(viewers));
        if (flags && c.u8(viewers + 74) != c.u8(viewers + 72)) {
            record(byte(c.u8(seat() + 40)));
            if (!(c.cr(0) & 2)) return false;
            c.put8(seat() + 40, 1);
            const Word count = bind(3, c.u8(viewers + 74));
            c.put8(viewers + 74, count + 1);
            c.put32(viewers + 80, call(0x10746a30, 0x101cd228));
            return true;
        }
        if (c.u8(viewers + 75) || ((flags & 8) && !byte(call(0x102036f0, 0x101cce38, {display(), viewers + 8}))))
            return waitForViewer(0x101cd1e8);
        const Word now = call(0x10746a30, 0x101cce44);
        const Word screen = bind(4, display()), then = bind(5, c.u32(viewers + 80));
        const Word delay = match_simulation_speed(c.u8(screen + 0x4070)) == 20 ? 0 : c.u32(viewers + 76);
        if (now < then + delay) return waitForViewer(0x101cd1e8);
        if ((c.u8(viewers) & 8) && showEvent(0x101cce88)) return true;
        if (c.u8(viewers + 84)) {
            c.put8(viewers + 85, 0);
            c.put8(row + 104, call(0x101d3f60, 0x101ccf18, {engine, 1}));
            if (c.u8(row + 104) == 2 || c.u8(row + 104) == 8) c.put32(queue + 40, c.u32(queue + 40) + 1);
            if (c.u8(display() + 5) && showEvent(0x101ccf58)) {
                c.put8(viewers + 84, 0);
                return true;
            }
        }
        return refresh();
    }
};
inline void advanceWatched(State& s, Port* port) {
    Watched f(s, 0x101ccdb0, port);
    f.save<26>();
    f.c.set({{28, f.row}, {27, f.queue}});
    f.constant(31, -0x7bb0);
    f.push(0x50);
    f.finish<26>(0x50, f.run());
}
} // namespace cm::aot::match_day
