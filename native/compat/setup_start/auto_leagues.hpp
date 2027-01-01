#pragma once
#include "quick_start.hpp"
#include "leagues.hpp"
#include "contract_screens_adapter.hpp"
#include "database_adapter.hpp"
#include "key_nation_adapter.hpp"

namespace cm::aot::setup_start {
struct AutoLeagues : Configuration {
    using Configuration::Configuration;
    Word nationCount{}, primary{}, descriptors{}, active{}, playable{}, nations{};
    Word line() const { return at(0x450); }
    Word dataFolder() const { return at(0x150); }
    Word config() const { return c.u32(preferences); }
    Word database(Word target, Word back, Word input) {
        c.set(3, input);
        owned<try_modern_database>(target, back);
        return c.r(3);
    }
    void fail(compat::AlertSite site, Word back) {
        alert(site, running);
        invoke<0x1076f7d0>(back, {Word(-1)});
    }
    void ensureNations(bool foreground) {
        if (present(c.u32(nations))) return;
        c.set({{3, dataFolder()}, {4, 1}});
        owned<try_modern_contract_screens>(0x1009ef90, foreground ? 0x10342228 : 0x103424b4);
        if (!flag(c.r(3))) {
            if (foreground) fail({0x17a5, 0xf0, 0x58, 0x10342248}, 0x10342288);
            else fail({0x17ee, 0xb0, 0x48, 0x103424d4}, 0x10342514);
        }
        invoke<0x1013feb0>(foreground ? 0x10342290 : 0x1034251c, {config()});
        c.set({{4, 0}, {5, 0}, {6, 0}});
        for (;;) {
            const auto total = c.u32(nationCount);
            c.compare(0, std::int32_t(c.r(6)), std::int32_t(total));
            if (std::int32_t(c.r(6)) >= std::int32_t(total)) break;
            const LeagueNation country{keep(3, c.u32(nations)) + c.r(5)};
            c.set({{5, c.r(5) + 0x128}, {6, c.r(6) + 1}});
            country.set(c, 0);
        }
        c.put32(active, 0);
        c.put32(playable, 0);
        if (foreground) c.put32(primary, 0);
        owned<try_modern_key_nation>(0x10190180, foreground ? 0x103422d8 : 0x1034255c);
        if (!flag(c.r(3))) {
            if (foreground) fail({0x17b9, 0xd0, 0x50, 0x103422f8}, 0x10342338);
            else fail({0x17ff, 0x90, 0x40, 0x1034257c}, 0x103425bc);
        }
    }

    // The switch tests the whole byte. Including lower divisions (bit 4)
    // prevents changing an existing selection between foreground and background.
    void select(LeagueNation country, bool foreground) {
        const auto old = keep(3, country.flags(c));
        const auto other = foreground ? LeagueNation::background : LeagueNation::playable;
        if (flag(old)) {
            c.compare(0, std::int8_t(old), other);
            if (old != other) return;
        }
        const auto settings = keep(3, config());
        const auto minimal = c.u32(settings + 4) & 2;
        record(minimal);
        const auto mode = foreground ? LeagueNation::playable : LeagueNation::background;
        country.set(c, mode | (minimal ? 0 : LeagueNation::lower));
        if (!old) {
            if (foreground) {
                const auto selected = keep(4, c.u32(active) + 1);
                const auto count = keep(3, c.u32(playable));
                c.put32(active, selected);
                c.put32(playable, count + 1);
            } else {
                c.put32(active, keep(3, c.u32(active)) + 1);
            }
        } else {
            c.put32(playable, keep(3, c.u32(playable)) + (foreground ? 1 : Word(-1)));
        }
    }
    void choosePrimary(Word nation, Word value) {
        database(0x100d4ee0, 0x10342424, nation);
        const auto length = keep(31, invoke<0x1077dbd0>(0x10342428));
        const auto name = database(0x100d4ee0, 0x10342434, nation);
        auto& s = c.s;
        c.set({{3, value}, {4, name}, {5, length}});
        service<0x1077dcd0, try_modern_string_core, string_core_entries>(
            0x10342444, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        c.compare(0, std::int32_t(c.r(3)), 0);
        if (c.r(3) && !flag(invoke<0x103559a0>(0x10342458, {nation, value}))) return;
        if (!present(c.u32(primary))) c.put32(primary, nation);
    }
    void leagues(bool foreground) {
        ensureNations(foreground);
        const unsigned index = foreground ? 16 : 17, offset = foreground ? 18 : 15;
        keep(index, 0);
        keep(offset, 0);
        do {
            const auto row = keep(3, descriptors + c.r(offset));
            const auto country = keep(foreground ? 15 : 18, c.u32(row));
            if (present(country) && present(c.u32(row + 8))) {
                const auto name = database(0x100d4ee0, foreground ? 0x10342368 : 0x103425e8, country);
                const auto value = keep(foreground ? 17 : 16, line() + 19);
                if (present(invoke<0x1077dda0>(foreground ? 0x10342378 : 0x103425f8, {value, name})) ||
                    flag(invoke<0x103559a0>(foreground ? 0x1034238c : 0x1034260c, {country, value}))) {
                    select({country}, foreground);
                    if (foreground) choosePrimary(country, value);
                }
            }
            keep(index, c.r(index) + 1);
            keep(offset, c.r(offset) + LeagueCall::stride);
            c.compare(0, c.r(index), LeagueCall::rows);
        } while (c.r(index) < LeagueCall::rows);
    }
};
} // namespace cm::aot::setup_start
