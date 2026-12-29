#pragma once
#include "stadium_adapter.hpp"
#include "guest_abi.hpp"
#include "engine/match/venue.hpp"
#include "native_fp.hpp"
#include "semantic_dependency_dispatch.hpp"

namespace cm::aot::stadium {
using Word = std::uint32_t;
using Int = std::int32_t;
namespace venue = cm::engine::match::venue;
using Dispatch = SemanticDependencyDispatch;
using guest::Cpu;
using guest::Frame;

struct Call {
    Cpu c;
    Dispatch* services;
    Call(State& s, Dispatch* port) : c(s), services(port) {}

    // Production resolves named owners in place. The differential checker
    // observes the same arguments, including the return address and TOC.
    Word invoke(Word target, Word back) {
        if (services) {
            c.link(back);
            c.s.pc = target;
            services->call(c.s, target, back);
        } else c.call_in_place(target, back);
        return c.r(3);
    }
    Word imported(Word target, Word back) {
        const auto result = invoke(target, back);
        c.set(2, c.u32(c.sp() + 0x14));
        return result;
    }
    void finish(Frame& frame, Word result) {
        c.set(3, result);
        frame.leave();
        c.finish();
    }
};

struct Bookings {
    const Cpu& c;
    Word address;
    static constexpr Word stride = 12;
    Word rows() const { return c.u32(address); }
    Word size() const { return c.u32(address + 4); }
    Word capacity() const { return c.u32(address + 8); }
    Word at(Word index) const { return rows() + stride * index; }
};

inline void copyDate(Cpu& c, Word dst, Word src) {
    c.put16(dst + 2, c.u16(src + 2));
    c.put16(dst, c.u16(src));
    c.put8(dst + 4, c.u8(src + 4));
}

// The signed day comparison leaves the shifted XOR
// in the caller's scratch argument. Compare the actual days directly.
inline Word dayScratch(Int a, Int b) { return Word((b ^ a) >> 1); }

inline void compareGrounds(Cpu c, Word key) {
    const Word a = c.r(3), b = c.r(4);
    if (key < 12) {
        const auto other = c.u32(b + key);
        const auto difference = c.u32(a + key) - other;
        c.set(5, other);
        c.compare(0, Int(difference), 0);
        if (difference) {
            c.set(3, difference);
            return c.finish();
        }
    }
    const auto first = c.u32(a + 12);
    c.compare_logical(0, first, 0);
    Word result = 0;
    if (first) {
        const auto second = c.u32(b + 12);
        c.set(4, second);
        c.compare_logical(0, second, 0);
        if (second) result = c.u32(second + 4) - c.u32(first + 4);
    }
    c.set(3, result);
    c.finish();
}
inline void byNation(State& s, Dispatch*) { compareGrounds(Cpu{s}, 0); }
inline void byRegion(State& s, Dispatch*) { compareGrounds(Cpu{s}, 4); }
inline void byCapacity(State& s, Dispatch*) { compareGrounds(Cpu{s}, 12); }

inline void byDate(State& s, Dispatch*) {
    Cpu c(s);
    const Word a = c.r(3), b = c.r(4), sp = c.sp();
    const Word date = c.u32(b + 4), tail = c.u32(b + 8);
    c.put32(sp - 8, date);
    const auto year = c.u16(a + 6), other = c.u16(sp - 6);
    c.put32(sp - 24, date);
    c.put32(sp - 20, tail);
    c.put32(sp - 4, tail);
    c.set({{5, date}, {6, other}, {7, year}});
    bool earlier = other > year;
    if (year == other) {
        const Int right = c.i16(sp - 8), left = c.i16(a + 4);
        c.set({{6, Word(right)}, {5, dayScratch(right, left)}});
        earlier = right > left;
    }
    c.compare(0, earlier, 0);
    if (earlier) {
        c.set(3, -1);
        return c.finish();
    }
    c.put32(sp - 16, c.u32(sp - 24));
    c.set(5, c.u16(sp - 14));
    c.put32(sp - 12, c.u32(sp - 20));
    bool later = other < year;
    if (other == year) {
        const Int right = c.i16(sp - 16), left = c.i16(a + 4);
        c.set({{6, Word(left)}, {5, dayScratch(left, right)}});
        later = left > right;
    }
    c.compare(0, later, 0);
    if (later) c.set(3, 1);
    else {
        c.set(4, c.u32(b));
        c.set(3, c.u32(a) - c.r(4));
    }
    c.finish();
}

inline void destroy(State& s, Dispatch* port) {
    Call call(s, port);
    auto& c = call.c;
    Frame frame(c, 0x104af160, 0x40, {.first_gpr = 30});
    const Word manager = c.r(3), mode = c.r(4);
    c.set({{30, manager}, {31, mode}});
    c.compare(0, Int(manager), 0);
    if (manager) {
        for (Word offset : {0u, 12u}) {
            const Word storage = c.u32(manager + offset);
            c.set(3, storage);
            c.compare_logical(0, storage, 0);
            if (storage) call.invoke(0x10775170, offset ? 0x104af1a0 : 0x104af190);
        }
        c.compare(0, std::int16_t(mode), 0);
        if (std::int16_t(mode) > 0) {
            c.set(3, manager);
            call.invoke(0x107735a0, 0x104af1b0);
        }
    }
    call.finish(frame, manager);
}

// This score uses the original coordinate scale, independently of the
// kilometre-based supporter travel rule used for attendance.
inline void distance(State& s, Dispatch* port) {
    Call call(s, port);
    auto& c = call.c;
    Frame frame(c, 0x104b3000, 0x40, {});
    const Word a = c.r(3), b = c.r(4);
    const double y = std::abs(c.f64(a + 8) - c.f64(b + 8));
    const double x = std::abs(c.f64(a) - c.f64(b));
    c.set_f(1, std::fma(x, x, y * y));
    call.imported(0x10780fd8, 0x104b3038);
    const double units = c.f64(c.toc(-0x46f0) + 0x150);
    c.put64(frame.at(0x38), native_fp::Arithmetic{c}.fctiwz(0, c.f(1) / units));
    call.finish(frame, c.u32(frame.at(0x3c)));
}

inline void available(State& s, Dispatch* port) {
    Call call(s, port);
    auto& c = call.c;
    Frame frame(c, 0x104b3070, 0x60, {.first_gpr = 29});
    const Bookings list{c, c.r(3)};
    const Word ground = c.r(4), date = c.r(5);
    c.set({{29, list.address}, {30, ground}, {31, date}, {3, frame.at(0x3c)}});
    call.invoke(0x10715880, 0x104b30a0);
    const Word rows = list.rows();
    c.set(4, rows);
    c.compare_logical(0, rows, 0);
    if (!rows) return call.finish(frame, 1);
    c.set({{3, frame.at(0x38)}, {7, c.toc(-0x46e0)}, {6, Bookings::stride}});
    c.put32(frame.at(0x38), c.u32(ground));
    copyDate(c, frame.at(0x3c), date);
    c.set(5, list.size());
    call.finish(frame, !call.invoke(0x10775600, 0x104b30e8));
}
} // namespace cm::aot::stadium
