#pragma once
#include "compat/setup_start/quick_start.hpp"
#include "contract_screens_adapter.hpp"
#include "date_adapter.hpp"
#include "hall_of_fame_adapter.hpp"
#include "platform.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::setup_start {
// A career and a quick start share the same serializer. It samples the
// preference bits again between members and before the final replacement.
struct SaveArchive : Configuration {
    using Configuration::Configuration;
    static constexpr Word staged = 0x20000000, secondCheck = 0x40000000, uncompressed = 0x8000;
    Word version{}, today{}, kind{}, description{}, title{}, media{}, indexCount{}, staffCount{}, clubCount{};
    Word checkMemory{}, memoryError{}, diskError{};
    Word output() const { return at(0x4f8); }
    Word temp() const { return at(0x5f8); }
    Word label() const { return at(0x6f8); }

    void begin() {
        save<13>();
        keep(5, 0xfffc0000);
        version = load(13, -0x7b74);
        description = load(19, -0x79e0);
        path = keep(15, c.r(3));
        title = load(20, -0x79dc);
        kind = keep(16, c.r(4));
        media = load(21, -0x7b94);
        indexCount = load(22, -0x62dc);
        staffCount = load(23, -0x62d8);
        clubCount = load(24, -0x7b50);
        checkMemory = load(25, -0x741c);
        preferences = load(26, -0x7ac8);
        memoryError = load(27, -0x63d0);
        diskError = load(28, -0x63cc);
        manager.base = load(29, -0x7bb0);
        today = load(14, -0x7b80);
        message = load(30, -0x7ba8);
        pool = load(31, -0x4e18);
        push(0x1790);
        c.put32(version, 0xfffc1fba);
        c.set(3, at(0x1724));
        owned<try_modern_date>(0x10715880, 0x1034ba98);
    }
    bool option(Word mask) {
        const auto bits = c.u32(keep(3, c.u32(preferences)) + 4) & mask;
        record(bits);
        return bits != 0;
    }
    bool enoughDisk(Word back) {
        const auto left = std::int32_t(invoke<0x1073afc0>(back, {0}));
        c.compare(0, left, 25);
        return left >= 25;
    }
    bool enoughMemory(Word back, int threshold) {
        if (!flag(c.u8(checkMemory))) return true;
        const auto left = std::int32_t(invoke<0x1073b0b0>(back));
        c.compare(0, left, threshold);
        return left >= threshold;
    }
    bool preflight(Word diskBack, Word memoryBack) {
        const bool disk = enoughDisk(diskBack);
        if (disk && enoughMemory(memoryBack, 1)) return true;
        const bool supplied = present(path);
        c.put8(disk ? memoryError : diskError, 1);
        if (supplied) remove(path, (disk ? memoryBack : diskBack) + 0x20);
        return false;
    }
    void stop(compat::AlertSite site) {
        compat::source_alert(*this, pool, message, site, {13, 23, 36});
        c.put8(load(4, -0x7bac), 0);
    }
    bool unlink(Word file, Word back) {
        remove(file, back);
        c.compare(0, std::int32_t(c.r(3)), -1);
        return c.r(3) != Word(-1);
    }
    bool prepare() {
        if (option(staged) && !preflight(0x1034bab0, 0x1034bae8)) return false;
        const auto folder = resolve(pool + 0x1101, pool + 0x130, 0x1034bb1c);
        invoke<0x1077dbf0>(0x1034bb28, {temp(), folder});
        if (!present(path)) {
            stop({0x246d, 0x398, 0xe8, 0x1034bb48});
            return false;
        }
        if (option(staged)) {
            invoke<0x10739890>(0x1034bbb4, {path, at(0x3d8), at(0x3f8), at(0x3b8), at(0xf0)});
            invoke<0x10739b40>(0x1034bbcc, {output(), at(0x3d8), at(0x3f8), pool + 0x17d2, at(0xf0)});
        } else {
            invoke<0x1077dbf0>(0x1034bbdc, {output(), path});
        }
        if (flag(invoke<0x10739d60>(0x1034bbe4, {output()})) && !unlink(output(), 0x1034bbf4)) return false;
        if (option(secondCheck) && !preflight(0x1034bc1c, 0x1034bc54)) return false;
        const auto raw = option(uncompressed);
        c.set({{3, output()}, {4, kind}, {5, raw ? 3u : 4u}});
        owned<try_modern_contract_screens>(0x1009ef60, raw ? 0x1034bc9c : 0x1034bcb0);
        // The counting pass never calls a service. Pass two exposes the
        // total in r18 and the phase in r17 at every progress boundary.
        c.set({{17, 2}, {18, 37}});
        return true;
    }
    // Each member checks space afresh. Fines alone require two units
    // of memory and leave the partial archive in place on either error.
    bool progress(Word step, Word back, Word diskBack) {
        c.compare(0, 2, 2);
        const bool fines = step == 17;
        const bool disk = enoughDisk(diskBack);
        const auto memoryBack = back - (step == 1 ? 0x44 : fines ? 0x34 : 0x38);
        if (!disk || !enoughMemory(memoryBack, fines ? 2 : 1)) {
            c.put8(disk ? memoryError : diskError, 1);
            if (!fines) remove(output(), (disk ? memoryBack : diskBack) + 0x18);
            return false;
        }
        if (step == 1) invoke<0x10727890>(0x1034bd24, {label(), pool + 0x17e1});
        c.set({{3, manager.base}, {4, label()}, {5, step}, {6, 37}, {7, Word(-1)}});
        if (c.s.platform && c.s.platform->quick_save_quiet_progress()) c.link(back);
        else invoke<0x10743120>(back);
        return true;
    }

    struct Problem {
        Word line, detail, name, extension, splitBack;
    };
    void explain(Problem problem, Word caption = 0x12a7, Word format = 0x12b8) {
        const auto [line, detail, name, extension, back] = problem;
        invoke<0x10739890>(back, {pool + 13, 0, 0, at(name), at(extension)});
        const auto source = invoke<0x10768810>(back + 4);
        c.set({{7, at(extension)}, {8, line}, {9, pool + detail}});
        formatted(back + 0x24, 0x125e, source, at(name));
        invoke<0x10727890>(back + 0x30, {title, pool + caption});
        invoke<0x10727890>(back + 0x40, {description, pool + format, message});
        invoke<0x10769b60>(back + 0x50, {title, description, 0});
    }
    void closeMember(Word back) {
        c.set(3, at(0x3c));
        owned<try_modern_zipdir>(0x10747900, back);
    }
    bool write(Word data, Word width, Word back, Problem error, Word count = 0) {
        c.set({{3, data}, {4, width}, {5, count ? c.u32(count) : 1}, {6, c.u32(at(0x3c))}});
        owned<try_modern_zipdir>(0x10747cc0, back);
        // Array lengths are read again after the write, not cached.
        const auto expected = count ? c.u32(count) : 1;
        if (count) c.compare(0, std::int32_t(expected), std::int32_t(c.r(3)));
        else c.compare(0, std::int32_t(c.r(3)), 1);
        if (c.r(3) == expected) return true;
        explain(error);
        closeMember(error.splitBack + 0x58);
        return false;
    }
    bool header() {
        if (!progress(1, 0x1034bd3c, 0x1034bcc8)) return false;
        const auto raw = option(uncompressed);
        c.set({{3, output()}, {4, pool + 0x13ac}, {5, 1}, {6, kind}, {7, raw ? 3u : 4u}});
        owned<try_modern_zipdir>(0x107475b0, raw ? 0x1034bd64 : 0x1034bd84);
        const auto handle = keep(6, c.r(3));
        const auto opened = present(handle);
        c.put32(at(0x3c), handle);
        if (!opened) {
            explain({0x24b1, 0x17f2, 0x378, 0xe0, 0x1034bdac}, 0x182a, 0x1842);
            return false;
        }
        if (!write(version, 4, 0x1034be18, {0x24b8, 0x1953, 0x358, 0xd8, 0x1034be38})) return false;
        c.set(3, at(0x7c0));
        owned<try_modern_file_screens>(0x100f0d70, 0x1034bea0);
        if (!write(at(0x7c0), 0xf74, 0x1034beb4, {0x24c3, 0x1992, 0x338, 0xd0, 0x1034bed4}) ||
            !write(c.toc(-0x7450), 4, 0x1034bf48, {0x24cb, 0x19ce, 0x318, 0xc8, 0x1034bf68}) ||
            !write(c.toc(-0x62d4), 1, 0x1034bfe0, {0x24d3, 0x1a07, 0x2f8, 0xc0, 0x1034c000}) ||
            !write(c.toc(-0x7a9c), 8, 0x1034c078, {0x24db, 0x1a3f, 0x2d8, 0xb8, 0x1034c098}) ||
            !write(today, 8, 0x1034c110, {0x24e3, 0x1a3f, 0x2b8, 0xb0, 0x1034c130}) ||
            !write(c.toc(-0x79ec), 1, 0x1034c1a8, {0x24eb, 0x1a6e, 0x298, 0xa8, 0x1034c1c8}) ||
            !write(c.toc(-0x7434), 8, 0x1034c240, {0x24f3, 0x1aa4, 0x278, 0xa0, 0x1034c260}) ||
            !write(c.toc(-0x7438), 1, 0x1034c2d8, {0x24fb, 0x1ad8, 0x258, 0x98, 0x1034c2f8}) ||
            !write(c.toc(-0x62b8), 4, 0x1034c370, {0x2503, 0x1b13, 0x238, 0x90, 0x1034c390}) ||
            !write(c.toc(-0x62b4), 4, 0x1034c408, {0x250b, 0x1b58, 0x218, 0x88, 0x1034c428})) return false;
        const auto primary = c.u32(c.toc(-0x64c4));
        c.put32(at(0x38), present(primary) ? c.u32(primary + 0x68) : Word(-1));
        if (!write(at(0x38), 4, 0x1034c4c0, {0x2514, 0x1ba8, 0x1f8, 0x80, 0x1034c4e0}) ||
            !write(staffCount, 4, 0x1034c558, {0x251c, 0x1be4, 0x1d8, 0x78, 0x1034c578}) ||
            !write(c.u32(c.toc(-0x7b9c)), 100, 0x1034c5f4, {0x2522, 0x1c21, 0x1b8, 0x70, 0x1034c618}, staffCount) ||
            !write(c.u32(c.toc(-0x7984)), 8, 0x1034c694, {0x252a, 0x1c56, 0x198, 0x68, 0x1034c6b8}, indexCount) ||
            !write(c.u32(c.toc(-0x765c)), 4, 0x1034c734, {0x2532, 0x1c8a, 0x178, 0x60, 0x1034c758}, clubCount))
            return false;
        closeMember(0x1034c7c4);
        return true;
    }
};
} // namespace cm::aot::setup_start
