#pragma once
#include "auto_manager.hpp"

namespace cm::aot::setup_start {
struct Automatic : AutoManager {
    using AutoManager::AutoManager;
    Word quickName() const { return c.u32(at(0x8cc)); }

    bool ready() {
        for (const auto key : {active, playable}) {
            const auto count = std::int32_t(c.u32(key));
            c.compare(0, count, 0);
            if (count <= 0) return false;
        }
        const auto nation = keep(3, c.u32(primary));
        if (!present(nation)) return false;
        const auto foreground = LeagueNation{nation}.flags(c) & LeagueNation::playable;
        record(foreground);
        return foreground != 0;
    }
    void saveQuickStart() {
        const auto directory = resolve(pool + 2, pool + 0x130, 0x10342960);
        const auto output = at(0x350);
        invoke<0x10739b40>(0x10342978, {output, 0, directory, quickName(), pool + 0x13d});
        invoke<0x1034ba30>(0x10342984, {output, 23});
        invoke<0x1034dea0>(0x1034298c, {1});
    }
    bool process() {
        const auto temp = resolve(pool + 0x1101, pool + 0x130, 0x10341fb0);
        invoke<0x1077dbf0>(0x10341fbc, {at(0x250), temp});
        const auto data = resolve(pool + 0x1aa, pool + 0x130, 0x10341fc8);
        invoke<0x1077dbf0>(0x10341fd4, {dataFolder(), data});
        if (!present(path)) {
            alert({0x176e, 0x130, 0x68, 0x10341ff4}, running);
            return false;
        }
        const auto file = keep(13, open(0x10342040));
        if (!file) {
            alert({0x1776, 0x110, 0x60, 0x10342060}, running);
            return false;
        }
        while (readLine(file, line(), 0x1034287c)) processLine();
        close(file, 0x1034288c);
        if (!ready()) return false;

        const bool quick = quickName() != 0;
        keep(6, 1);
        const auto creating = load(5, -0x743c);
        const auto automatic = load(4, -0x62d0);
        c.put8(creating, 1);
        c.put8(automatic, 1);
        if (!flag(invoke<0x10343630>(0x103428e8, {quick})))
            fail({0x186d, 0x70, 0x38, 0x10342908}, 0x10342948);
        if (!present(quickName())) return addManager();
        saveQuickStart();
        return true;
    }
    void run() {
        save<13>();
        pool = load(30, -0x4e18);
        path = keep(13, c.r(3));
        salt = load(14, -0x7b90);
        cursor = load(19, -0x7b84);
        keep(3, pool + 0x1101);
        languages = load(20, -0x62cc);
        nationCount = load(21, -0x7b04);
        primary = load(22, -0x64c4);
        descriptors = load(23, -0x7b44);
        active = load(24, -0x62b8);
        playable = load(25, -0x62b4);
        nations = load(26, -0x7b98);
        preferences = load(27, -0x7ac8);
        running = load(28, -0x7bac);
        message = load(29, -0x7ba8);
        push(0x8b0);
        c.put32(at(0x8cc), c.r(4));
        c.put8(holiday(), 0);
        finish<13>(0x8b0, process());
    }
};
inline void runAutoSetup(State& s, Port* port) { Automatic(s, 0x10341f50, port).run(); }
} // namespace cm::aot::setup_start
