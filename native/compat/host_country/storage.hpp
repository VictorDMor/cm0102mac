#pragma once
#include "records.hpp"

namespace cm::aot::host_country {
struct Archive {
    Call call;
    Cpu& c;
    Calendar list;
    Word pool, file = 0;

    Archive(State& s, Dispatch* services)
        : call(s, services), c(call.c), list{c, c.r(3)}, pool(c.toc(-0x4738)) {}
    bool open(bool load) {
        c.set({{3, pool + 0x5b}, {4, pool + 0x64}, {30, c.toc(-0x7ba8)}, {31, pool}});
        call.invoke(0x10746280, load ? 0x1049e21c : 0x1049e404);
        c.set(4, pool + (load ? 0x74 : 0x77));
        file = call.invoke(0x10739de0, load ? 0x1049e224 : 0x1049e40c);
        c.set(load ? 28 : 29, file);
        c.compare(0, Int(file), 0);
        return file != 0;
    }
    Word transfer(bool load, bool header, Word back) {
        c.set({{3, header ? list.base + 4 : list.rows()}, {4, header ? 2u : Calendar::stride},
               {5, header ? 1u : Word(list.size())}, {6, file}});
        return call.invoke(load ? 0x10775fe0 : 0x10776360, back);
    }
    Word close(Word back) {
        c.set(3, file);
        return call.invoke(0x107766f0, back);
    }
};

inline void read(State& s, Dispatch* services) {
    Archive ar(s, services);
    auto& [call, c, list, pool, file] = ar;
    Frame frame(c, 0x1049e1f0, 0xd0, {.first_gpr = 27});
    c.set({{27, list.base}, {29, c.toc(-0x7bac)}});
    if (!ar.open(true)) return call.finish(frame, 0);
    const auto count = ar.transfer(true, true, 0x1049e248);
    c.compare(0, Int(count), 1);
    if (count != 1) {
        call.error(0x1049e264, 0x448, 0x90, 0x48);
        ar.close(0x1049e2a8);
        return call.finish(frame, 0);
    }
    c.set(3, Word(list.size()) * Calendar::stride);
    c.put32(list.base, call.invoke(0x10775130, 0x1049e2bc));
    c.set(3, list.rows());
    c.compare_logical(0, c.r(3), 0);
    if (!c.r(3)) {
        call.error(0x1049e2e0, 0x452, 0x70, 0x40);
        ar.close(0x1049e324);
        return call.finish(frame, 0);
    }
    const auto received = ar.transfer(true, false, 0x1049e33c);
    c.compare(0, Int(received), list.size());
    if (Int(received) != list.size()) {
        call.error(0x1049e35c, 0x45c, 0x50, 0x38);
        ar.close(0x1049e3a0);
        c.set(3, list.rows());
        call.invoke(0x10775170, 0x1049e3a8);
        return call.finish(frame, 0);
    }
    ar.close(0x1049e3b8);
    call.finish(frame, 1);
}

inline void write(State& s, Dispatch* services) {
    Archive ar(s, services);
    auto& c = ar.c;
    Frame frame(c, 0x1049e3d0, 0x70, {.first_gpr = 28});
    c.set(28, ar.list.base);
    if (!ar.open(false)) {
        ar.call.error(0x1049e428, 0x475, 0x40, 0x38);
        return ar.call.finish(frame, c.toc(-0x7bac));
    }
    // The original ignores both write counts. Even a short header is
    // followed by the whole array and the return value comes from close.
    ar.transfer(false, true, 0x1049e480);
    ar.transfer(false, false, 0x1049e494);
    ar.call.finish(frame, ar.close(0x1049e49c));
}

inline void destroy(State& s, Dispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    const Word manager = c.r(3), flags = c.r(4);
    Frame frame(c, 0x1049bc00, 0x40, {.first_gpr = 30});
    c.set({{30, manager}, {31, flags}});
    c.compare(0, Int(manager), 0);
    if (manager) {
        const auto rows = c.u32(manager);
        c.set(3, rows);
        c.compare_logical(0, rows, 0);
        if (rows) call.invoke(0x10775170, 0x1049bc30);
        c.compare(0, std::int16_t(flags), 0);
        if (std::int16_t(flags) > 0) {
            c.set(3, manager);
            call.invoke(0x107735a0, 0x1049bc40);
        }
    }
    call.finish(frame, manager);
}

// Build the Pascal resource name in the original two interleaved halves.
// The system lookup can prompt for a retry before the calendar is loaded.
inline void construct(State& s, Dispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    const Word manager = c.r(3), pool = c.toc(-0x4738);
    const Word odd = c.toc(-0x4730), even = c.toc(-0x4734);
    Frame frame(c, 0x1049ba30, 0x380, {.first_gpr = 25});
    const auto sp = c.sp();
    c.set({{26, manager}, {27, 0}, {28, c.toc(-0x7ba8)}, {29, pool}, {30, even}, {31, odd}});
    for (;;) {
        for (Word i = 0; i < 4; ++i) {
            c.set(10 - i, c.u32(odd + 4 * i));
            c.put32(sp + 0x70 + 4 * i, c.r(10 - i));
        }
        c.put8(sp + 0x80, c.u8(odd + 16));
        for (Word i = 0; i < 4; ++i) c.put32(sp + 0x40 + 4 * i, c.u32(even + 4 * i));
        Word n = 0;
        while (const auto byte = c.u8(sp + 0x71 + n)) {
            c.put8(sp + 0xcd + 2 * n, byte);
            c.put8(sp + 0xce + 2 * n, c.u8(sp + 0x41 + n));
            ++n;
        }
        c.set(25, sp + 0x41 + n);
        c.set({{3, 0}, {4, 0}, {5, sp + 0xcc}, {6, sp + 0x84}, {7, c.u8(sp + 0x70)}});
        c.put8(sp + 0xcc, c.r(7) + c.u8(sp + 0x40));
        c.compare(0, 0, 0);
        const auto error = std::int16_t(call.invoke(0x1077fee0, 0x1049bafc));
        c.set(2, c.u32(sp + 0x14));
        c.compare(0, error == 0, 0);
        if (!error) break;
        c.set({{3, sp + 0x294}, {4, pool}});
        call.invoke(0x10727890, 0x1049bb20);
        c.set({{3, sp + 0x1cc}, {4, pool + 10}});
        call.invoke(0x10727890, 0x1049bb2c);
        c.set({{3, sp + 0x294}, {4, sp + 0x1cc}, {5, 1}});
        call.invoke(0x10769b60, 0x1049bb3c);
    }
    c.set({{3, manager}, {27, 1}});
    const auto loaded = call.invoke(0x1049e1f0, 0x1049bb4c);
    c.compare(0, Int(loaded), 0);
    if (!loaded) {
        constexpr Word count = 57;
        c.put16(manager + 4, count);
        c.set(3, count * Calendar::stride);
        c.put32(manager, call.invoke(0x10775130, 0x1049bb6c));
        const auto rows = c.u32(manager);
        c.compare_logical(0, rows, 0);
        if (!rows) {
            call.error(0x1049bb90, 0x50, 0x50, 0x38);
            c.set(4, c.toc(-0x7bac));
        } else {
            c.set(3, manager);
            call.invoke(0x1049bc60, 0x1049bbe0);
            c.set(3, manager);
            call.invoke(0x1049d7c0, 0x1049bbe8);
        }
    }
    call.finish(frame, manager);
}
} // namespace cm::aot::host_country
