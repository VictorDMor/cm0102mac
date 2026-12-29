#pragma once
#include "draw.hpp"

namespace cm::aot::host_country {
// These are TOC slots for live database IDs. The IDs themselves vary
// with the database. An absent co-host is -1. A fixed venue only writes
// the first pair, leaving the other two pairs and padding untouched.
struct Seed {
    Call call;
    Cpu& c;
    Calendar list;
    Word date;
    Stream stream;
    Seed(State& s, Dispatch* port) : call(s, port), c(call.c), list{c, c.r(3)}, date(c.sp() + 0x40),
                                   stream(call, 16) {}

    Word id(Int slot) const { return slot ? c.u32(c.toc(-slot)) : ~0u; }
    void series(Word first, Word count, Int competition, Word year, Word interval,
                Word decisionDay, Word month, Word back) {
        c.set({{3, date}, {4, decisionDay}, {5, month}, {6, 1997}, {7, ~0u}});
        call.invoke(0x107158a0, back);
        Word row = list.at(first);
        for (Word i = 0; i < count; ++i, row += Calendar::stride) {
            c.put32(row, id(competition));
            c.put16(row + 4, year + interval * i);
            c.put16(row + 34, c.u16(date));
            c.put8(row + 36, interval * count);
        }
        c.compare(0, Int(first + count), Int(first + count));
    }
    struct Bids { Int ids[6], slot; };
    static constexpr Bids bids[] = {
        {{0x7a00, 0, 0x7a18, 0, 0x79fc, 0}, 0},
        {{0x74e8, 0x7a24, 0x7a10, 0, 0x7a14, 0}, 0},
        {{0x7af4, 0, 0x7a10, 0, 0x7508, 0}, 0},
        {{0x7b68, 0, 0x7508, 0, 0x74e4, 0}, -2},
        {{0x7514, 0x7504, 0x7a18, 0, 0x74f4, 0}, -2},
        {{0x74dc, 0, 0x6700, 0, 0x653c, 0}, -2},
        {{0x7a14, 0, 0x7af4, 0, 0x7a10, 0}, -2},
        {{0x7b68, 0, 0x7508, 0, 0x7a20, 0}, -2},
        {{0x7a28, 0x7510, 0x7a14, 0, 0x7504, 0}, 0},
        {{0x75a0, 0x74f0, 0x79fc, 0, 0x7a18, 0}, 1},
        {{0x7a1c, 0x757c, 0x7514, 0, 0x74f4, 0}, -2},
        {{0x7a00, 0, 0x7504, 0, 0x750c, 0}, -2},
        {{0x7574, 0, 0x74f4, 0, 0x74ec, 0}, -2},
        {{0x74f4, 0, 0x7510, 0, 0x7a28, 0}, -2},
        {{0x7a14, 0, 0x7af4, 0, 0x7a10, 0}, -2},
        {{0x7598, 0, 0x7a18, 0, 0x7a00, 0}, -2},
    };
    struct Fixed { Int country, partner; };
    static constexpr Fixed venues[] = {
        {0x65a8, 0x6660},
        {0x6580, 0},
        {0x66c0, 0},
        {0x66ec, 0},
        {0x6538, 0},
        {0x6660, 0},
        {0x6640, 0},
        {0x64dc, 0},
        {0x7650, 0},
        {0x7598, 0},
        {0x7af4, 0},
        {0x7a14, 0},
        {0x7a24, 0},
        {0x74dc, 0},
        {0x653c, 0},
        {0x7a18, 0},
        {0x7a24, 0},
        {0x6674, 0},
        {0x6554, 0},
        {0x75bc, 0},
        {0x6708, 0},
        {0x7508, 0},
        {0x7b68, 0},
        {0x7a1c, 0},
        {0x750c, 0},
        {0x7a00, 0},
        {0x7a18, 0},
        {0x7650, 0},
        {0x7650, 0x7654},
        {0x6674, 0},
        {0x7a20, 0},
        {0x7508, 0},
        {0x74dc, 0},
        {0x6700, 0},
        {0x7b68, 0},
        {0x6604, 0},
        {0x66a4, 0},
        {0x7a24, 0},
        {0x74d8, 0},
        {0x74e8, 0},
        {0x74e8, 0},
    };
    static_assert(std::size(bids) == 16 && std::size(venues) == 41);
    void candidates(Word first) const {
        for (Word i = first; i < first + 8; ++i) {
            const Edition event{c, list.at(i)};
            Word field = event.pair(0);
            for (auto slot : bids[i].ids) {
                c.put32(field, id(slot));
                field += 4;
            }
            event.select(bids[i].slot);
        }
    }
    void fixed(Word first, Word count) const {
        for (Word i = first; i < first + count; ++i) {
            const auto& venue = venues[i - 16];
            const Edition event{c, list.at(i)};
            c.put32(event.pair(0), id(venue.country));
            c.put32(event.pair(0) + 4, id(venue.partner));
            event.select(rule::fixed);
        }
    }
    void permanent(Word i, Int competition) const {
        const Word row = list.at(i);
        c.put32(row, id(competition));
        c.put16(row + 4, 0);
        c.put16(row + 34, 0);
        c.put8(row + 36, 0);
        fixed(i, 1);
    }
    void initialize() {
        c.set({{13, c.toc(-0x74f4)}, {14, c.toc(-0x7a14)}, {15, list.base}, {20, c.toc(-0x693c)},
               {21, c.toc(-0x6af8)}, {22, c.toc(-0x694c)}, {23, c.toc(-0x7a40)}, {24, c.toc(-0x6950)},
               {25, c.toc(-0x6948)}, {26, c.toc(-0x7508)}, {27, c.toc(-0x7a18)}, {28, c.toc(-0x7bc0)},
               {29, c.toc(-0x7bac)}, {30, c.toc(-0x7ba8)}, {31, c.toc(-0x4738)}, {3, date}});
        call.invoke(0x10715880, 0x1049bcc4);
        series(0, 8, 0x7bc0, 1998, 4, 10, 6, 0x1049bcdc);
        candidates(0);
        c.set({{8, list.rows()}, {9, list.rows()}, {10, id(0x7a20)}});
        series(8, 8, 0x6948, 2000, 4, 20, 6, 0x1049bfb4);
        candidates(8);
        c.set({{8, Word(-2)}, {9, list.rows()}, {10, id(0x7a00)}});
        series(16, 8, 0x6950, 2000, 2, 20, 6, 0x1049c2a0);
        fixed(16, 8);
        c.set({{8, list.rows()}, {9, id(0x64dc)}, {10, id(0x6660)}, {13, id(0x6580)},
               {24, Word(-3)}, {25, c.toc(-0x64dc)}});
        series(24, 8, 0x7a40, 2000, 4, 20, 6, 0x1049c410);
        fixed(24, 8);
        permanent(32, 0x68bc);
        c.set({{8, list.rows()}, {9, Word(-3)}, {10, ~0u}});
        series(33, 6, 0x694c, 1999, 2, 20, 6, 0x1049c5bc);
        fixed(33, 6);
        Word index = 39;
        for (auto competition : {0x7a30, 0x7a4c, 0x68c0, 0x6960, 0x6970, 0x7ad8}) permanent(index++, competition);
        c.set({{8, Word(-3)}, {9, list.rows()}, {10, id(0x7ad8)}, {13, id(0x7650)},
               {14, id(0x7a18)}, {22, id(0x7a00)}});
        series(45, 6, 0x6af8, 1999, 1, 20, 6, 0x1049c898);
        fixed(45, 6);
        c.set({{8, list.rows()}, {9, list.rows()}, {10, id(0x7b68)}});
        series(51, 5, 0x693c, 2000, 4, 20, 8, 0x1049c9bc);
        fixed(51, 5);
        permanent(56, 0x6b00);
    }
    void spread() {
        c.set({{4, list.rows()}, {5, id(0x74e8)}, {6, id(0x74e8)}, {7, id(0x7a24)}, {8, list.rows()},
               {13, 0xea0ea0eb}, {14, 0}, {20, 0}});
        for (Int i = 0; ; ++i) {
            const Word offset = Word(i) * Calendar::stride;
            c.set({{3, Word(i)}, {14, offset}, {20, Word(i)}});
            c.compare(0, i, list.size());
            if (i >= list.size()) return;
            const Int sample = stream.next(0x1049cb28);
            const Edition event{c, list.at(i)};
            const auto day = event.day();
            c.set({{4, Word(sample)}, {5, day}, {6, offset + 34}, {7, list.rows()}});
            c.put16(event.row + 34, day + rule::spread(sample));
            if (event.choice() == rule::fixed) continue;
            if (c.i32(event.row + 20) == -1 && c.i32(event.row + 28) == -1) continue;
            call.error(0x1049cbbc, 0x226, 0x48, 0x38);
            c.put32(list.at(i) + 20, ~0u);
            c.set({{4, list.rows()}, {5, ~0u}});
            c.put32(list.at(i) + 28, ~0u);
        }
    }
};

inline void seed(State& s, Dispatch* services) {
    Cpu c(s);
    Frame frame(c, 0x1049bc60, 0xc0, {.first_gpr = 13});
    Seed calendar(s, services);
    calendar.initialize();
    calendar.spread();
    calendar.call.finish(frame, c.r(3));
}
} // namespace cm::aot::host_country
