#pragma once
#include "calendar.hpp"

namespace cm::aot::stadium {
// Both streams write capacity before length. In memory the 16-byte
// index rows end with pointers. The file holds ground IDs or -1.
struct Archive {
    Call call;
    Cpu& c;
    Word manager, grounds;
    Report report;
    Word file = 0;
    bool reading;

    Archive(State& s, Dispatch* port, bool load)
        : call(s, port), c(call.c), manager(c.r(3)), grounds(c.toc(-0x7548)),
          report{call, c.toc(-0x46dc), c.toc(-0x7ba8), c.toc(-0x7bac)}, reading(load) {}

    void open() {
        c.set({{26, manager}, {28, report.success}, {29, report.text}, {30, grounds}, {31, report.source},
               {3, report.source + 0x37}, {4, report.source + 0x40}});
        call.invoke(0x10746280, reading ? 0x104af490 : 0x104afa60);
        c.set(4, report.source + (reading ? 0x4c : 0x6e));
        file = call.invoke(0x10739de0, reading ? 0x104af498 : 0x104afa68);
        c.set(27, file);
        c.compare(0, Int(file), 0);
    }

    bool transfer(Word data, Word size, Word back, Word length = 0) {
        c.set({{3, data}, {4, size}, {5, length ? c.u32(length) : 1}, {6, file}});
        const Word result = call.invoke(reading ? 0x10775fe0 : 0x10776360, back);
        const Word expected = length ? c.u32(length) : 1;
        c.compare(0, Int(result), Int(expected));
        return result == expected;
    }
    bool allocate(Word list, Word stride, Word back) {
        const Word capacity = c.u32(list + 8);
        if (!capacity) return true;
        c.set(3, capacity * stride);
        c.put32(list, call.invoke(0x10775130, back));
        c.compare_logical(0, c.u32(list), 0);
        return c.u32(list) != 0;
    }
    void relink() {
        for (Word i = 0; ; ++i) {
            c.set({{3, 0}, {6, i * 16}, {8, i}});
            c.compare(0, Int(i), c.i32(manager + 16));
            if (Int(i) >= c.i32(manager + 16)) return;
            const Word rows = c.u32(manager + 12), offset = i * 16 + 12;
            c.set({{5, rows}, {7, offset}});
            const Word id = c.u32(rows + offset);
            if (id != Word(-1)) c.set(4, c.u32(grounds));
            c.put32(rows + offset, id == Word(-1) ? 0 : c.r(4) + id * 80);
        }
    }
    Word read() {
        open();
        if (!file) return 0;
        const auto fail = [&](Word split, Word line, unsigned n) {
            report.error(split, line, 0x1a8 - n * 32, 0x80 - n * 8);
            // The final legacy extension has its own early return.
            if (n != 9) {
                c.set(3, file);
                call.invoke(0x107766f0, split + 0x44);
            }
            return 0u;
        };
        if (!transfer(manager + 8, 4, 0x104af4bc)) return fail(0x104af4d8, 0xf2, 0);
        if (!transfer(manager + 4, 4, 0x104af538)) return fail(0x104af554, 0xf9, 1);
        if (!allocate(manager, 12, 0x104af5b4)) return fail(0x104af5d8, 0x105, 2);
        c.set(5, c.u32(manager + 4));
        if (c.r(5) && !transfer(c.u32(manager), 12, 0x104af640, manager + 4))
            return fail(0x104af660, 0x113, 3);
        if (!transfer(manager + 20, 4, 0x104af6c0)) return fail(0x104af6dc, 0x11d, 4);
        if (!transfer(manager + 16, 4, 0x104af73c)) return fail(0x104af758, 0x124, 5);
        if (!transfer(manager + 24, 1, 0x104af7b8)) return fail(0x104af7d4, 0x12b, 6);
        if (!allocate(manager + 12, 16, 0x104af834)) return fail(0x104af858, 0x137, 7);
        c.set(5, c.u32(manager + 16));
        c.compare(0, Int(c.r(5)), 0);
        if (c.r(5)) {
            if (!transfer(c.u32(manager + 12), 16, 0x104af8c0, manager + 16))
                return fail(0x104af8e0, 0x145, 8);
            relink();
        }
        c.set(3, c.u32(c.toc(-0x7b74)));
        const auto version = Int(call.invoke(0x10775550, 0x104af98c));
        c.set(4, 0x40000);
        c.compare(0, version, 0x3e029);
        if (version >= 0x3e029 && !transfer(c.r(2) - 0x374c, 4, 0x104af9b0))
            return fail(0x104af9cc, 0x15c, 9);
        c.set(3, file);
        call.invoke(0x107766f0, 0x104afa18);
        return 1;
    }
    void write() {
        open();
        const auto fail = [&](Word split, Word line, unsigned n) {
            report.error(split, line, 0x180 - n * 32, 0x78 - n * 8);
        };
        if (!file) return fail(0x104afa84, 0x179, 0);
        if (!transfer(manager + 8, 4, 0x104afad8)) return fail(0x104afaf4, 0x181, 1);
        if (!transfer(manager + 4, 4, 0x104afb48)) return fail(0x104afb64, 0x187, 2);
        c.set(5, c.u32(manager + 4));
        if (c.r(5) && !transfer(c.u32(manager), 12, 0x104afbc0, manager + 4))
            return fail(0x104afbe0, 0x192, 3);
        if (!transfer(manager + 20, 4, 0x104afc34)) return fail(0x104afc50, 0x19b, 4);
        if (!transfer(manager + 16, 4, 0x104afca4)) return fail(0x104afcc0, 0x1a1, 5);
        if (!transfer(manager + 24, 1, 0x104afd14)) return fail(0x104afd30, 0x1a7, 6);
        if (c.u32(manager + 16)) {
            Word i = 0;
            for (; Int(i) < c.i32(manager + 16); ++i) {
                const Word slot = c.u32(manager + 12) + i * 16 + 12;
                const auto ground = c.u32(slot);
                c.put32(slot, ground ? c.u32(ground) : Word(-1));
            }
            c.set(7, i);
            // Short writes return with IDs still installed in the index.
            if (!transfer(c.u32(manager + 12), 16, 0x104afdd8, manager + 16))
                return fail(0x104afdf8, 0x1be, 7);
            relink();
        }
        if (!transfer(c.r(2) - 0x374c, 4, 0x104afea0)) return fail(0x104afebc, 0x1d1, 8);
        c.set(3, file);
        call.invoke(0x107766f0, 0x104aff04);
    }
};

inline void load(State& s, Dispatch* port) {
    Archive archive(s, port, true);
    Frame frame(archive.c, 0x104af460, 0x1e0, {.first_gpr = 26});
    archive.call.finish(frame, archive.read());
}
inline void save(State& s, Dispatch* port) {
    Archive archive(s, port, false);
    Frame frame(archive.c, 0x104afa30, 0x1c0, {.first_gpr = 26});
    archive.write();
    archive.call.finish(frame, archive.c.r(3));
}

inline void initialize(State& s, Dispatch* port) {
    Call call(s, port);
    auto& c = call.c;
    Frame frame(c, 0x104aef90, 0x360, {.first_gpr = 23});
    const Word manager = c.r(3), nations = c.toc(-0x7b04), clubs = c.toc(-0x7be8), count = c.toc(-0x7b50);
    const Word pool = c.toc(-0x46dc), even = c.toc(-0x46d8), odd = c.toc(-0x46d4);
    c.set({{24, manager}, {26, nations}, {27, clubs}, {28, count}, {29, pool}, {30, even}, {31, odd}});
    for (;;) {
        for (unsigned i = 0; i < 4; ++i) {
            c.set(10 - i, c.u32(odd + 4 * i));
        }
        for (unsigned i = 0; i < 4; ++i) c.put32(frame.at(0x48 + 4 * i), c.r(10 - i));
        c.put8(frame.at(0x58), c.u8(odd + 16));
        for (unsigned i = 0; i < 4; ++i) c.put32(frame.at(0x38 + 4 * i), c.u32(even + 4 * i));
        Word n = 0;
        while (const auto byte = c.u8(frame.at(0x49 + n))) {
            c.put8(frame.at(0xa5 + 2 * n), byte);
            c.put8(frame.at(0xa6 + 2 * n), c.u8(frame.at(0x39 + n)));
            ++n;
        }
        const Word first = c.u8(frame.at(0x48));
        c.put8(frame.at(0xa4), first + c.u8(frame.at(0x38)));
        c.set({{23, frame.at(0x39 + n)}, {25, 0}, {3, 0}, {4, 0}, {5, frame.at(0xa4)}, {6, frame.at(0x5c)}, {7, first}});
        c.compare(0, 0, 0);
        const bool found = !std::int16_t(call.imported(0x1077fee0, 0x104af064));
        c.set(25, found);
        c.compare(0, found, 0);
        if (found) break;
        c.set({{3, frame.at(0x26c)}, {4, pool}});
        call.invoke(0x10727890, 0x104af088);
        c.set({{3, frame.at(0x1a4)}, {4, pool + 10}});
        call.invoke(0x10727890, 0x104af094);
        c.set({{3, frame.at(0x26c)}, {4, frame.at(0x1a4)}, {5, 1}});
        call.invoke(0x10769b60, 0x104af0a4);
    }
    for (Word i = 0; i < 24; i += 4) c.put32(manager + i, 0);
    c.set(3, manager);
    const auto loaded = call.invoke(0x104af460, 0x104af0d0);
    c.compare(0, Int(loaded), 0);
    if (!loaded) {
        c.set(25, 0);
        Word i = c.u32(count) - 1;
        for (;; --i) {
            const Word first = c.u32(count) - c.u32(nations);
            c.set({{30, i}, {29, i * 0x248}});
            c.compare(0, Int(i), Int(first));
            if (Int(i) < Int(first)) break;
            const Word offset = i * 0x248;
            c.set(3, c.u32(clubs) + offset);
            if (std::int8_t(call.invoke(0x100ce250, 0x104af104))) c.put32(c.u32(clubs) + offset + 0x3c, 0);
        }
        c.set(3, manager);
        call.invoke(0x104b3320, 0x104af13c);
    }
    call.finish(frame, manager);
}
} // namespace cm::aot::stadium
