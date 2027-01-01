#pragma once
#include "progress_data.hpp"

namespace cm::aot::player_search {
struct ProgressText : ProgressData {
    using ProgressData::ProgressData;
    enum class Destination { nation, region, cup, local };
    struct Template { Word offset, back; };
    // Each destination has a final report and a progress report. The
    // plural forms place the count on different sides of the location.
    static constexpr Template fullText[][6] = {
        {{0x328, 0x102f85d8}, {0x399, 0x102f8610}, {0x401, 0x102f8644},
         {0x473, 0x102f867c}, {0x4d6, 0x102f86b4}, {0x539, 0x102f86e8}},
        {{0x5a2, 0x102f8824}, {0x613, 0x102f884c}, {0x67b, 0x102f8870},
         {0x6ed, 0x102f8898}, {0x750, 0x102f88c0}, {0x7b3, 0x102f88e4}},
        {{0x81c, 0x102f8a30}, {0x88d, 0x102f8a64}, {0x8f5, 0x102f8a94},
         {0x967, 0x102f8ac8}, {0x9ca, 0x102f8afc}, {0xa2d, 0x102f8b2c}},
        {{0xaa3, 0x102f8c5c}, {0xb05, 0x102f8c7c}, {0xb6e, 0x102f8c98},
         {0xbd6, 0x102f8cb8}, {0xc2f, 0x102f8cd8}, {0xc88, 0x102f8cf4}},
    };
    static constexpr Template shortText[][2] = {
        {{0xce7, 0x102f910c}, {0xd0f, 0x102f9138}}, {{0xd34, 0x102f9248}, {0xd5c, 0x102f9264}},
        {{0xd81, 0x102f9384}, {0xda9, 0x102f93ac}}, {{0xdce, 0x102f94a0}, {0xde5, 0x102f94b0}},
    };
    static constexpr Word insert[][2] = {{0x102f9144, 0x102f86f4}, {0x102f9270, 0x102f88f0},
                                          {0x102f93b8, 0x102f8b38}, {0x102f94bc, 0x102f8d00}};

    unsigned plurality() {
        c.compare(0, Int(c.r(19)), 0);
        if (!c.r(19)) return 0;
        c.compare(0, Int(c.r(19)), 1);
        return c.r(19) == 1 ? 1 : 2;
    }
    Word grammar(Destination kind, Word label, bool full, bool final, bool plural) {
        if (kind == Destination::region) return 100;
        if (kind == Destination::nation) {
            const Word cell = load(3, -0x7b98);
            if (plural) c.set(final ? 9 : 8, c.r(19));
            c.set({{4, label}, {7, full ? author() : place()}});
            if (full && !plural) c.set(8, place());
            c.set(0, c.u32(cell));
            c.set(3, buffer());
            if (plural) c.set(final ? 8 : 9, place());
        } else {
            c.set(0, c.u32(c.r(25)));
            c.set(3, buffer());
            if (plural) c.set(final ? 9 : 8, c.r(19));
            c.set({{4, label}, {7, full ? author() : place()}});
            if (full && !plural) c.set(8, place());
        }
        const Word address = keep(5, c.r(0) + c.r(13));
        return keep(5, c.i8(address + (kind == Destination::nation ? 277 : 106)));
    }
    void describe(Destination kind, bool full) {
        const bool final = flag(c.r(18));
        const unsigned form = full ? plurality() : 0;
        const auto i = unsigned(kind);
        const auto [offset, back] = full ? fullText[i][form + (final ? 0 : 3)] : shortText[i][!final];
        const Word label = pool(offset);
        const Word count = c.r(19);
        if (kind == Destination::local) {
            if (!full) phrase(back, {buffer(), label});
            else if (form != 2) phrase(back, {buffer(), label, author(), place()});
            else if (final) phrase(back, {buffer(), label, author(), place(), count});
            else phrase(back, {buffer(), label, author(), count, place()});
        } else {
            const Word code = grammar(kind, label, full, final, form == 2);
            if (!full) phrase(back, {buffer(), label, code, code, place()});
            else if (form != 2) phrase(back, {buffer(), label, code, code, author(), place()});
            else if (final) phrase(back, {buffer(), label, code, code, author(), place(), count});
            else phrase(back, {buffer(), label, code, code, author(), count, place()});
        }
        if (kind == Destination::local && !full) invoke<0x1074b830>(insert[i][0], {output(), buffer()});
        else append(links(), insert[i][full], full);
    }
    void opponentHeading() {
        const Word id = keep(0, c.u32(at(0x408)));
        c.set(4, pool(0xdf8));
        const Word clubs = load(3, -0x7be8);
        const Word offset = keep(6, id * 584);
        const Word base = keep(0, c.u32(clubs));
        c.set(3, buffer());
        const Word club = keep(5, base + offset);
        const Word code = keep(5, c.i8(club + 571));
        phrase(0x102f9500, {buffer(), pool(0xdf8), code, code, club + 545});
        invoke<0x1074b830>(0x102f950c, {output(), buffer()});
    }
    bool show(bool full) {
        if (full) name(identity(), author(), 0x102f8574);
        if (validId(c.r(14))) {
            const Word cell = load(3, -0x7b98);
            const Word offset = keep(13, c.r(14) * 296);
            c.set(4, place());
            const Word table = keep(0, c.u32(cell));
            invoke<0x10168a00>(full ? 0x102f859c : 0x102f90dc, {table + offset, place(), 200, 1});
            describe(Destination::nation, full);
        } else if (validId(c.r(20))) {
            invoke<0x10167590>(full ? 0x102f87f8 : 0x102f9228, {c.r(20), place(), 200, 1});
            describe(Destination::region, full);
        } else if (validId(c.r(13))) {
            const Word offset = keep(13, c.r(13) * 108);
            const Word table = keep(0, c.u32(c.r(25)));
            invoke<0x1077dbf0>(full ? 0x102f89f8 : 0x102f9358, {place(), table + offset + 26});
            describe(Destination::cup, full);
        } else if (flag(c.u8(at(0x405)))) {
            if (full) phrase(0x102f8c38, {place(), pool(0xa96)});
            describe(Destination::local, full);
        } else if (flag(c.u8(at(0x404)))) {
            if (full) opponent();
            else opponentHeading();
        } else if (full) return fail(0x1546, 0x102f9074, 148, 76);
        else return fail(0x15c6, 0x102f9528, 116, 68);
        return true;
    }
    bool run() {
        if (!enter()) return false;
        read();
        return show(flag(c.u8(at(0x47f))));
    }
};

inline void formatProgress(State& s, Port* port) {
    ProgressText f(s, 0x102f80f0, port);
    const bool ok = f.run();
    f.finish<13>(0x460, ok);
}
} // namespace cm::aot::player_search
