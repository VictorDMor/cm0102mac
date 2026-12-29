#pragma once
#include "score.hpp"

namespace cm::aot::stadium {
struct Search {
    Call call;
    Cpu& c;
    const Word manager, flags, region, nation, date, home, away, fixture, special;
    Word comparator = 0, current = 0, considered = 0, best = 0;
    Int high = 0;

    explicit Search(State& s, Dispatch* port)
        : call(s, port), c(call.c), manager(c.r(3)), flags(c.r(4)), region(c.r(5)), nation(c.r(6)),
          date(c.r(7)), home(c.r(8)), away(c.r(9)), fixture(c.r(10)), special(c.toc(-0x7ad8)) {}
    Word rows() const { return c.u32(manager + 12); }
    Word count() const { return c.u32(manager + 16); }
    Word venue() const { return c.u32(current + 12); }
    bool matches(Word back) {
        c.set({{3, current}, {4, c.sp() + 0x38}, {12, comparator}, {20, current}});
        const Word result = call.imported(0x10781320, back);
        c.compare(0, Int(result), 0);
        return !result;
    }
    Word first() {
        const Word byRegion = c.toc(-0x46e8), byNation = c.toc(-0x46e4);
        c.set({{19, special}, {20, byRegion}, {21, byNation}, {22, manager}, {23, flags}, {24, region},
               {25, nation}, {26, date}, {27, home}, {28, away}, {29, fixture}, {31, 0}});
        const Word order = nation ? 1 : region ? 2 : 3;
        const Word sorted = c.u8(manager + 24);
        if (sorted != order) {
            c.compare(0, Int(sorted), Int(order));
            c.set({{3, rows()}, {4, count()}, {5, 16}, {6, nation ? byNation : region ? byRegion : c.toc(-0x46ec)}});
            call.invoke(0x10768300, nation ? 0x104b0654 : region ? 0x104b069c : 0x104b06dc);
            c.put8(manager + 24, order);
        }
        if (order == 3) return rows();
        comparator = nation ? byNation : byRegion;
        const Word key = c.sp() + 0x38;
        c.put32(key + (nation ? 0 : 4), nation ? c.u32(nation + 0x68) : c.u32(region + 8));
        c.put32(key + 12, 0);
        c.compare_logical(0, nation ? nation : region, 0);
        c.set({{3, key}, {4, rows()}, {5, count()}, {6, 16}, {7, comparator}, {18, comparator}});
        current = call.invoke(0x10775600, 0x104b070c);
        while (current && rows() < current) {
            current -= 16;
            if (!matches(0x104b072c)) return current + 16;
        }
        return current;
    }
    bool excludedHome() {
        if (!home || !away) return false;
        c.set(3, home);
        c.compare_logical(0, away, 0);
        if (std::int8_t(call.invoke(0x100c7d00, 0x104b0794)) || Int(flags) >= 64) return false;
        return venue() == c.u32(home + 0x3c) || venue() == c.u32(away + 0x3c);
    }
    bool free(Word back) {
        c.set({{3, manager}, {4, venue()}, {5, date}});
        const auto result = std::int8_t(call.invoke(0x104b3070, back));
        c.compare(0, result, 0);
        return result != 0;
    }
    Word book(Word back) {
        c.set({{3, manager}, {4, venue()}, {5, date}});
        call.invoke(0x104b3110, back);
        return venue();
    }
    Word run() {
        current = first();
        // The last physical row is the original stop marker. In particular
        // a one-row index goes straight to the national fallback.
        for (; current && std::int16_t(considered) < 30; current += 16) {
            c.set({{20, current}, {21, considered}, {4, rows()}});
            if (current == rows() + (count() - 1) * 16) break;
            if (c.u32(venue()) == c.toc(-0x374c)) continue;
            if (excludedHome()) {
                ++considered;
                continue;
            }
            if ((nation || region) && !matches(0x104b07e8)) break;
            const bool national = c.i8(current + 8) != 0;
            if (!venue::eligible(flags, national)) continue;
            if (flags & venue::rotation) {
                c.set(4, considered);
                if (venue::in_rotation(flags, considered)) {
                    const bool fixed = fixture && c.u32(fixture) == c.u32(special);
                    if (fixture) c.compare(0, c.i32(fixture), c.i32(special));
                    else c.compare_logical(0, fixture, 0);
                    if (fixed || free(0x104b0a40)) return book(0x104b0a58);
                }
            } else {
                c.compare(0, flags & 2 ? c.i8(current + 8) : 0, 0);
                if (free(0x104b0aac)) {
                    c.set({{3, manager}, {4, venue()}, {5, flags}, {6, home}, {7, away}, {8, fixture}});
                    const auto value = Int(call.invoke(0x104b28c0, 0x104b0ad0));
                    if (value > high) {
                        high = value;
                        best = current;
                        c.set({{30, best}, {31, Word(high)}});
                    }
                }
            }
            ++considered;
        }
        c.set({{20, current}, {21, considered}});
        if (high > 0) {
            c.compare_logical(0, fixture, 0);
            if (fixture) {
                c.set({{3, manager}, {4, c.u32(best + 12)}, {5, date}});
                call.invoke(0x104b3110, 0x104b0b38);
            }
            return c.u32(best + 12);
        }
        c.compare_logical(0, nation, 0);
        if (!nation) return 0;
        for (Word bit : {2u, 8u, 32u, 4u}) {
            c.compare(0, flags & bit, 0);
            if (flags & bit) return bit == 2 ? 0 : c.u32(nation + 0x7c);
        }
        return 0;
    }
};
inline void search(State& s, Dispatch* port) {
    Search query(s, port);
    Frame frame(query.c, 0x104b05f0, 0x80, {.first_gpr = 18});
    query.call.finish(frame, query.run());
}
} // namespace cm::aot::stadium
