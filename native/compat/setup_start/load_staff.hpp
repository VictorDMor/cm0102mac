#pragma once
#include "load_header.hpp"

namespace cm::aot::setup_start {
// The 100-byte table has four historical conversions. The two 16-byte
// layouts initialize different parts of a destination row. Never zero its
// padding or copy the old row wholesale.
struct LoadStaff : LoadHeader {
    using LoadHeader::LoadHeader;
    enum class Layout { early, shortWithFlags, shortPlain, extended };
    struct Conversion {
        Layout layout;
        Word width, allocation, readBack, release;
        Site failure;
        Failure missing;
    };
    Word flags(Word offset, Word mask, Word bits) {
        const auto dest = staff() + offset;
        const auto merged = (c.u8(dest) & ~mask) | (bits & mask);
        c.put8(dest, merged);
        return merged;
    }
    struct Row {
        Word offset, field4, byte9, byte10, flags12, flags13, saved13, field16;
    };
    Row convertRow(Word source, Word offset, Layout layout) {
        const auto first = c.u32(source);
        c.put32(staff() + offset, first);
        flags(offset + 12, 1, c.u8(source + 12));
        const auto byte10 = c.u8(source + 10);
        c.put8(staff() + offset + 10, byte10);
        const auto field4 = c.u32(source + 4);
        c.put32(staff() + offset + 4, field4);
        const auto byte9 = c.u8(source + 9);
        c.put8(staff() + offset + 9, byte9);
        const auto byte8 = c.u8(source + 8);
        c.put8(staff() + offset + 8, byte8);
        flags(offset + 12, 0xf0, c.u8(source + 12));
        flags(offset + 12, 2, c.u8(source + 12));
        const auto byte12 = c.u8(source + 12);
        flags(offset + 12, 0xc, byte12);
        const auto byte13 = layout == Layout::shortPlain ? 0u : c.u8(source + 13);
        const auto saved13 = flags(offset + 13, 0x80, byte13);
        Word field16 = 0;
        if (layout == Layout::early || layout == Layout::extended) {
            if (layout == Layout::extended) field16 = c.u32(source + 16);
            c.put32(staff() + offset + 16, field16);
            const auto second = layout == Layout::extended ? c.u8(source + 13) : 0;
            flags(offset + 13, 0x40, second);
        }
        if (layout != Layout::shortPlain) {
            for (Word slot = 20; slot != 60; slot += 8) {
                c.put8(staff() + offset + slot + 4, 0);
                c.put32(staff() + offset + slot, Word(-1));
            }
        }
        for (Word base : {60, 80})
            for (Word delta : {12, 4, 8, 0, 16})
                c.put32(staff() + offset + base + delta, Word(-1));
        return {offset, field4, byte9, byte10, byte12, byte13, saved13, field16};
    }
    // Preserve the final loop's register values at the deallocation
    // boundary. Each legacy converter retained a different set of locals.
    void releaseArguments(const Row& row, Layout layout) {
        const auto o = row.offset, base = staff();
        if (layout == Layout::extended) {
            c.set({{4, base}, {5, base}, {6, base}, {7, base}, {10, base}, {14, base}, {15, base},
                   {16, base}, {17, base}, {18, base}, {19, row.field16}, {20, row.flags13 >> 7}, {21, (row.flags12 >> 2) & 3},
                   {22, row.byte9}, {23, row.field4}, {24, row.byte10}});
        } else if (layout == Layout::shortPlain) {
            c.set({{7, o + 80}, {8, o + 88}, {9, o + 84}, {10, o + 92}, {13, row.saved13}, {14, o + 68},
                   {15, o + 64}, {16, o + 72}, {17, Word(-1)}, {18, o + 13}, {19, base},
                   {20, (row.flags12 >> 1) & 1}, {21, row.byte9}, {22, row.field4}, {23, base},
                   {24, row.byte10}, {25, o + 12}});
        } else if (layout == Layout::shortWithFlags) {
            c.set({{7, base}, {8, base}, {9, base}, {10, base}, {14, base}, {15, base}, {16, base},
                   {17, (row.flags12 >> 2) & 3}, {18, o + 4}, {19, o + 9}, {20, o + 8}, {21, o + 13},
                   {22, 0}, {23, o + 24}, {24, Word(-1)}, {25, o + 20}, {26, o + 32}});
        } else {
            c.set({{7, base}, {8, base}, {9, base}, {10, base}, {13, o + 68}, {14, Word(-1)}, {15, o + 64},
                   {16, o + 72}, {17, 0}, {18, o + 13}, {19, row.flags13 >> 7}, {20, (row.flags12 >> 2) & 3},
                   {21, row.byte9}, {22, row.field4}, {23, base}, {24, row.byte10}, {25, o + 12}});
        }
    }
    bool legacy(Conversion conversion) {
        const auto [layout, width, allocation, readBack, release, failure, missing] = conversion;
        const auto scratch = heap<0x10775130>(allocation, value(staffCount) * width);
        const bool extended = layout == Layout::extended;
        keep(extended || layout == Layout::shortWithFlags ? 13 : 26, scratch);
        record(scratch);
        if (!scratch) abortAllocation(failure);
        const auto countCell = c.toc(staffCount);
        const auto handle = c.u32(file());
        const auto rows = read(scratch, width, c.u32(countCell), handle, readBack);
        if (!countMatches(staffCount, rows)) return readFailure(missing);
        if (extended) c.set({{8, 0}, {9, 0}});
        else c.set({{4, 0}, {6, 0}});
        Word index = 0;
        Row last{};
        for (;;) {
            const auto count = std::int32_t(c.u32(load(extended ? 3 : 5, staffCount)));
            c.compare(0, std::int32_t(index), count);
            if (std::int32_t(index) >= count) break;
            last = convertRow(scratch + index * width, index * 100, layout);
            ++index;
        }
        if (index) {
            if (extended) c.set({{8, index * width}, {9, index * 100}});
            else c.set({{4, index * 100}, {6, index}});
            releaseArguments(last, layout);
        }
        heap<0x10775170>(release, scratch);
        return true;
    }
    bool staffRecords() {
        const auto block = heap<0x10775130>(0x10347a64, value(staffCount) * 100);
        const auto allocated = present(block);
        c.put32(c.r(30), block);
        if (!allocated) abortAllocation({0x1f51, 0x9b8, 0x210, 0x10347a8c});
        // Recheck the live version after every call. With a stable version
        // the first threshold subsumes both 16-byte converters.
        if (!atLeast(0x10347ae4, 0x3e042))
            return legacy({Layout::early, 56, 0x10347b04, 0x10347b8c, 0x10347e40,
                           {0x1f59, 0x998, 0x208, 0x10347b28}, {0x1f5e, 0x1765, 0x978, 0x200, 0x10347bb8}});
        if (!atLeast(0x10347e50, 0x3e038))
            return legacy({Layout::shortWithFlags, 16, 0x10347e70, 0x10347ef8, 0x10348190,
                           {0x1f8d, 0x958, 0x1f8, 0x10347e94}, {0x1f92, 0x1765, 0x938, 0x1f0, 0x10347f24}});
        if (!atLeast(0x103481a0, 0x3e034))
            return legacy({Layout::shortPlain, 16, 0x103481c0, 0x10348248, 0x10348460,
                           {0x1fbe, 0x918, 0x1e8, 0x103481e4}, {0x1fc3, 0x1765, 0x8f8, 0x1e0, 0x10348274}});
        if (!atLeast(0x10348470, 0x3e045))
            return legacy({Layout::extended, 60, 0x10348490, 0x10348518, 0x103487d8,
                           {0x1fe7, 0x8d8, 0x1d8, 0x103484b4}, {0x1fec, 0x1765, 0x8b8, 0x1d0, 0x10348544}});
        const auto count = c.toc(staffCount);
        const auto target = staff();
        const auto size = c.u32(count);
        if (!countMatches(staffCount, read(target, 100, size, c.u32(file()), 0x103487f4)))
            return readFailure({0x201a, 0x1765, 0x898, 0x1c8, 0x10348820});
        return true;
    }
    bool header() { return description() && settings() && staffRecords() && indices(); }
};
} // namespace cm::aot::setup_start
