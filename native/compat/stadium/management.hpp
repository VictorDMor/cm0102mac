#pragma once
#include "records.hpp"

namespace cm::aot::stadium {
struct Report {
    Call& call;
    Word source, text, success;

    // Each original assertion has its own two local buffers and call sites.
    void error(Word split, Word line, Word file, Word extension) const {
        auto& c = call.c;
        const Word name = c.sp() + file, suffix = c.sp() + extension;
        c.set({{3, source + 0x4f}, {4, 0}, {5, 0}, {6, name}, {7, suffix}});
        call.invoke(0x10739890, split + 4);
        const auto version = call.invoke(0x10768810, split + 8);
        c.set({{3, text}, {4, source + 0x5b}, {5, version}, {6, name}, {7, suffix}, {8, line}});
        call.invoke(0x1077b720, split + 0x24);
        c.set({{3, source + 0x68}, {4, text}, {5, 0}});
        call.invoke(0x10769b60, split + 0x34);
        if (!success) c.set(3, c.toc(-0x7bac));
        c.put8(success ? success : c.r(3), 0);
    }
};

// Both arrays grow in batches of 30. On failure the old pointer has
// already been overwritten and the original reports the failed allocation.
inline bool ensureSpace(Call& call, const Report& report, Word list, bool index) {
    auto& c = call.c;
    const Word stride = index ? 16 : Bookings::stride;
    const Word rows = c.u32(list);
    c.set(3, rows);
    c.compare_logical(0, rows, 0);
    if (!rows) {
        c.set(3, stride * 30);
        c.put32(list, call.invoke(0x10775130, index ? 0x104b3514 : 0x104b31ac));
        c.compare_logical(0, c.u32(list), 0);
        if (!c.u32(list)) {
            report.error(index ? 0x104b3538 : 0x104b31d0, index ? 0x89c : 0x81b, 0x70, 0x40);
            return false;
        }
        c.put32(list + 8, 30);
    } else {
        const Word count = c.u32(list + 4), capacity = c.u32(list + 8);
        c.set(4, capacity);
        c.compare(0, Int(count), Int(capacity));
        if (count == capacity) {
            c.set(4, (capacity + 30) * stride);
            c.put32(list, call.invoke(0x107751b0, index ? 0x104b35a0 : 0x104b3238));
            c.compare_logical(0, c.u32(list), 0);
            if (!c.u32(list)) {
                report.error(index ? 0x104b35c4 : 0x104b325c, index ? 0x8ac : 0x82b, 0x50, 0x38);
                return false;
            }
            c.put32(list + 8, c.u32(list + 8) + 30);
        }
    }
    return true;
}

inline void reserve(State& s, Dispatch* port) {
    Call call(s, port);
    auto& c = call.c;
    Frame frame(c, 0x104b3110, 0xd0, {.first_gpr = 26});
    const Bookings list{c, c.r(3)};
    const Word ground = c.r(4), date = c.r(5);
    const Report report{call, c.toc(-0x46dc), c.toc(-0x7ba8), c.toc(-0x7bac)};
    c.set({{26, ground}, {27, report.success}, {28, report.text}, {29, report.source}, {30, list.address}, {31, date}});
    c.compare(0, Int(ground), 0);
    if (ground) c.compare_logical(0, date, 0);
    if (!ground || !date) report.error(0x104b3158, 0x810, 0x90, 0x48);
    else if (ensureSpace(call, report, list.address, false)) {
        c.set(6, c.toc(-0x46e0));
        c.put32(list.at(list.size()), c.u32(ground));
        copyDate(c, list.at(list.size()) + 4, date);
        c.put32(list.address + 4, list.size() + 1);
        c.set({{3, list.rows()}, {4, list.size()}, {5, Bookings::stride}});
        call.invoke(0x10768300, 0x104b3308);
    }
    call.finish(frame, c.r(3));
}

inline void rebuild(State& s, Dispatch* port) {
    Call call(s, port);
    auto& c = call.c;
    Frame frame(c, 0x104b3320, 0x100, {.first_gpr = 23});
    const Word manager = c.r(3), index = manager + 12, count = c.toc(-0x7568), registry = c.toc(-0x7424);
    const Report report{call, c.toc(-0x46dc), c.toc(-0x7ba8), c.toc(-0x7bac)};
    c.set({{23, manager}, {24, 0}, {27, count}, {28, registry}, {29, report.success},
           {30, report.text}, {31, report.source}});
    c.set(3, c.u32(index));
    c.compare_logical(0, c.r(3), 0);
    if (c.r(3)) {
        call.invoke(0x10775170, 0x104b335c);
        c.put32(index, 0);
        c.put32(index + 8, 0);
        c.put32(index + 4, 0);
    }
    c.set(3, c.u32(registry));
    c.compare_logical(0, c.r(3), 0);
    Word used = 0;
    if (!c.r(3)) report.error(0x104b338c, 0x858, 0x90, 0x48);
    else {
        const auto append = [&](Int slot, Word back) {
            const Word offset = Word(std::int8_t(used)) * 4;
            c.set({{3, c.u32(registry)}, {4, c.u32(c.toc(slot))}, {5, frame.at(0xb0) + offset},
                   {6, frame.at(0xb4) + offset}});
            if (back != 0x104b33e0) c.set(7, offset);
            used += call.invoke(0x1049d330, back);
            c.set(24, used);
        };
        append(-0x7bc0, 0x104b33e0);
        append(-0x6948, 0x104b3414);
        append(-0x6950, 0x104b3448);
    }
    const Word start = c.u32(c.toc(-0x7548));
    Word ordinal = 0;
    for (;; ++ordinal) {
        c.compare(0, std::int16_t(ordinal), c.i32(count));
        if (std::int16_t(ordinal) >= c.i32(count)) break;
        const Word ground = start + ordinal * 80;
        const Word city = c.u32(ground + 16);
        if (!city) continue;
        const Word nation = c.u32(city + 24);
        c.set(25, nation);
        if (!nation || !c.u32(nation + 0x74)) continue;
        c.set({{26, ground}, {28, ordinal}, {3, ground + 24}, {4, report.source + 0x71}});
        c.compare_logical(0, c.u32(nation + 0x74), 0);
        if (!call.invoke(0x1077dc90, 0x104b3494)) continue;
        if (c.i8(nation + 0x120) && c.i32(ground + 4) < 5000) continue;

        // Even an early match in the host list still reaches insertion.
        // Keep the stopping point: the arguments survive into allocation.
        Word host = 0;
        c.set({{6, 0}, {7, 0}});
        for (; std::int8_t(host) < std::int8_t(used); ++host) {
            c.set(5, c.u32(nation + 0x68));
            if (c.r(5) == c.u32(frame.at(0xb0) + host * 4) && c.i32(ground + 4) < 5000) break;
        }
        const bool stopped = std::int8_t(host) < std::int8_t(used);
        c.set({{4, stopped ? c.u32(ground + 4) : Word(std::int8_t(host))}, {6, host * 4}, {7, host}});
        if (!ensureSpace(call, report, index, true)) return call.finish(frame, c.r(3));
        const auto row = [&] { return c.u32(index) + c.u32(index + 4) * 16; };
        c.put32(row(), c.u32(nation + 0x68));
        c.put32(row() + 4, c.u32(c.u32(nation + 0x74) + 8));
        c.put32(row() + 12, ground);
        c.set(5, ground == c.u32(nation + 0x7c));
        c.put8(row() + 8, c.r(5));
        c.put32(index + 4, c.u32(index + 4) + 1);
    }
    c.set({{3, c.u32(index)}, {4, c.u32(index + 4)}, {5, 16}, {6, c.toc(-0x46e4)},
           {26, start + ordinal * 80}, {28, ordinal}});
    call.invoke(0x10768300, 0x104b36b0);
    c.put8(manager + 24, 1);
    call.finish(frame, c.r(3));
}
} // namespace cm::aot::stadium
