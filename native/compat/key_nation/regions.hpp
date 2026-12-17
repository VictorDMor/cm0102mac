#pragma once
#include "construction.hpp"
namespace cm::aot::key_nation::seeding {
struct Regional {
    Call& call;
    guest::Cpu& c;
    // These three rows have neither a nation nor a continent. As they
    // are written the routine also establishes column pointers for use
    // by the rest of the table.
    void first_dates(const Row& row) {
        const auto& start = row.dates.opening;
        const auto& end = row.dates.closing;
        c.set(4, 0);
        c.set(3, c.toc(slot::date));
        c.put32(row.base(), c.r(4));
        c.set({{27, row.base() + Calendar::region}, {28, c.r(3) + 2}});
        c.set(0, c.toc(row.constructor()));
        c.put32(row.base() + Calendar::region, c.r(4));
        c.set(26, row.base() + Calendar::setup);
        c.set(6, c.u16(c.r(28)));
        c.set(3, row.first());
        c.put32(c.r(26), c.r(0));
        c.set({{4, start.day}, {5, Word(start.month)}, {7, Word(start.weekday)}});
        row.construct(row.binding.opened);
        const auto dest = row.base() + Calendar::first;
        c.set(3, c.u16(row.first() + 2));
        c.set(25, dest + 2);
        c.set(4, Word(c.i16(row.first())));
        c.set(24, dest);
        c.put16(dest + 2, c.r(3));
        c.set(23, dest + 4);
        c.set(0, c.u8(row.first() + 4));
        c.set(3, row.last());
        c.put16(dest, c.r(4));
        c.set(4, end.day);
        c.set(6, c.u16(c.r(28)));
        c.set(5, Word(end.month));
        c.put8(dest + 4, c.r(0));
        c.set(7, Word(end.weekday));
        row.construct(row.closed());
    }
    void global(const Row& prev, const Row& row) {
        const auto& start = row.dates.opening;
        const auto dest = prev.base() + Calendar::last;
        c.set(0, c.u16(prev.last() + 2));
        c.set(7, prev.dates.split_year);
        c.set(4, c.u8(prev.last() + 4));
        c.set(8, 0);
        c.put16(dest + 2, c.r(0));
        c.set(22, dest + 2);
        c.set(0, Word(c.i16(prev.last())));
        c.set(21, dest);
        c.set(6, c.u16(c.r(28)));
        c.set(20, dest + 4);
        c.put16(dest, c.r(0));
        c.set(19, prev.base() + Calendar::split_year);
        c.set(0, c.toc(row.constructor()));
        c.set(3, row.first());
        c.put8(dest + 4, c.r(4));
        c.set({{4, start.day}, {5, Word(start.month)}});
        c.put8(c.r(19), c.r(7));
        c.set(7, Word(start.weekday));
        open(row);
    }
    void unassigned(const Row& prev, const Row& row) {
        const auto& start = row.dates.opening;
        c.set(0, c.u16(prev.last() + 2));
        c.set(9, prev.dates.split_year);
        c.set(5, Word(c.i16(prev.last())));
        c.set(8, 0);
        c.put16(c.r(22) + prev.offset, c.r(0));
        c.set(3, row.first());
        c.set(10, c.u8(prev.last() + 4));
        c.set(4, start.day);
        c.put16(c.r(21) + prev.offset, c.r(5));
        c.set(5, Word(start.month));
        c.set(0, c.toc(row.constructor()));
        c.set(7, Word(start.weekday));
        c.put8(c.r(20) + prev.offset, c.r(10));
        c.set(6, c.u16(c.r(28)));
        c.put8(c.r(19) + prev.offset, c.r(9));
        open(row);
    }
    void open(const Row& row) {
        c.put32(row.base(), c.r(8));
        c.put32(c.r(27) + row.offset, c.r(8));
        c.put32(c.r(26) + row.offset, c.r(0));
        row.construct(row.binding.opened);
        row.closing();
        if (row.dates.has_changeover()) row.changeover();
    }
    void defaults() {
        const Row first{call, c, 0}, second{call, c, 1}, third{call, c, 2};
        first_dates(first);
        global(first, second);
        unassigned(second, third);
    }
    // Resolve a region with no preceding definition. The first one
    // also sets the shared changeover column.
    void region(const Row& row) {
        const auto& start = row.dates.opening;
        const bool first = row.index == first_region;
        const unsigned region = first ? 7 : 8;
        c.set(4, c.toc(row.binding.subject));
        c.set(5, 0);
        c.set(6, Word(c.i16(c.r(3))));
        if (first)
            c.set(18, c.r(30) + Calendar::changeover);
        else
            c.set(3, row.first());
        c.set(0, c.u32(c.r(4)));
        if (first)
            c.set(3, row.first());
        else
            c.set(4, start.day);
        c.put16(c.r(18) + row.offset - Calendar::bytes, c.r(6));
        if (first)
            c.set(4, start.day);
        else
            c.set(7, Word(start.weekday));
        c.set(6, c.r(0) * region_size);
        c.set(region, c.u32(c.r(16)));
        c.put32(row.base(), c.r(5));
        c.set(5, Word(start.month));
        c.set(0, c.toc(row.constructor()));
        c.set(region, c.r(region) + c.r(6));
        c.put32(c.r(27) + row.offset, c.r(region));
        if (first) c.set(7, Word(start.weekday));
        c.set(6, c.u16(c.r(28)));
    }
    void linked_region(const Row& row, const Binding& prev) {
        const auto& start = row.dates.opening;
        const bool first = row.index == first_region + 1;
        const Word saved = row.offset - Calendar::bytes;
        const unsigned day = first ? 5 : 7, base = first ? 7 : 8, id = first ? 4 : 5;
        c.set(4, c.toc(prev.primary));
        c.set(9, 0);
        c.set(day, Word(c.i16(c.r(3))));
        if (first)
            c.set(17, c.r(30) + Calendar::primary);
        else
            c.set(3, row.first());
        c.set(0, c.u32(c.r(4)));
        if (first)
            c.set(3, row.first());
        else
            c.set(4, start.day);
        c.put16(c.r(18) + saved, c.r(day));
        if (first)
            c.set(5, Word(start.month));
        else
            c.set(7, Word(start.weekday));
        c.set(id, c.toc(row.binding.subject));
        c.set(6, c.r(0) * definition_size);
        c.set(base, c.u32(c.r(29)));
        c.set(0, c.u32(c.r(id)));
        if (first)
            c.set(4, start.day);
        else
            c.set(5, Word(start.month));
        c.set(6, c.r(base) + c.r(6));
        c.set(8, c.u32(c.r(16)));
        c.put32(c.r(17) + saved, c.r(6));
        c.set(6, c.r(0) * region_size);
        c.set(0, c.toc(row.constructor()));
        if (first) c.set(7, Word(start.weekday));
        c.put32(row.base(), c.r(9));
        c.set(8, c.r(8) + c.r(6));
        c.set(6, c.u16(c.r(28)));
        c.put32(c.r(27) + row.offset, c.r(8));
    }
    void run() {
        defaults();
        for (unsigned i = first_region; i < first_nation; ++i) {
            const Row row{call, c, i};
            if (const auto& prev = bindings[i - 1]; prev.primary)
                linked_region(row, prev);
            else
                region(row);
            c.put32(c.r(26) + row.offset, c.r(0));
            row.construct(row.binding.opened);
            row.closing();
            row.changeover();
        }
    }
};
} // namespace cm::aot::key_nation::seeding
