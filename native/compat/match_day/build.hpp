#pragma once
#include "day.hpp"

namespace cm::aot::match_day {
struct Builder : DayCall {
    Word type = c.r(5), queue = c.r(3), date = c.r(4);
    Word list, periods, comparator, weather, schedule, fixtures, flag, message, pool;
    Builder(State& s, Port* port) : DayCall(s, 0x101cb060, port) {
        save<14>();
        c.set({{31, type}, {29, queue}, {5, 0}, {30, date}});
        list = constant(28, -0x6428);
        periods = constant(20, -0x73f0);
        comparator = constant(21, -0x52f4);
        weather = constant(22, -0x7428);
        schedule = constant(23, -0x7aac);
        fixtures = constant(24, -0x7a60);
        flag = constant(25, -0x7bac);
        message = constant(26, -0x7ba8);
        pool = constant(27, -0x52f0);
        push(0x170);
        c.put8(queue, type);
        for (Word n = 4; n <= 40; n += 4) c.put32(queue + n, 0);
        for (Word n = 44; n <= 46; ++n) c.put8(queue + n, 0);
        c.put32(queue + 48, ~Word{});
        c.put8(queue + 52, 1);
        c.put32(queue + 56, 0);
        c.put32(list, 0);
    }
    bool error(Word line, Word name, Word ext, Word site) {
        alert(pool, message, line, name, ext, site);
        c.put8(flag, 0);
        return false;
    }
    bool reserve(Word array, Word stride, Word site) {
        const Word size = c.u32(array + 8), capacity = c.u32(array + 4);
        c.compare(0, Int(size), Int(capacity));
        c.set(3, capacity);
        if (size != capacity) return true;
        c.put32(array + 4, capacity + 5);
        const Word bytes = c.u32(array + 4) * stride;
        c.put32(array, call(0x107751b0, site, {c.u32(array), bytes}));
        return !equal(c.u32(array));
    }
    void append(Word source, Word period) {
        const auto offset = c.u32(queue + 36) * Queue::stride;
        const Word row = c.u32(queue + 28) + offset;
        c.put32(row, source);
        for (Word p = 0; p < 0x24; p += 4) c.put32(row + 4 + p, c.u32(source + p));
        for (Word p = 0x24; p < 0x3a; p += 2) c.put16(row + 4 + p, c.u16(source + p));
        for (Word p = 0x3a; p < 0x4e; ++p) c.put8(row + 4 + p, c.u8(source + p));
        c.put16(row + 0x52, bind(5, c.u16(source + 0x4e)));
        c.set(4, 0);
        c.put8(row + 0x54, 0);
        for (Word p = 0x58; p <= 0x64; p += 4) c.put32(row + p, 0);
        c.put8(row + 0x68, 0xff);
        if (c.i32(period + 12) == -1) c.put32(period + 12, c.u32(queue + 36));
        c.put32(period + 16, c.u32(queue + 36));
        c.put32(queue + 36, c.u32(queue + 36) + 1);
    }
    bool group(Word period) {
        const Word begin = c.u32(period + 12), end = c.u32(period + 16), rows = bind(7, c.u32(queue + 28));
        call(0x10768300, 0x101cb590, {rows + begin * Queue::stride, end - begin + 1, Queue::stride, comparator});
        Word previous = ~Word{}, current = c.r(17);
        for (Word i = c.u32(period + 12);; ++i) {
            c.set({{14, i}, {16, i * Queue::stride}, {3, previous}});
            if (Int(i) > c.i32(period + 16)) break;
            const Word row = bind(15, c.u32(queue + 28) + i * Queue::stride);
            if (c.u32(row + 4) != previous) {
                if (!reserve(queue + 16, 32, 0x101cb5dc)) return error(0x13d, 0x58, 0x38, 0x101cb604);
                const Word offset = c.u32(queue + 24) * 32;
                const Word base = c.u32(queue + 16);
                current = bind(17, base + offset);
                c.put32(current, c.u32(row + 4));
                c.put32(current + 4, ~Word{});
                c.put32(current + 8, ~Word{});
                c.put8(current + 12, 0);
                c.put8(current + 13, 0);
                call(0x10778300, 0x101cb684, {current + 14, 0, 16, ~Word{}});
                if (c.i32(period + 4) == -1) c.put32(period + 4, c.u32(queue + 24));
                c.put32(period + 8, c.u32(queue + 24));
                c.put32(queue + 24, c.u32(queue + 24) + 1);
                previous = c.u32(row + 4);
            }
            if (c.i32(current + 4) == -1) c.put32(current + 4, i);
            c.put32(current + 8, i);
        }
        return true;
    }
    bool collect(Word index) {
        const auto games = bind(14, call(0x1048d420, 0x101cb190, {c.u32(fixtures), date, type & 255, byte(index)}));
        if (!games || c.i16(games) <= 0) return true;
        Word period = bind(18, 0);
        c.put32(games + 12, c.u32(games + 4));
        while (Word game = bind(15, call(0x10738e00, 0x101cb558, {games}))) {
            const auto score = c.i8(game + 0x43);
            if (score >= 0 || score == -2) continue;
            const Word status = bind(16, call(0x10433da0, 0x101cb1d8, {c.u32(schedule), game}));
            if (status & 1) {
                const Word copy = local(0xd8);
                call(0x10739ef0, 0x101cb1f4, {copy, game, 80});
                c.put8(game + 0x43, 0xfe);
                call(0x10434fd0, 0x101cb20c, {c.u32(schedule), game, status});
                call(0x10489900, 0x101cb218, {c.u32(fixtures), copy});
                call(0x104888f0, 0x101cb228, {c.u32(fixtures), copy, 1});
            } else
                call(0x102d2930, 0x101cb23c, {c.u32(weather), game, game + 46});
            if (!period) {
                if (!reserve(queue + 4, 24, 0x101cb26c)) return error(0xd3, 0x98, 0x48, 0x101cb294);
                const Word offset = c.u32(queue + 12) * 24, base = bind(4, c.u32(queue + 4));
                period = bind(18, base + offset);
                c.put32(period, call(0x10451720, 0x101cb2f0, {byte(index)}));
                for (Word p : {4, 8, 12, 16}) c.put32(period + p, ~Word{});
                c.put8(period + 20, 0);
                c.put32(queue + 12, c.u32(queue + 12) + 1);
            }
            if (!reserve(queue + 28, Queue::stride, 0x101cb344)) return error(0xf1, 0x78, 0x40, 0x101cb36c);
            append(game, period);
        }
        return !period || group(period);
    }
    void build() {
        if (!date || (type & 255) > 2) {
            error(0x90, 0xb8, 0x50, 0x101cb128);
            return;
        }
        call(0x104ab920, 0x101cb174, {cell(-0x7b34)});
        for (Word i = 0;; ++i) {
            c.set(19, i);
            if (Int(i) >= c.i8(periods)) break;
            if (!collect(i)) return;
        }
        for (Word i = 0;; ++i) {
            c.set({{5, i * 32}, {6, i}});
            const auto count = c.i32(queue + 24);
            if (signedValue(i, count) >= count) break;
            const Word group = bind(17, c.u32(queue + 16) + 32 * i);
            for (Word j = c.u32(group + 4);; ++j) {
                c.set({{7, j}, {4, j * Queue::stride}});
                if (Int(j) > c.i32(group + 8)) break;
                c.put32(c.u32(queue + 28) + j * Queue::stride + 100, group);
            }
        }
        const Word active = bind(14, call(0x10773520, 0x101cb74c, {16}));
        if (active) call(0x10738c00, 0x101cb758);
        c.put32(list, active);
        call(0x101cc810, 0x101cb764, {queue});
    }
};
inline void buildQueue(State& s, Port* port) {
    Builder builder(s, port);
    builder.build();
    builder.finish<14>(0x170, builder.queue);
}
} // namespace cm::aot::match_day
