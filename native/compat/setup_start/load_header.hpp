#pragma once
#include "load_archive.hpp"
#include "allocator_adapter.hpp"
#include "time_runtime_adapter.hpp"

namespace cm::aot::setup_start {
struct LoadHeader : LoadArchive {
    using LoadArchive::LoadArchive;
    static constexpr int staffCount = -0x62d8, clubCount = -0x7b50, indexCount = -0x62dc;
    Word value(int slot) const { return c.u32(c.toc(slot)); }
    Word staff() const { return c.u32(c.r(30)); }
    void closeHeader(Word back) {
        c.set(3, file());
        owned<try_modern_zipdir>(0x10747900, back);
    }
    struct Failure {
        Word line, detail, name, extension, back;
    };
    bool readFailure(Failure error) {
        explain({error.line, error.name, error.extension, error.back}, error.detail);
        closeHeader(error.back + 0x68);
        return false;
    }
    Word read(Word destination, Word size, Word count, Word handle, Word back) {
        c.set({{3, destination}, {4, size}, {5, count}, {6, handle}});
        owned<try_modern_zipdir>(0x10747a80, back);
        return c.r(3);
    }
    bool scalar(Word destination, Word width, Word handle, Word back, Failure error) {
        const auto result = read(destination, width, 1, handle, back);
        c.compare(0, std::int32_t(result), 1);
        if (result != 1) return readFailure(error);
        return true;
    }
    bool field(int slot, Word width, Word back, Failure error) {
        const auto handle = c.u32(file());
        return scalar(c.toc(slot), width, handle, back, error);
    }
    bool countMatches(int slot, Word result) {
        const auto count = c.u32(load(4, slot));
        c.compare(0, std::int32_t(count), std::int32_t(result));
        return result == count;
    }
    bool description() {
        if (!stage(3, 0x10346fe8)) return false;
        c.set({{3, path}, {4, text() + 0x13ac}, {5, 0}, {6, 21}, {7, 4}});
        owned<try_modern_zipdir>(0x107475b0, 0x10347004);
        const auto opened = present(c.r(3));
        c.put32(file(), c.r(3));
        if (!opened) {
            explain({0x1ec1, 0xb98, 0x288, 0x1034702c}, 0x13b8);
            return false;
        }
        if (!scalar(at(0x38), 4, c.r(3), 0x103470a8, {0x1ec8, 0x14ab, 0xb78, 0x280, 0x103470cc}))
            return false;
        const auto version = keep(3, c.u32(at(0x38)));
        c.put32(load(4, -0x7b74), version);
        owned<try_modern_stdlib_core>(0x10775550, 0x1034714c);
        c.set(4, 0x40000);
        c.compare(0, std::int32_t(c.r(3)), 0x3e023);
        if (std::int32_t(c.r(3)) < 0x3e023) return true;
        if (!atLeast(0x10347168, 0x3e027)) {
            if (!scalar(at(0x10ac), 0xf70, c.u32(file()), 0x1034718c,
                        {0x1edc, 0x14e8, 0xb58, 0x278, 0x103471b0})) return false;
            c.put32(at(0x201c), 0);
        } else {
            if (!scalar(at(0x10ac), 0xf74, c.u32(file()), 0x10347240,
                        {0x1ee9, 0x14e8, 0xb38, 0x270, 0x10347264})) return false;
            const auto stamp = c.u32(at(0x2018));
            c.put32(c.toc(-0x74b4), stamp);
        }
        return true;
    }
    bool settings() {
        c.set(3, at(0x40));
        owned<try_modern_time_runtime>(0x1077f900, 0x103472e8);
        const auto now = c.toc(-0x74b8);
        const auto handle = c.u32(file());
        c.put32(now, c.r(3));
        if (!scalar(c.toc(-0x7450), 4, handle, 0x10347304, {0x1ef9, 0x1522, 0xb18, 0x268, 0x10347328}) ||
            !field(-0x62d4, 1, 0x103473ac, {0x1f01, 0x1559, 0xaf8, 0x260, 0x103473d0}) ||
            !field(-0x7a9c, 8, 0x10347454, {0x1f09, 0x158f, 0xad8, 0x258, 0x10347478}) ||
            !scalar(date(), 8, c.u32(file()), 0x103474fc, {0x1f11, 0x158f, 0xab8, 0x250, 0x10347520}) ||
            !field(-0x79ec, 1, 0x103475a4, {0x1f19, 0x15bc, 0xa98, 0x248, 0x103475c8}) ||
            !field(-0x7434, 8, 0x1034764c, {0x1f21, 0x15f0, 0xa78, 0x240, 0x10347670}) ||
            !field(-0x7438, 1, 0x103476f4, {0x1f29, 0x1622, 0xa58, 0x238, 0x10347718}) ||
            !field(-0x62b8, 4, 0x1034779c, {0x1f31, 0x165b, 0xa38, 0x230, 0x103477c0}) ||
            !field(-0x62b4, 4, 0x10347844, {0x1f39, 0x169e, 0xa18, 0x228, 0x10347868}) ||
            !scalar(at(0x3c), 4, c.u32(file()), 0x103478ec, {0x1f41, 0x16ec, 0x9f8, 0x220, 0x10347910}))
            return false;
        const auto index = c.u32(at(0x3c));
        c.compare(0, std::int32_t(index), -1);
        const auto nation = std::int32_t(index) >= 0 ? value(-0x7b98) + index * 0x128 : 0;
        const auto primary = c.toc(-0x64c4);
        const auto source = c.u32(file());
        c.put32(primary, nation);
        return scalar(c.toc(staffCount), 4, source, 0x103479c0, {0x1f4a, 0x1726, 0x9d8, 0x218, 0x103479e4});
    }
    template <Word Entry> Word heap(Word back, Word arg) {
        auto& s = c.s;
        c.set(3, arg);
        service<Entry, try_modern_allocator, allocator_entries>(back, s.allocator_original, s.allocator_entry_original,
                                                                s.allocator_original_resume, s.allocator_observer);
        return c.r(3);
    }
    void abortAllocation(Site site) {
        stop(site);
        invoke<0x1076f7d0>(site.back + 0x4c, {Word(-1)});
    }
    void allocateIndex(int slot, Word bytes, Word back, Site site) {
        const auto block = heap<0x10775130>(back, bytes);
        const auto cell = load(4, slot);
        const bool allocated = present(block);
        c.put32(cell, block);
        if (!allocated) abortAllocation(site);
    }
    void indicesFromDatabase() {
        c.set({{4, 0}, {6, 0}, {7, Word(-1)}, {8, 0}, {9, 0}});
        for (;;) {
            const auto count = std::int32_t(value(indexCount));
            const auto i = c.r(9);
            c.compare(0, std::int32_t(i), count);
            if (std::int32_t(i) >= count) break;
            const auto offset = c.r(8);
            keep(5, offset + 4);
            keep(9, i + 1);
            c.put32(value(-0x7984) + offset, Word(-1));
            keep(8, offset + 8);
            c.put8(value(-0x7984) + offset + 4, 0);
            c.put8(value(-0x7984) + offset + 5, 0);
        }
        allocateIndex(-0x765c, value(clubCount) * 4, 0x10348a00, {0x2040, 0x858, 0x1b8, 0x10348a2c});
        c.set(3, 1);
        owned<try_modern_database>(0x100cae30, 0x10348a80);
    }
    bool indices() {
        if (!atLeast(0x1034889c, 0x3e018)) {
            c.set({{5, 0}, {6, 0}, {7, 0}});
            for (;;) {
                const auto count = std::int32_t(value(-0x7be4));
                c.compare(0, std::int32_t(c.r(7)), count);
                if (std::int32_t(c.r(7)) >= count) break;
                const auto dest = keep(4, staff()) + c.r(6) + 12;
                keep(6, c.r(6) + 100);
                keep(7, c.r(7) + 1);
                c.put8(dest, c.u8(dest) & 0xfe);
            }
        }
        const auto count = value(clubCount);
        c.put32(c.toc(indexCount), count);
        allocateIndex(-0x7984, count * 8, 0x10348900, {0x202d, 0x878, 0x1c0, 0x1034892c});
        if (!atLeast(0x10348984, 0x3e022)) {
            indicesFromDatabase();
        } else {
            const auto index = value(-0x7984);
            const auto size = value(indexCount);
            if (!countMatches(indexCount, read(index, 8, size, c.u32(file()), 0x10348aa0)))
                return readFailure({0x2049, 0x179c, 0x838, 0x1b0, 0x10348acc});
            allocateIndex(-0x765c, value(clubCount) * 4, 0x10348b4c, {0x2052, 0x818, 0x1a8, 0x10348b78});
            const auto clubs = value(-0x765c);
            const auto rows = value(clubCount);
            if (!countMatches(clubCount, read(clubs, 4, rows, c.u32(file()), 0x10348be0))) {
                stop({0x2056, 0x7f8, 0x1a0, 0x10348c0c});
                closeHeader(0x10348c58);
                return false;
            }
        }
        closeHeader(0x10348c68);
        return true;
    }
};
} // namespace cm::aot::setup_start
