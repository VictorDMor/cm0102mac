#pragma once
#include "load_services.hpp"
#include "debug_force_purchase.hpp"
#include "debug_force_staff_signing.hpp"

namespace cm::aot::setup_start {
struct WorldLoader : LoadServices {
    using LoadServices::LoadServices;
    bool pastChangeDate(Word year, Word day) {
        const auto limit = load(4, -0x79e8);
        const auto first = c.u32(limit);
        const auto second = c.u32(limit + 4);
        c.put32(at(0x48), first);
        const auto limitYear = keep(3, c.u16(at(0x4a)));
        c.put32(at(0x4c), second);
        c.compare_logical(0, limitYear, year);
        if (limitYear != year) return limitYear < year;
        const auto limitDay = std::int16_t(c.u16(at(0x48)));
        carry(day ^ Word(limitDay), 1);
        return std::int32_t(day) > limitDay;
    }
    void saved() {
        keep(28, 3);
        c.compare(0, 3, 2);
        if (atLeast(0x1034b900, 0x3e039)) invoke<0x10355f70>(0x1034b918, {path});
        const auto stamp = c.toc(-0x7b80);
        keep(8, 1);
        const auto enabled = c.toc(-0x7430);
        keep(5, 0);
        const auto year = keep(9, c.u16(stamp + 2));
        const auto previous = c.toc(-0x63c8);
        const auto check = c.u8(enabled);
        c.put16(previous + 2, year);
        const auto today = c.toc(-0x7b80);
        const bool apply = flag(check);
        const auto loaded = load(7, -0x79e4);
        const auto written = load(6, -0x63c0);
        const auto dirty = load(4, -0x6434);
        const auto day = keep(10, Word(std::int16_t(c.u16(today))));
        const auto bits = c.u8(today + 4);
        const auto marker = c.toc(-0x63c8);
        c.put8(loaded, 1);
        c.put16(marker, day);
        c.put8(written, 1);
        c.put8(dirty, 0);
        c.put8(marker + 4, bits);
        if (apply) updateRules(year, day);
        invoke<0x10739d60>(0x1034ba14, {text() + 0xdd});
    }
    void updateRules(Word year, Word day) {
        if (flag(c.u8(c.toc(-0x7a68)))) {
            const auto years = c.u8(c.toc(-0x7990));
            c.compare(0, years, 5);
            if (years == 5) return;
        }
        if (!flag(pastChangeDate(year, day))) return;
        c.put8(c.toc(-0x7a68), 1);
        c.put8(load(4, -0x7990), 5);
        invoke<0x100edaf0>(0x1034ba08, {1});
    }
    void run() {
        begin();
        const auto ok = loadTables();
        if (ok) saved();
        c.set(3, ok);
        if (c.s.platform) c.s.platform->quick_save_load_end(c.s);
        finish<13>(0x2070, c.r(3));
    }
};
inline void loadWorld(State& s, Port* port) {
    if (s.platform) s.platform->quick_save_load_begin(s);
    clear_forced_purchases(s);
    clear_forced_staff_signings(s);
    WorldLoader(s, 0x10346bc0, port).run();
}
} // namespace cm::aot::setup_start
