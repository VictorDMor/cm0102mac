#pragma once
#include "world_setup.hpp"
#include "contract_screens_adapter.hpp"
#include "database_adapter.hpp"
#include "database_seasons.hpp"
#include "platform.hpp"

namespace cm::aot::setup_start {
// The input database may already belong to an open setup screen. Creating
// a career applies the selected pack and league defaults before any I/O.
struct NewWorldData : WorldSetup {
    using WorldSetup::WorldSetup;
    Word value(int slot) const { return c.u32(c.toc(slot)); }
    void begin() {
        auto& s = c.s;
        database_season_limit_leagues(s);
        new_game_english_conference(s);
        if (s.platform) s.platform->career_started();
        save<13>();
        load(30, -0x62d8);
        c.set(3, 0);
        load(19, -0x7a9c);
        load(31, -0x765c);
        load(18, -0x62d4);
        load(17, -0x4ef0);
        load(16, -0x4eec);
        load(20, -0x7b90);
        load(14, -0x7b8c);
        load(13, -0x7b88);
        load(21, -0x7b84);
        load(22, -0x4ee4);
        load(23, -0x7be8);
        load(24, -0x741c);
        manager.base = load(25, -0x7bb0);
        load(15, -0x7410);
        message = load(26, -0x7ba8);
        pool = load(27, -0x4e18);
        push(0xc90);
    }
    bool space(Word diskBack, Word memoryBack, int disk = 25, int memory = 2) {
        const auto free = std::int32_t(invoke<0x1073afc0>(diskBack, {0}));
        c.compare(0, free, disk);
        if (free < disk) {
            c.put8(load(4, -0x63cc), 1);
            return false;
        }
        if (!flag(c.u8(c.r(24)))) return true;
        const auto available = std::int32_t(invoke<0x1073b0b0>(memoryBack));
        c.compare(0, available, memory);
        if (available >= memory) return true;
        c.put8(load(4, -0x63d0), 1);
        return false;
    }
    void media() {
        const auto a = at(0x76c), b = at(0x1bc), name = at(0x7c8);
        for (;;) {
            const auto first = c.r(16), second = c.r(17);
            keep(29, c.u32(first));
            keep(3, name + 1);
            keep(12, c.u32(first + 4));
            keep(4, a + 1);
            keep(11, c.u32(first + 8));
            keep(5, b + 1);
            keep(10, c.u32(first + 12));
            keep(28, 0);
            keep(9, c.u8(first + 16));
            keep(8, c.u32(second));
            keep(7, c.u32(second + 4));
            keep(6, c.u32(second + 8));
            keep(0, c.u32(second + 12));
            c.put32(a, c.r(29));
            for (unsigned n = 1; n <= 3; ++n) c.put32(a + n * 4, c.r(13 - n));
            c.put8(a + 16, c.r(9));
            for (unsigned n = 0; n < 3; ++n) c.put32(b + n * 4, c.r(8 - n));
            c.put32(b + 12, c.r(0));
            interleaveName(a, b, name, 4, 5, 3);
            if (!mediaReady(name, at(0x780), 28, 0x1034377c)) {
                invoke<0x10727890>(0x103437a0, {at(0x990), pool + 0x11c4});
                invoke<0x10727890>(0x103437ac, {at(0x8c8), pool + 0x11ce});
                invoke<0x10769b60>(0x103437bc, {at(0x990), at(0x8c8), 1});
            }
            c.compare(0, c.r(28), 0);
            if (c.r(28)) return;
        }
    }
    bool failure(compat::AlertSite site) {
        compat::source_alert(*this, pool, message, site, {13, 23, 36});
        c.put8(load(4, -0x7bac), 0);
        return false;
    }
    void allocationFailure(compat::AlertSite site) {
        failure(site);
        invoke<0x1076f7d0>(site.split_return + 0x44, {Word(-1)});
    }
    bool option(Word name, Word back) {
        return present(invoke<0x1077dda0>(back, {c.r(15), pool + name}));
    }
    bool prepareDatabase() {
        if (!space(0x1034368c, 0x103436b8, 25, 4)) return false;
        media();
        if (!present(c.u32(load(3, -0x7b98)))) {
            const auto path = resolve(pool + 0x1aa, pool + 0x130, 0x103437e0);
            invoke<0x1077dbf0>(0x103437ec, {at(0xa58), path});
            c.set({{3, at(0xa58)}, {4, 1}});
            owned<try_modern_contract_screens>(0x1009ef90, 0x103437f8);
            if (!flag(c.r(3))) return failure({0x1984, 0x74c, 0x1b4, 0x10343818});
            invoke<0x1013feb0>(0x10343868, {value(-0x7ac8)});
        }
        owned<try_modern_database>(0x100d0540, 0x1034386c);
        if (option(0x11fb, 0x10343878)) invoke<0x10712cb0>(0x10343884);
        if (option(0x1207, 0x10343890)) invoke<0x10144e40>(0x1034389c);
        if (option(0x1213, 0x103438a8)) invoke<0x102d5b30>(0x103438bc, {0x203b, 1});
        if (option(0x1220, 0x103438c8)) invoke<0x104b7f40>(0x103438d4);
        owned<try_modern_database>(0x100c3cb0, 0x103438d8);
        owned<try_modern_database>(0x100c4180, 0x103438dc);
        const auto settings = keep(3, value(-0x7ac8));
        c.put8(c.r(18), c.u32(settings + 4) & 7);
        c.set(3, Word(std::int8_t(c.u8(c.r(18)))));
        owned<try_modern_database>(0x1009efc0, 0x103438fc);
        c.set(3, c.u8(c.r(18)));
        owned<try_modern_database>(0x100a2da0, 0x10343904);
        invoke<0x10356180>(0x10343908);
        owned<try_modern_database>(0x100d3f30, 0x1034390c);
        const auto clubs = c.u32(load(3, -0x7b50));
        const auto index = heap<0x10775130>(0x1034391c, clubs * 4);
        const bool allocated = present(index);
        c.put32(c.r(31), index);
        if (!allocated) allocationFailure({0x19e7, 0x72c, 0x1ac, 0x10343940});
        c.set(3, 1);
        owned<try_modern_database>(0x100cae30, 0x1034398c);
        invoke<0x1034e8a0>(0x10343990);
        return true;
    }
};
} // namespace cm::aot::setup_start
