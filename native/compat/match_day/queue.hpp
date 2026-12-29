#pragma once
#include "day.hpp"

namespace cm::aot::match_day {
// The first ordering key is a guest word. Subtraction wraps, including
// when an invalid fixture identifier sorts next to a positive one.
inline void compareFixtures(State& s, Port* port) {
    DayCall f(s, 0x101ce280, port);
    auto& c = f.c;
    const Word left = c.r(3), right = c.r(4);
    f.save<32>();
    f.push(0x40);
    auto difference = [&](Word offset, auto read) {
        c.set(5, read(right + offset));
        const Word diff = read(left + offset) - c.r(5);
        f.record(diff);
        return diff;
    };
    Word result = difference(4, [&](Word p) { return c.u32(p); });
    if (!result) result = difference(0x46, [&](Word p) { return Word(c.i8(p)); });
    for (Word offset : {0x36, 0x38, 0x34})
        if (!result) result = difference(offset, [&](Word p) { return Word(c.i16(p)); });
    if (!result)
        result = f.call(0x107465f0, 0x101ce324, {c.u32(left + 0x20) + 0x221, c.u32(right + 0x20) + 0x221, 1, 0});
    f.restore<32>(0x40, result);
}

inline void containsClub(State& s, Port* port) {
    DayCall f(s, 0x101cd250, port);
    auto& c = f.c;
    const Queue queue{c.r(3)};
    const Word club = c.r(4);
    f.save<32>();
    const auto pool = f.saved(31, -0x52f0), message = f.saved(30, -0x7ba8);
    f.push(0x70);
    if (!club) {
        f.alert(pool, message, 0x64f, 0x40, 0x38, 0x101cd288);
        c.set(4, c.toc(-0x7bac));
        c.put8(c.r(4), 0);
    } else {
        for (Word i = 0;; ++i) {
            c.set({{8, i}, {7, i * Queue::stride}});
            const auto count = c.i32(queue.count());
            if (f.signedValue(i, count) >= count) break;
            const Word entry = f.bind(6, c.u32(queue.fixtures()) + i * Queue::stride);
            if (byte(c.r(5)) && !c.u32(entry + 0x5c)) continue;
            if (f.equal(c.u32(entry + 0x20), club) || f.equal(c.u32(entry + 0x24), club)) return f.restore<30>(0x70, 1);
        }
    }
    f.restore<30>(0x70, 0);
}

// Prefer the latest available pair of scores. Only the home score
// controls availability, including when the requested club is away.
inline void isWinner(State& s, Port* port) {
    DayCall f(s, 0x101d1420, port);
    auto& c = f.c;
    const Word match = c.r(3), club = c.r(4);
    f.save<32>();
    const auto pool = f.saved(31, -0x52f0), message = f.saved(30, -0x7ba8), flag = f.saved(29, -0x7bac);
    f.push(0xa0);
    Word result = 0;
    if (!match || !club) {
        f.alert(pool, message, 0xcde, 0x68, 0x40, 0x101d1468);
        c.put8(flag, 0);
    } else {
        const bool home = c.u32(match + 0x1c) == club;
        if (!home && c.u32(match + 0x20) != club) {
            f.alert(pool, message, 0xcec, 0x48, 0x38, 0x101d14e8);
            c.put8(flag, 0);
        } else {
            for (Word offset : {0x49, 0x47, 0x43}) {
                const auto goals = c.i8(match + offset);
                c.set(home ? 4 : 5, Word(goals));
                if (f.signedValue(Word(goals), -1) <= -1) continue;
                const auto other = c.i8(match + offset + 1);
                if (!home) c.set(4, Word(other));
                result = home ? goals > other : other > goals;
                break;
            }
        }
    }
    f.restore<29>(0xa0, result);
}
} // namespace cm::aot::match_day

namespace cm::aot::match_day {
inline void releaseQueue(State& s, Port* port) {
    DayCall f(s, 0x101cb780, port);
    auto& c = f.c;
    f.save<26>();
    const Word queue = f.bind(29, c.r(3));
    f.record(queue);
    const Word events = f.constant(31, -0x7b20), list = f.constant(28, -0x6428);
    const Word dispose = f.bind(30, c.r(4));
    f.push(0x50);
    if (queue) {
        if (auto head = f.bind(3, c.u32(list))) {
            f.call(0x10738c20, 0x101cb7b4, {head, 1});
            c.put32(list, 0);
        }
        auto release = [&](Word offset, Word site) {
            f.call(0x10775170, site, {c.u32(queue + offset)});
            for (Word i : {0, 4, 8}) c.put32(queue + offset + i, 0);
        };
        for (Word offset : {4, 0x10}) {
            if (!f.bind(3, c.u32(queue + offset))) continue;
            f.call(0x10775170, offset == 4 ? 0x101cb7cc : 0x101cb7ec);
            for (Word i : {0, 4, 8}) c.put32(queue + offset + i, 0);
        }
        if (c.u32(queue + 0x1c)) {
            for (Word i = 0;; ++i) {
                const Word offset = i * Queue::stride;
                c.set({{27, i}, {28, offset}});
                if (Int(i) >= c.i32(queue + 0x24)) break;
                const Word entry = f.bind(26, c.u32(queue + 0x1c) + offset);
                if (Word game = f.bind(3, c.u32(entry + 0x58))) {
                    f.call(0x101d3e50, 0x101cb834, {game, 1});
                    c.put32(entry + 0x58, 0);
                    f.call(0x10430550, 0x101cb848, {c.u32(events), entry + 4});
                }
                for (Word field : {0x5c, 0x60}) {
                    if (!f.bind(3, c.u32(entry + field))) continue;
                    f.call(0x107735a0, field == 0x5c ? 0x101cb858 : 0x101cb870);
                    c.put32(entry + field, 0);
                }
            }
            release(0x1c, 0x101cb894);
        }
        f.record(half(dispose));
        if (Int(half(dispose)) > 0) f.call(0x107735a0, 0x101cb8b4, {queue});
    }
    f.finish<26>(0x50, queue);
}

inline void prepareScreen(State& s, Port* port) {
    DayCall f(s, 0x101cb8d0, port);
    auto& c = f.c;
    f.save<26>();
    const Word busy = f.constant(31, -0x73ec), queue = f.bind(26, c.r(3));
    Word human = f.bind(27, 0);
    f.push(0x50);
    f.record(Word(c.i8(queue + 0x2e)));
    if (c.cr(0) & 2) return f.finish<26>(0x50, 0);
    Word preferred = f.bind(29, 0);
    for (Word i = 0;; ++i) {
        const Word offset = i * 32;
        c.set({{28, i}, {30, offset}});
        if (Int(i) >= c.i32(queue + 0x18)) break;
        f.call(0x10778300, 0x101cb924, {c.u32(queue + 0x10) + offset + 14, 0, 16});
        const Word group = c.u32(queue + 0x10) + offset;
        if (c.u8(group + 13)) {
            if (!preferred || !c.u8(preferred + 13)) preferred = f.bind(29, group);
            human = f.bind(27, 1);
        } else if (c.u8(group + 12) && !preferred)
            preferred = f.bind(29, group);
    }
    c.put8(busy, 1);
    f.call(0x1028ad60, 0x101cb998, {0, preferred});
    f.call(0x1073c730, 0x101cb9a0, {c.toc(-0x7bb0)});
    c.put8(busy, 0);
    f.finish<26>(0x50, human);
}

inline void viewerIndex(State& s, Port* port) {
    DayCall f(s, 0x101ce350, port);
    auto& c = f.c;
    f.save<32>();
    const auto pool = f.saved(31, -0x52f0), message = f.saved(30, -0x7ba8);
    f.push(0x70);
    const auto mode = std::int16_t(c.r(3));
    unsigned base = 0;
    switch (mode) {
    case 495:
        base = 0;
        break;
    case 990:
        base = 2;
        break;
    case 0:
        base = 4;
        break;
    case 1155:
        base = 6;
        break;
    case 1320:
        base = 8;
        break;
    case 1:
        base = 10;
        break;
    default:
        f.alert(pool, message, 0x904, 0x40, 0x38, 0x101ce470);
        c.set(4, c.toc(-0x7bac));
        c.put8(c.r(4), 0);
        return f.restore<30>(0x70, ~Word{});
    }
    c.compare(0, mode, mode);
    f.restore<30>(0x70, base + (byte(c.r(4)) == 1));
}

inline void classifyFixtures(State& s, Port* port) {
    DayCall f(s, 0x101cc810, port);
    auto& c = f.c;
    f.save<18>();
    const Word managers = f.constant(29, -0x7a54), queue = f.bind(19, c.r(3));
    const Word competitions = f.constant(28, -0x7b5c), count = f.constant(30, -0x7be4), base = f.constant(31, -0x7be0);
    f.push(0x70);
    f.call(0x10149bd0, 0x101cc838, {c.u32(managers)});
    for (Word n : {0x2c, 0x2d, 0x2e}) c.put8(queue + n, 0);
    for (Word i = 0;; ++i) {
        c.set({{25, i * 24}, {23, i}});
        auto total = c.i32(queue + 12);
        if (f.signedValue(i, total) >= total) break;
        const Word section = f.bind(21, c.u32(queue + 4) + i * 24);
        c.put8(section + 20, 0);
        for (Word j = c.u32(section + 4);; ++j) {
            c.set({{22, j}, {26, j * 32}});
            if (Int(j) > c.i32(section + 8)) break;
            const Word group = f.bind(20, c.u32(queue + 16) + j * 32);
            c.put8(group + 12, 0);
            c.put8(group + 13, 0);
            const Word id = c.u32(group);
            if (Int(id) >= 0) {
                const Word competition = f.bind(27, c.u32(c.u32(competitions) + 4 * id));
                for (Word k = 0; k < 16; ++k) {
                    c.set(24, k);
                    const Word index = c.u32(count) + k - 16;
                    const Word manager = f.bind(18, c.u32(base) + index * 0x70);
                    auto follows = [&](Word slot, Word site) {
                        const Word team = f.bind(4, c.u32(manager + slot));
                        return team && byte(f.call(0x10451570, site, {competition, team}));
                    };
                    if (follows(0x24, 0x101cc8c8) || follows(0x20, 0x101cc8e4)) {
                        c.put8(group + 12, 1);
                        c.put8(queue + 0x2e, 1);
                    }
                }
            }
            for (Word k = c.u32(group + 4);; ++k) {
                c.set({{24, k}, {27, k * Queue::stride}});
                if (Int(k) > c.i32(group + 8)) break;
                const Word row = f.bind(18, c.u32(queue + 0x1c) + k * Queue::stride);
                c.put8(row + 0x54, 0);
                auto human = [&](Word slot, Word site) {
                    return byte(f.call(0x1014c2e0, site,
                                       {c.u32(row + slot), 0, c.u8(row + (slot == 0x20 ? 0x44 : 0x45)), 0, 0}));
                };
                if (human(0x20, 0x101cc938) || human(0x24, 0x101cc958) ||
                    byte(f.call(0x10149690, 0x101cc96c, {c.u32(managers), row + 4}))) {
                    c.put8(row + 0x54, 1);
                    if (!c.u8(section + 20)) c.put8(queue + 0x2c, c.u8(queue + 0x2c) + 1);
                    if (!c.u8(group + 13)) c.put8(queue + 0x2d, c.u8(queue + 0x2d) + 1);
                    c.put8(section + 20, 1);
                    c.put8(group + 13, 1);
                } else if (!byte(f.call(0x101cdda0, 0x101cc9cc, {row + 4})))
                    continue;
                c.put8(group + 12, 1);
                c.put8(queue + 0x2e, 1);
            }
        }
    }
    f.finish<18>(0x70, 1);
}
} // namespace cm::aot::match_day
