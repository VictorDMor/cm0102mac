#pragma once
#include "management.hpp"

namespace cm::aot::stadium {
inline void update(State& s, Dispatch* port) {
    Call call(s, port);
    auto& c = call.c;
    Frame frame(c, 0x104af1d0, 0x70, {.first_gpr = 25});
    const Bookings list{c, c.r(3)};
    const Word today = c.r(4), grounds = c.toc(-0x7548), england = c.toc(-0x7a10), nations = c.toc(-0x7b98);
    const auto englandRecord = [&] { return c.u32(nations) + c.u32(england) * 0x128; };
    const auto saved = c.r(2) - 0x374c;
    c.set({{26, list.address}, {27, today}, {28, 0}, {29, grounds}, {30, england}, {31, nations}});
    c.compare(0, c.i16(today), 0);
    if (!c.i16(today)) call.invoke(0x104b3320, 0x104af208);

    // Preserve the historical closure and the original fixed reopening.
    c.compare_logical(0, c.u16(today + 2), 2003);
    if (c.u16(today + 2) < 2003) {
        const Word record = englandRecord(), venue = c.u32(record + 0x7c);
        c.set({{4, record}, {3, venue}});
        c.compare_logical(0, venue, 0);
        if (venue) {
            c.set(25, 0);
            c.put32(saved, c.u32(venue));
            c.put32(record + 0x7c, 0);
            c.set(3, englandRecord());
            const auto team = call.invoke(0x100c76c0, 0x104af254);
            c.put32(team + 0x3c, 0);
        }
    }
    c.set({{3, frame.at(0x48)}, {4, 1}, {5, 6}, {6, 2003}, {7, Word(-1)}});
    const Word reopening = call.invoke(0x107156f0, 0x104af270);
    const Word value = c.u32(reopening), extra = c.u32(reopening + 4);
    c.put32(frame.at(0x40), value);
    c.put32(frame.at(0x44), extra);
    const bool same = c.u16(frame.at(0x42)) == c.u16(today + 2) && c.i16(frame.at(0x40)) == c.i16(today);
    c.set({{4, Word(same)}, {5, extra}});
    if (same && c.u32(saved) != Word(-1)) {
        const auto venue = [&] { return c.u32(grounds) + c.u32(saved) * 80; };
        c.set({{5, c.u32(grounds)}, {4, venue()}});
        c.put32(englandRecord() + 0x7c, c.r(4));
        c.set(3, englandRecord());
        const auto home = c.u32(c.r(3) + 0x7c);
        c.set(30, home);
        c.compare(0, Int(c.u32(saved)), -1);
        const auto team = call.invoke(0x100c76c0, 0x104af2f4);
        c.put32(team + 0x3c, home);
        c.set(5, 90000);
        c.put32(venue() + 4, 90000);
        c.put32(venue() + 8, 90000);
        c.put32(saved, -1);
    }

    const Int day = c.i16(today);
    c.set({{3, Word(day < 0)}, {4, Word(day)}});
    c.compare(0, day % 30, 0);
    if (day % 30) return call.finish(frame, c.r(3));
    const Word rows = list.rows();
    c.compare_logical(0, rows, 0);
    if (!rows) return call.finish(frame, 0);
    c.set(3, rows);
    Word expired = 0;
    for (;;) {
        c.set({{7, expired * Bookings::stride}, {8, list.size()}, {9, expired}, {28, expired}});
        if (std::int16_t(expired) >= Int(c.r(8))) break;
        const Word date = rows + expired * Bookings::stride + 4;
        c.set(6, date);
        c.put32(frame.at(0x38), c.u32(today));
        const Word year = c.u16(date + 2), current = c.u16(frame.at(0x3a));
        c.put32(frame.at(0x3c), c.u32(today + 4));
        c.set({{4, year}, {5, current}});
        if (year == current) {
            const auto a = c.i16(frame.at(0x38)), b = c.i16(date);
            c.set({{4, dayScratch(a, b)}, {5, Word(a)}});
            if (a <= b) break;
        } else if (current < year) break;
        ++expired;
    }
    const Int remove = std::int16_t(expired);
    c.compare(0, remove, 0);
    if (!remove) return call.finish(frame, rows);
    c.compare(0, remove, Int(c.r(8)));
    if (remove < Int(c.r(8))) {
        // Preserve the original extra minus one in the source index.
        c.set({{4, rows + (c.r(8) - Word(remove) - 1) * 12}, {5, Word(remove) * 12}});
        call.invoke(0x10739ef0, 0x104af420);
    }
    c.put32(list.address + 4, list.size() - Word(remove));
    c.set({{3, list.rows()}, {4, list.size()}, {5, 12}, {6, c.toc(-0x46e0)}});
    call.invoke(0x10768300, 0x104af444);
    call.finish(frame, c.r(3));
}
} // namespace cm::aot::stadium
