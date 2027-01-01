#pragma once
#include "compat/setup_start/quick_start.hpp"
#include "contract_screens_adapter.hpp"
#include "database_adapter.hpp"
#include "date_adapter.hpp"
#include "platform.hpp"
#include "stdlib_core_adapter.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::setup_start {
// The loader shares a frame across media selection, extraction, legacy
// header conversions and construction of the individual world services.
struct LoadArchive : Configuration {
    using Configuration::Configuration;
    Word text() const { return c.toc(-0x4e18); }
    Word temp() const { return at(0xee4); }
    Word label() const { return at(0xfe4); }
    Word date() const { return at(0x2a0); }
    Word file() const { return at(0x44); }
    void begin() {
        save<13>();
        load(14, -0x4ef8);
        path = keep(27, c.r(3));
        load(13, -0x4ef4);
        load(30, -0x7b9c);
        manager.base = load(31, -0x7bb0);
        push(0x2070);
        c.set(3, date());
        owned<try_modern_date>(0x10715880, 0x10346bec);
        c.set(3, at(0x2010));
        owned<try_modern_date>(0x10715880, 0x10346bf4);
    }
    // These diagnostics resolve text and output cells again after each
    // call. Two different alerts share the original source buffers.
    struct Site {
        Word line, name, extension, back;
    };
    Word source(Site site) {
        invoke<0x10739890>(site.back, {text() + 13, 0, 0, at(site.name), at(site.extension)});
        return invoke<0x10768810>(site.back + 4);
    }
    void stop(Site site) {
        const auto version = source(site);
        pool = text();
        message = c.toc(-0x7ba8);
        c.set({{7, at(site.extension)}, {8, site.line}});
        formatted(site.back + 0x24, 23, version, at(site.name));
        invoke<0x10769b60>(site.back + 0x38, {text() + 36, c.toc(-0x7ba8), 0});
        c.put8(load(4, -0x7bac), 0);
    }
    void explain(Site site, Word detail, Word caption = 0x13f0, Word format = 0x1400) {
        const auto version = source(site);
        pool = text();
        const auto reason = text() + detail;
        message = c.toc(-0x7ba8);
        c.set({{7, at(site.extension)}, {8, site.line}, {9, reason}});
        formatted(site.back + 0x2c, 0x125e, version, at(site.name));
        const auto title = text() + caption;
        invoke<0x10727890>(site.back + 0x3c, {c.toc(-0x79dc), title});
        const auto body = text() + format;
        invoke<0x10727890>(site.back + 0x50, {c.toc(-0x79e0), body, c.toc(-0x7ba8)});
        invoke<0x10769b60>(site.back + 0x60, {c.toc(-0x79dc), c.toc(-0x79e0), 0});
    }
    bool space(Word back, int minimum = 25, int memory = 2) {
        const auto left = std::int32_t(invoke<0x1073afc0>(back, {0}));
        c.compare(0, left, minimum);
        if (left < minimum) {
            c.put8(load(4, -0x63cc), 1);
            return false;
        }
        if (!flag(c.u8(load(3, -0x741c)))) return true;
        const auto available = std::int32_t(invoke<0x1073b0b0>(back + (back == 0x10346e60 ? 0x40 : 0x30)));
        c.compare(0, available, memory);
        if (available >= memory) return true;
        c.put8(load(4, -0x63d0), 1);
        return false;
    }
    void progress(Word step, Word back) {
        invoke<0x10743120>(back, {manager.base, label(), step, 45, Word(-1)});
    }
    bool stage(Word step, Word back) {
        c.compare(0, 2, 2);
        if (!space(back - 0x64)) return false;
        progress(step, back);
        return true;
    }
    void chooseMedia() {
        const auto folder = text() + 0x1101;
        const auto resolved = resolve(folder, text() + 0x130, 0x10346c5c);
        invoke<0x1077dbf0>(0x10346c68, {temp(), resolved});
        // The two halves are copied anew on each retry. Keep the initial
        // lengths separate from the zero-terminated interleaving loop.
        for (;;) {
            const auto a = at(0xbf8), b = at(0x2a8), name = at(0xc54);
            const auto first = c.r(13), second = c.r(14);
            keep(10, c.u32(first));
            keep(11, name + 1);
            keep(9, c.u32(first + 4));
            keep(12, a + 1);
            keep(8, c.u32(first + 8));
            keep(16, b + 1);
            keep(7, c.u32(first + 12));
            keep(15, 0);
            keep(6, c.u8(first + 16));
            for (unsigned n = 0; n != 4; ++n)
                keep(n == 3 ? 0 : 5 - n, c.u32(second + n * 4));
            for (unsigned n = 0; n != 4; ++n) c.put32(a + n * 4, c.r(10 - n));
            c.put8(a + 16, c.r(6));
            for (unsigned n = 0; n != 4; ++n) c.put32(b + n * 4, c.r(n == 3 ? 0 : 5 - n));
            while (flag(c.u8(c.r(12)))) {
                const auto left = c.u8(c.r(12));
                keep(12, c.r(12) + 1);
                const auto right = c.u8(c.r(16));
                keep(16, c.r(16) + 1);
                c.put8(c.r(11), left);
                c.put8(c.r(11) + 1, right);
                keep(11, c.r(11) + 2);
            }
            const auto left = keep(7, c.u8(a));
            c.put8(name, left + c.u8(b));
            const auto result = invoke<0x1077fee0>(0x10346d14, {0, 0, name, at(0xc0c)});
            c.set(2, c.u32(at(0x14)));
            record(Word(std::int16_t(result)));
            if (!std::int16_t(result)) keep(15, 1);
            c.compare(0, c.r(15), 0);
            if (!c.r(15)) {
                invoke<0x10727890>(0x10346d3c, {at(0xe1c), text() + 0x11c4});
                invoke<0x10727890>(0x10346d4c, {at(0xd54), text() + 0x11ce});
                invoke<0x10769b60>(0x10346d5c, {at(0xe1c), at(0xd54), 1});
            }
            c.compare(0, c.r(15), 0);
            if (c.r(15)) break;
        }
    }
    bool extract() {
        if (!space(0x10346bfc, 25, 4)) return false;
        chooseMedia();
        if (!present(path)) {
            stop({0x1e71, 0xbd8, 0x298, 0x10346d88});
            return false;
        }
        if (c.s.platform) c.s.platform->career_database_replaced();
        if (present(c.u32(load(3, -0x7b98)))) owned<try_modern_database>(0x100a4e50, 0x10346de8);
        c.set({{3, path}, {4, 1}});
        owned<try_modern_contract_screens>(0x1009ef30, 0x10346df4);
        // The counting pass visits no services. Both final stages use
        // number 45, so the second pass publishes 46 progress updates.
        c.set({{28, 2}, {29, 45}});
        c.compare(0, 2, 2);
        invoke<0x10727890>(0x10346e14, {label(), text() + 0x124c});
        progress(1, 0x10346e2c);
        c.set(3, text() + 0x1246);
        owned<try_modern_utils>(0x10747260, 0x10346e38);
        c.compare(0, 2, 2);
        c.set({{3, path}, {4, text() + 0x1246}});
        owned<try_modern_zipdir>(0x10748810, 0x10346e50);
        const auto bytes = std::int32_t(c.r(3));
        const auto megabytes = bytes / (1 << 20);
        c.s.wr<1>(guest::reg::xer_ca, bytes < 0 && !megabytes);
        keep(13, Word(megabytes));
        if (!space(0x10346e60, megabytes ? megabytes : 25)) return false;
        progress(2, 0x10346ed4);
        c.set({{3, path}, {4, temp()}, {5, text() + 0x1246}});
        owned<try_modern_zipdir>(0x10748460, 0x10346ee8);
        if (c.s.platform) c.s.platform->career_members_extracted(c.s);
        if (flag(c.r(3))) return true;
        explain({0x1eac, 0xbb8, 0x290, 0x10346f0c}, 0x1270, 0x12a7, 0x12b8);
        return false;
    }
    bool atLeast(Word back, int version) {
        c.set(3, c.u32(c.toc(-0x7b74)));
        owned<try_modern_stdlib_core>(0x10775550, back);
        const auto current = std::int32_t(c.r(3));
        c.set(4, 0x40000);
        c.compare(0, current, version);
        return current >= version;
    }
};
} // namespace cm::aot::setup_start
