#pragma once
#include "construction.hpp"
namespace cm::aot::key_nation::seeding {
// When publishing one nation the original also completes the preceding
// row. Do not hoist the ID reads across those stores or across a date call.
struct Domestic {
    guest::Cpu& c;
    const Row& row;
    const rules::Boundary& start = row.dates.opening;
    const Binding& prev = bindings[row.index - 1];
    Word saved = row.offset - Calendar::bytes;

    void publish(unsigned nation, unsigned empty, unsigned setup) {
        c.put32(row.base(), c.r(nation));
        c.put32(c.r(27) + row.offset, c.r(empty));
        c.put32(c.r(26) + row.offset, c.r(setup));
    }
    void unlinked() {
        c.set(4, c.toc(row.binding.subject));
        c.set(8, 0);
        c.set(5, Word(c.i16(c.r(3))));
        c.set(3, row.first());
        c.set(0, c.u32(c.r(4)));
        c.set(4, start.day);
        c.put16(c.r(18) + saved, c.r(5));
        c.set(5, Word(start.month));
        c.set(9, c.r(0) * Nation::bytes);
        c.set(10, c.u32(c.r(31)));
        c.set(0, c.toc(row.constructor()));
        c.set(7, Word(start.weekday));
        c.set(6, c.u16(c.r(28)));
        c.set(9, c.r(10) + c.r(9));
        publish(9, 8, 0);
    }
    void single() {
        const auto next = start.next_year;
        const unsigned empty = next ? 9 : 8, table = next ? 8 : 9, index = next ? 0 : 9;
        c.set(4, c.toc(prev.primary));
        c.set(empty, 0);
        c.set(7, Word(c.i16(c.r(3))));
        c.set(3, row.first());
        c.set(0, c.u32(c.r(4)));
        c.set(4, start.day);
        c.set(5, c.toc(row.binding.subject));
        c.set(6, c.r(0) * definition_size);
        c.set(table, c.u32(c.r(29)));
        c.set(0, c.u32(c.r(5)));
        c.set(5, Word(start.month));
        c.put16(c.r(18) + saved, c.r(7));
        c.set(7, Word(start.weekday));
        c.set(6, c.r(table) + c.r(6));
        c.set(10, c.u32(c.r(31)));
        c.set(index, c.r(0) * Nation::bytes);
        c.put32(c.r(17) + saved, c.r(6));
        if (next) {
            c.set(6, c.u16(c.r(28)));
            c.set(8, c.toc(row.constructor()));
            c.set(10, c.r(10) + c.r(0));
            c.put32(row.base(), c.r(10));
            c.set(0, c.r(6) + 1);
            c.set(6, start.year(c.r(6)));
            c.put32(c.r(27) + row.offset, c.r(9));
            c.put32(c.r(26) + row.offset, c.r(8));
        } else {
            c.set(0, c.toc(row.constructor()));
            c.set(6, c.u16(c.r(28)));
            c.set(9, c.r(10) + c.r(9));
            publish(9, 8, 0);
        }
    }
    // England starts the second definition column, Finland clears it
    // explicitly, then France supplies another pair of definitions.
    void england() {
        c.set(4, c.toc(prev.primary));
        c.set(0, 0);
        c.set(7, Word(c.i16(c.r(3))));
        c.set(16, c.r(30) + Calendar::secondary);
        c.set(5, c.u32(c.r(4)));
        c.set(3, row.first());
        c.set(4, c.toc(prev.secondary));
        c.set(8, c.toc(row.binding.subject));
        c.set(11, c.r(5) * definition_size);
        c.set(6, c.u32(c.r(4)));
        c.set(4, start.day);
        c.set(10, c.u32(c.r(8)));
        c.set(5, Word(start.month));
        c.set(9, c.u32(c.r(29)));
        c.set(6, c.r(6) * definition_size);
        c.put16(c.r(18) + saved, c.r(7));
        c.set(8, c.r(9) + c.r(11));
        c.set(11, c.u32(c.r(31)));
        c.put32(c.r(17) + saved, c.r(8));
        c.set(7, Word(start.weekday));
        c.set(12, c.r(9) + c.r(6));
        c.set(6, c.u16(c.r(28)));
        c.set(10, c.r(10) * Nation::bytes);
        c.put32(c.r(16) + saved, c.r(12));
        c.set(8, c.toc(row.constructor()));
        c.set(6, start.year(c.r(6)));
        c.set(9, c.r(11) + c.r(10));
        publish(9, 0, 8);
    }
    void finland() {
        c.set(4, c.toc(prev.primary));
        c.set(9, 0);
        c.set(7, Word(c.i16(c.r(3))));
        c.set(3, row.first());
        c.set(0, c.u32(c.r(4)));
        c.set(4, start.day);
        c.put16(c.r(18) + saved, c.r(7));
        c.set(7, Word(start.weekday));
        c.set(5, c.toc(row.binding.subject));
        c.set(6, c.r(0) * definition_size);
        c.set(8, c.u32(c.r(29)));
        c.set(0, c.u32(c.r(5)));
        c.set(5, Word(start.month));
        c.set(6, c.r(8) + c.r(6));
        c.set(8, c.u32(c.r(31)));
        c.put32(c.r(17) + saved, c.r(6));
        c.set(6, c.r(0) * Nation::bytes);
        c.set(0, c.toc(row.constructor()));
        c.put32(c.r(16) + saved, c.r(9));
        c.set(8, c.r(8) + c.r(6));
        c.set(6, c.u16(c.r(28)));
        publish(8, 9, 0);
    }
    void france() {
        c.set(4, c.toc(prev.primary));
        c.set(10, 0);
        c.set(8, Word(c.i16(c.r(3))));
        c.set(3, row.first());
        c.set(0, c.u32(c.r(4)));
        c.set(4, start.day);
        c.set(5, c.toc(prev.secondary));
        c.set(7, Word(start.weekday));
        c.set(11, c.toc(row.binding.subject));
        c.set(6, c.r(0) * definition_size);
        c.set(0, c.u32(c.r(5)));
        c.set(5, Word(start.month));
        c.set(9, c.u32(c.r(29)));
        c.put16(c.r(18) + saved, c.r(8));
        c.set(0, c.r(0) * definition_size);
        c.set(12, c.r(9) + c.r(6));
        c.set(11, c.u32(c.r(11)));
        c.put32(c.r(17) + saved, c.r(12));
        c.set(9, c.r(9) + c.r(0));
        c.set(8, c.u32(c.r(31)));
        c.set(6, c.r(11) * Nation::bytes);
        c.put32(c.r(16) + saved, c.r(9));
        c.set(0, c.toc(row.constructor()));
        c.set(8, c.r(8) + c.r(6));
        c.set(6, c.u16(c.r(28)));
        publish(8, 10, 0);
    }
    void run() {
        switch (row.index - 1) {
        case 14:
            england();
            break;
        case 15:
            finland();
            break;
        case 16:
            france();
            break;
        default:
            if (prev.primary)
                single();
            else
                unlinked();
        }
        row.construct(row.binding.opened);
        row.closing();
        row.changeover();
    }
};
inline void nations(Call& call) {
    auto& c = call.cpu;
    for (unsigned i = first_nation; i < rules::count; ++i) {
        const Row row{call, c, i};
        Domestic{c, row}.run();
    }
    // There is no next opening to consume the last changeover.
    constexpr auto last = Calendar::bytes * (rules::count - 1);
    c.set(4, c.toc(bindings.back().primary));
    c.set(5, Word(c.i16(c.r(3))));
    c.set(3, 1);
    c.set(0, c.u32(c.r(4)));
    c.set(4, c.u32(c.r(29)));
    c.set(0, c.r(0) * definition_size);
    c.put16(c.r(18) + last, c.r(5));
    c.set(0, c.r(4) + c.r(0));
    c.put32(c.r(17) + last, c.r(0));
}
} // namespace cm::aot::key_nation::seeding
