#pragma once
#include "host_country_adapter.hpp"
#include "guest_abi.hpp"
#include "engine/match/hosts.hpp"
#include "semantic_dependency_dispatch.hpp"

namespace cm::aot::host_country {
namespace rule = cm::engine::match::host;
using Word = std::uint32_t;
using Int = std::int32_t;
using Dispatch = SemanticDependencyDispatch;
using guest::Cpu;
using guest::Frame;

struct Calendar {
    Cpu& c;
    Word base;
    static constexpr Word stride = 40;
    Word rows() const { return c.u32(base); }
    Int size() const { return c.i16(base + 4); }
    Word at(Word i) const { return rows() + i * stride; }
};

struct Edition {
    Cpu& c;
    Word row;
    Word competition() const { return c.u32(row); }
    Word year() const { return c.u16(row + 4); }
    Word pair(Word slot) const { return row + 8 + 8 * slot; }
    Int choice() const { return c.i8(row + 32); }
    void select(Int value) const { c.put8(row + 32, value); }
    Word day() const { return c.u16(row + 34); }
    Int cycle() const { return c.i8(row + 36); }
};

struct Call {
    Cpu c;
    Dispatch* services;
    Call(State& s, Dispatch* port) : c(s), services(port) {}
    Word invoke(Word target, Word back) {
        if (services) {
            c.link(back);
            c.s.pc = target;
            services->call(c.s, target, back);
        } else c.call_in_place(target, back);
        return c.r(3);
    }
    void finish(Frame& frame, Word result) {
        c.set(3, result);
        frame.leave();
        c.finish();
    }
    void error(Word site, Word line, Word name, Word extension) {
        const auto pool = c.toc(-0x4738);
        guest::report_assertion(c, {site, pool + 0x37, pool + 0x48, pool + 0x55,
                                    c.sp() + name, c.sp() + extension, line},
                                [&](Word target, Word back) { invoke(target, back); });
    }
};

// The two outputs may alias. The second write reads the slot again, then
// the original counts the IDs actually left in memory (-1 means absent).
inline void hosts(Cpu& c, Edition event, bool selected, Word first, Word second) {
    const auto pair = [&] { return event.pair(selected ? Word(event.choice()) : 0); };
    c.put32(first, c.u32(pair()));
    c.put32(second, c.u32(pair() + 4));
    const auto b = c.u32(second), a = c.u32(first);
    c.set({{3, Word(a != ~0u) + Word(b != ~0u)}, {4, ~b | (b + 1)}, {5, b + 1}, {6, ~b}});
    c.finish();
}

inline void bySeason(State& s, Dispatch*) {
    Cpu c(s);
    const Calendar list{c, c.r(3)};
    const Word competition = c.r(4), year = std::uint16_t(c.r(5));
    Word row = list.rows();
    for (Int i = 0; ; ++i, row += Calendar::stride) {
        c.set({{9, Word(i)}, {10, row}});
        const auto count = list.size();
        c.compare(0, i, count);
        if (i >= count) break;
        const Edition event{c, row};
        if (event.competition() != competition) continue;
        const auto scheduled = event.year();
        c.set(9, scheduled);
        if (!rule::scheduled(scheduled, year)) continue;
        const Int slot = event.choice();
        c.compare(0, slot, -1);
        const auto preview = std::int8_t(c.r(8));
        if (slot == rule::fixed) c.compare(0, slot, rule::fixed);
        else if (slot < rule::bidding) c.compare(0, preview, 0);
        if (!rule::visible(slot, preview != 0)) continue;
        return hosts(c, event, slot >= 0, c.r(6), c.r(7));
    }
    c.set(3, 0);
    c.finish();
}

inline void current(State& s, Dispatch*) {
    Cpu c(s);
    const Calendar list{c, c.r(3)};
    Word row = list.rows();
    for (Int i = 0; ; ++i, row += Calendar::stride) {
        c.set({{7, Word(i)}, {8, row}, {9, Word(i)}});
        const auto count = list.size();
        c.compare(0, i, count);
        if (i >= count) break;
        const Edition event{c, row};
        if (event.competition() != c.r(4)) continue;
        const Int slot = event.choice();
        c.compare(0, slot, -1);
        if (slot <= rule::bidding) c.compare(0, slot, rule::fixed);
        if (!rule::confirmed(slot)) continue;
        return hosts(c, event, slot >= 0, c.r(5), c.r(6));
    }
    c.set(3, 0);
    c.finish();
}

inline void byDate(State& s, Dispatch*) {
    Cpu c(s);
    const Edition a{c, c.r(3)}, b{c, c.r(4)};
    const auto year = a.year(), other = b.year();
    c.set(5, year);
    c.compare_logical(0, year, other);
    if (year == other) {
        c.set(4, b.day());
        c.set(3, a.day() - c.r(4));
    } else c.set(3, year - other);
    c.finish();
}

inline void order(State& s, Dispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    const Calendar list{c, c.r(3)};
    Frame frame(c, 0x1049d7c0, 0x40, {});
    c.set({{3, list.rows()}, {4, Word(list.size())}, {5, Calendar::stride}, {6, c.toc(-0x6164)}});
    call.finish(frame, call.invoke(0x10768300, 0x1049d7e4));
}

inline void alternate(State& s, Dispatch*) {
    Cpu c(s);
    const Calendar list{c, c.r(3)};
    const Word target = c.toc(-0x6970), a = c.toc(-0x7650), b = c.toc(-0x7654);
    c.set({{5, a}, {6, target}, {7, b}});
    Word row = list.rows();
    for (Int i = 0; ; ++i, row += Calendar::stride) {
        c.set({{8, Word(i)}, {9, row}});
        const auto count = list.size();
        c.compare(0, i, count);
        if (i >= count) break;
        const Edition event{c, row};
        c.set(4, event.competition());
        if (c.r(4) == c.u32(target)) {
            const Word key = event.pair(0);
            c.set(4, c.u32(a));
            c.put32(key, c.u32(key) == c.r(4) ? c.u32(b) : c.r(4));
        }
    }
    c.finish();
}
} // namespace cm::aot::host_country
