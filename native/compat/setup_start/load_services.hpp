#pragma once
#include "load_staff.hpp"
#include "staff_records_adapter.hpp"
#include "key_nation_adapter.hpp"
#include "setup_adapter.hpp"

namespace cm::aot::setup_start {
struct LoadServices : LoadStaff {
    using LoadStaff::LoadStaff;
    // The diagnostics use successive 32-byte filename and 8-byte suffix
    // buffers, including a separate pair for the second step marked 45.
    bool missing(Word step, Word line, Word back) {
        stop({line, 0x878 - step * 32, 0x1c0 - step * 8, back});
        return false;
    }
    template<auto Owner> bool construct(objects::Object<Owner> object, Word step, Word progressBack, Word line) {
        if (!stage(step, progressBack)) return false;
        if (installObject(object, progressBack, 13, path)) return true;
        return missing(step, line, object.resume(progressBack) + (object.checksMedia() ? 0x34 : 0x2c));
    }
    bool nations() {
        if (!stage(4, 0x10348cdc)) return false;
        owned<try_modern_database>(0x100c3cb0, 0x10348ce0);
        if (!stage(5, 0x10348d54)) return false;
        owned<try_modern_key_nation>(0x10190180, 0x10348d58);
        if (!flag(c.r(3))) return missing(5, 0x207f, 0x10348d7c);
        const auto year = c.u16(date() + 2);
        const auto today = c.toc(-0x7b80);
        const auto bits = c.u8(date() + 4);
        c.put16(today + 2, year);
        c.put16(today, keep(4, Word(std::int16_t(c.u16(date())))));
        c.put8(today + 4, bits);
        if (!stage(6, 0x10348e58)) return false;
        owned<try_modern_key_nation>(0x10191c40, 0x10348e5c);
        if (!flag(c.r(3))) return missing(6, 0x2096, 0x10348e80);
        return true;
    }
    template<auto Owner = nullptr> void detach(int slot, Word entry, Word back, Word person) {
        c.set({{3, value(slot)}, {4, person}});
        if constexpr (Owner == nullptr) external(entry, back);
        else owned<Owner>(entry, back);
    }
    void clearManager(Word person) {
        const auto news = c.toc(-0x7bf0);
        c.put8(person + 0x6b, 0);
        c.set({{3, c.u32(news)}, {4, person}});
        owned<try_modern_news>(0x102cdc80, 0x1034911c);
        const auto reset = [&](Word target, Word back) {
            c.set({{3, value(-0x7a54)}, {4, 0}, {5, person}});
            owned<try_modern_human_manager>(target, back);
        };
        reset(0x10147fd0, 0x10349130);
        reset(0x10148340, 0x10349144);
        reset(0x101492d0, 0x10349158);
        detach<try_modern_contract_manager>(-0x7b7c, 0x1007fa30, 0x10349168, person);
        detach<try_modern_contract_manager>(-0x7b7c, 0x10084a80, 0x10349178, person);
        detach<try_modern_contract_manager>(-0x7b7c, 0x10084b10, 0x10349188, person);
        detach<try_modern_national_teams>(-0x7a64, 0x102b8180, 0x10349198, person);
        detach<try_modern_staff_records>(-0x7b48, 0x10388cc0, 0x103491a8, person);
        detach<try_modern_staff_records>(-0x7b48, 0x10388df0, 0x103491b8, person);
        c.put8(person + 0x6b, 0);
        for (Word offset : {0x28, 0x2c, 0x30}) c.put8(keep(8, c.u32(person + offset)), 0);
        c.set({{3, person + 0x34}, {4, 1}, {5, 0}, {6, 1966}, {7, Word(-1)}});
        owned<try_modern_date>(0x107158a0, 0x103491f0);
        c.put16(person + 0x5c, 1966);
        c.put32(person + 0x20, 0);
        c.put32(person + 0x24, 0);
        invoke<0x1073f900>(0x10349214, {manager.base, person, Word(-1)});
    }
    bool managers() {
        if (!construct(objects::tactics, 7, 0x10348f40, 0x20ab) ||
            !construct(objects::humanManager, 8, 0x10349044, 0x20c0)) return false;
        // Walk the reserved tail backwards even when fewer than sixteen
        // managers are active. The callbacks may replace the staff table.
        keep(13, 0);
        do {
            const auto count = value(-0x7be4);
            const auto base = keep(4, value(-0x7be0));
            const auto person = keep(14, base + (count - c.r(13) - 1) * 0x70);
            const auto status = c.u8(person + 0x6b);
            c.compare(0, status, 5);
            if (status == 5) clearManager(person);
            keep(13, c.r(13) + 1);
            c.compare(0, c.r(13), 16);
        } while (c.r(13) < 16);
        return true;
    }
    bool records() {
        return construct(objects::scouts, 9, 0x10349294, 0x20fa) &&
               construct(objects::news, 10, 0x10349398, 0x210f) &&
               construct(objects::friendlies, 11, 0x1034949c, 0x2124) &&
               construct(objects::uefa, 12, 0x1034959c, 0x2139) &&
               construct(objects::conmebol, 13, 0x1034969c, 0x214e) &&
               construct(objects::staffRecords, 14, 0x1034979c, 0x2163) &&
               construct(objects::matchStats, 15, 0x103498a0, 0x2178) &&
               construct(objects::clubRecords, 16, 0x103499a8, 0x218d) &&
               construct(objects::playerStats, 17, 0x10349aac, 0x21a2) &&
               construct(objects::clubHistory, 18, 0x10349bb0, 0x21b7);
    }
    bool competitions() {
        return construct(objects::hostCountry, 19, 0x10349cb4, 0x21cc) &&
               construct(objects::discipline, 20, 0x10349db4, 0x21e1) &&
               construct(objects::awardManager, 21, 0x10349eb8, 0x21f6) &&
               construct(objects::fines, 22, 0x10349fbc, 0x220a) &&
               construct(objects::awol, 23, 0x1034a0c0, 0x221e) &&
               construct(objects::dispute, 24, 0x1034a1c4, 0x2232) &&
               construct(objects::notes, 25, 0x1034a2c8, 0x2245) &&
               construct(objects::injuryUnit, 26, 0x1034a3cc, 0x2259) &&
               construct(objects::nationalTeams, 27, 0x1034a4d0, 0x226e) &&
               construct(objects::virtualStaff, 28, 0x1034a5d4, 0x2283) &&
               construct(objects::stadium, 29, 0x1034a6d4, 0x2298) &&
               construct(objects::fixMan, 30, 0x1034a7d4, 0x22ad);
    }
    bool rebuild() {
        if (!stage(31, 0x1034a8e4)) return false;
        owned<try_modern_key_nation>(0x10191cd0, 0x1034a8e8);
        if (!flag(c.r(3))) return missing(31, 0x22c1, 0x1034a90c);
        if (!stage(32, 0x1034a9cc)) return false;
        owned<try_modern_setup>(0x10354cb0, 0x1034a9d0);
        if (!flag(c.r(3))) return missing(32, 0x22d5, 0x1034a9f4);
        if (!construct(objects::squadManager, 33, 0x1034aab4, 0x22ea) ||
            !construct(objects::postSquad, 34, 0x1034abb8, 0x22ff)) return false;
        invoke<0x104aae40>(0x1034ac50, {c.r(13)});
        return true;
    }
    bool personnel() {
        return construct(objects::finance, 35, 0x1034acc4, 0x2317) &&
               construct(objects::contractManager, 36, 0x1034adc8, 0x232c) &&
               construct(objects::transferManager, 37, 0x1034aecc, 0x2341) &&
               construct(objects::playerRegen, 38, 0x1034afd0, 0x2356) &&
               construct(objects::managerManager, 39, 0x1034b0d4, 0x236a) &&
               construct(objects::media, 40, 0x1034b1d8, 0x237f) &&
               construct(objects::fogOfWar, 41, 0x1034b2dc, 0x2394) &&
               construct(objects::officialsManager, 42, 0x1034b3e8, 0x23a9) &&
               construct(objects::simulatedStats, 43, 0x1034b4ec, 0x23be) &&
               construct(objects::weather, 44, 0x1034b5f0, 0x23d3) &&
               construct(objects::trainingManager, 45, 0x1034b6f0, 0x23e8);
    }
    bool finalizeServices() {
        if (!atLeast(0x1034b78c, 0x3e032)) {
            c.set({{13, 0}, {14, 0}});
            for (;;) {
                const auto count = std::int32_t(value(-0x7be4));
                c.compare(0, std::int32_t(c.r(14)), count);
                if (std::int32_t(c.r(14)) >= count) break;
                c.set(3, value(-0x7be0) + c.r(13));
                owned<try_modern_database>(0x100c2800, 0x1034b7b8);
                keep(13, c.r(13) + 0x70);
                keep(14, c.r(14) + 1);
            }
        }
        return construct(objects::finalOption, 46, 0x1034b844, 0x2403);
    }
    bool loadTables() {
        return extract() && header() && nations() && managers() && records() && competitions() && rebuild() &&
               personnel() && finalizeServices();
    }
};
} // namespace cm::aot::setup_start
