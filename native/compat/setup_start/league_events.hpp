#pragma once
#include "leagues.hpp"

namespace cm::aot::setup_start {
struct LeagueEvents : LeagueCall {
    using LeagueCall::LeagueCall;
    static constexpr Word redraw = Word(-11);
    Word event{}, nations{}, count{}, total{}, primary{}, options{}, checkLimit{}, firstOption{}, secondOption{};
    void begin() {
        save<17>();
        nations = load(24, -0x7b98);
        event = keep(30, c.r(3));
        count = load(23, -0x7b04);
        primary = load(31, -0x64c4);
        descriptors = load(27, -0x7b44);
        total = load(28, -0x62b8);
        active = load(29, -0x62b4);
        secondOption = load(18, -0x797c);
        firstOption = load(19, -0x6318);
        checkLimit = load(21, -0x741c);
        text = load(22, -0x7bb8);
        manager.base = load(26, -0x7bb0);
        options = load(20, -0x7410);
        message = load(17, -0x7ba8);
        pool = load(25, -0x4e18);
        push(0x1e0);
    }
    void selectIfFirst(Word nation) {
        if (!present(c.u32(primary))) c.put32(primary, nation);
    }
    void selectAll() {
        for (Word i = 0; i < rows; ++i) {
            const auto row = descriptors + i * stride;
            LeagueNation nation{keep(6, c.u32(row))};
            if (!present(nation.at) || !present(c.u32(row + 8))) continue;
            const Word bits = nation.flags(c);
            if (!flag(bits)) {
                const auto next = keep(4, c.u32(total) + 1);
                const Word playable = c.u32(active);
                c.put32(total, next);
                c.put32(active, playable + 1);
            } else if (test(bits & LeagueNation::background)) {
                c.put32(active, c.u32(active) + 1);
                nation.set(c, nation.flags(c) - 1);
            } else
                continue;
            nation.set(c, nation.flags(c) | LeagueNation::playable);
            selectIfFirst(nation.at);
        }
        ctr(0);
        c.set(5, rows * stride);
    }
    void clearAll() {
        Word i = 0;
        for (;; ++i) {
            const auto limit = c.i32(count);
            c.compare(0, std::int32_t(i), limit);
            if (std::int32_t(i) >= limit) break;
            LeagueNation{c.u32(nations) + i * 0x128}.set(c, 0);
        }
        c.set({{4, 0}, {5, i * 0x128}, {6, i}});
        c.put32(total, 0);
        c.put32(active, 0);
        c.put32(primary, 0);
    }
    enum Action : int { all = 10, clear = 11, name = 12, play = 13, background = 14, lower = 56 };
    struct LimitSite {
        Word memory, overrideBack, title, buffer;
    };
    bool allowed(LimitSite site) {
        const auto selected = keep(18, c.u32(total));
        const auto limit = capacity(site.memory, 19);
        if (present(invoke<0x1077dda0>(site.overrideBack, {options, pool + 0x1b3})) || !flag(c.u8(checkLimit)))
            return flag(1);
        c.compare(0, std::int32_t(selected), std::int32_t(limit));
        if (std::int32_t(selected) < std::int32_t(limit)) return flag(1);
        const Word title = c.sp() + site.buffer;
        invoke<0x10727890>(site.title, {title, pool + 0x1c1});
        invoke<0x10727890>(site.title + 12, {text, pool + 0x1d3});
        invoke<0x10769b60>(site.title + 28, {title, text, 0});
        return flag(0);
    }
    // Removing by name or by the Play button accepts any playable nation.
    // Switching to background instead requires the exact value 2, skipping
    // a playable replacement with its optional divisions enabled (6).
    void replacePrimary(Word nation, Action action) {
        const auto current = c.u32(primary);
        c.compare_logical(0, nation, current);
        if (nation != current) return;
        c.put32(primary, 0);
        const unsigned counter = action == name ? 4 : 5;
        for (Word i = 0;; ++i) {
            c.set(counter, i);
            c.compare(0, std::int32_t(i), rows);
            if (i == rows || present(c.u32(primary))) break;
            const auto candidate = c.u32(descriptors + i * stride);
            if (action != name) c.set(4, candidate);
            if (!present(candidate)) continue;
            const auto bits = LeagueNation{candidate}.flags(c);
            if (action == background ? bits == LeagueNation::playable : (bits & LeagueNation::playable) != 0)
                c.put32(primary, candidate);
        }
    }
    void change(LeagueNation nation, Action action) {
        const Word flags = nation.flags(c);
        if (!flag(flags)) {
            const LimitSite site = action == name    ? LimitSite{0x10336af0, 0x10336b20, 0x10336b58, 0x150}
                                   : action == lower ? LimitSite{0x10336cc4, 0x10336cf4, 0x10336d2c, 0x100}
                                   : action == play  ? LimitSite{0x10336e38, 0x10336e68, 0x10336ea0, 0xb0}
                                                     : LimitSite{0x10337044, 0x10337074, 0x103370ac, 0x60};
            if (!allowed(site)) return;
            if (action == background) {
                c.put32(total, c.u32(total) + 1);
                nation.set(c, LeagueNation::background);
                return;
            }
            if (action == lower) nation.set(c, LeagueNation::playable);
            const auto next = keep(4, c.u32(total) + 1);
            const auto nextActive = c.u32(active) + 1;
            const auto old = action == lower ? c.u32(primary) : 0;
            c.put32(total, next);
            c.put32(active, nextActive);
            if (action != lower) {
                nation.set(c, LeagueNation::playable);
                selectIfFirst(nation.at);
                return;
            }
            if (!present(old)) c.put32(primary, nation.at);
        }
        if (action == lower) {
            const auto value = nation.flags(c);
            test(value & LeagueNation::lower);
            nation.set(c, value ^ LeagueNation::lower);
        } else if (action == name) {
            c.put32(total, c.u32(total) - 1);
            if (test(nation.flags(c) & LeagueNation::playable)) c.put32(active, c.u32(active) - 1);
            nation.set(c, 0);
            replacePrimary(nation.at, action);
        } else if (action == play) {
            if (test(flags & LeagueNation::playable)) {
                const auto remaining = keep(5, c.u32(total) - 1);
                const auto prior = keep(4, c.u32(active));
                c.put32(total, remaining);
                c.put32(active, prior - 1);
                nation.set(c, 0);
                replacePrimary(nation.at, action);
            } else {
                c.put32(active, c.u32(active) + 1);
                nation.set(c, nation.flags(c) & ~LeagueNation::background);
                nation.set(c, nation.flags(c) | LeagueNation::playable);
                selectIfFirst(nation.at);
            }
        } else if (test(flags & LeagueNation::background)) {
            c.put32(total, c.u32(total) - 1);
            nation.set(c, 0);
        } else {
            c.put32(active, c.u32(active) - 1);
            nation.set(c, nation.flags(c) & ~LeagueNation::playable);
            nation.set(c, nation.flags(c) | LeagueNation::background);
            replacePrimary(nation.at, action);
        }
    }
    Word proceed() {
        const auto mode = keep(3, c.toc(-0x745c));
        if (flag(c.u8(mode))) return Word(-3);
        const auto playable = c.i32(active);
        c.compare(0, playable, 0);
        if (!playable) return 0;
        c.compare(0, playable, 1);
        if (playable > 1) {
            owned<try_modern_setup_start>(0x10337360, 0x10337220);
            return handled;
        }
        quick = c.toc(-0x743c);
        c.put8(quick, 1);
        if (!flag(invoke<0x10343630>(0x1033723c, {0, quick}))) {
            const Word disk = keep(3, c.toc(-0x63cc));
            if (flag(c.u8(disk))) {
                invoke<0x10340d40>(0x1033725c, {0});
                return handled;
            }
            const Word memory = keep(3, c.toc(-0x63d0));
            if (flag(c.u8(memory))) {
                invoke<0x103410b0>(0x1033727c, {0});
                return handled;
            }
            compat::source_alert(*this, pool, message, {0x725, 0x40, 0x38, 0x1033729c}, {13, 23, 36});
            const Word running = c.toc(-0x7bac);
            c.put8(running, 0);
            invoke<0x1076f7d0>(0x103372e0, {Word(-1), running});
        }
        const Word redirect = keep(3, c.toc(-0x62b0));
        if (flag(c.u8(redirect))) {
            const Word result = invoke<0x10354fe0>(0x103372fc, {0, c.toc(-0x4e1c)});
            c.compare(0, std::int32_t(result), 0);
            if (result) return result;
        }
        invoke<0x10338a90>(0x1033730c);
        invoke<0x10339920>(0x10337310);
        return handled;
    }
    Word run() {
        begin();
        if (!present(c.u32(nations))) return Word(-2);
        const auto index = std::int16_t(event);
        if (index != -1) {
            const auto area = std::int16_t(invoke<0x1073ef70>(0x10336768, {manager.base, 1}));
            const Word scroll = invoke<0x10743510>(0x10336774, {manager.base, Word(area)});
            history(0, scroll, 0x10336788);
        }
        const auto screen = keep(3, display());
        const auto control = screen + 0xba864 + Word(index) * 0x17c;
        const int id = index == -1 ? 0 : std::int16_t(c.u32(control + 8));
        const auto source = id ? control + 0x579c : manager.base + 0x260000;
        c.set(4, source);
        const int action = id ? id : c.i16(manager.fallback());
        c.compare(0, action, action);
        switch (action) {
        case all:
            selectAll();
            break;
        case clear:
            clearAll();
            break;
        case 57:
        case 58:
            c.put8(firstOption, action == 57);
            break;
        case 59:
        case 60:
            c.put8(secondOption, action == 59);
            break;
        case name:
        case lower:
        case play:
        case background: {
            const Word nation = keep(17, index == -1 ? 0 : c.u32(control + 0x48));
            c.set(3, action == name || action == lower ? control + 0x579c : c.u8(nation + 0x120));
            change({nation}, Action(action));
            break;
        }
        case -3:
            return proceed();
        default: {
            const Word menu = invoke<0x102a54b0>(0x10337320, {event});
            c.compare(0, std::int32_t(menu), 0);
            if (menu) return menu;
            const auto result = invoke<0x102a83a0>(0x10337334, {event});
            carry(result | (0 - result), 31);
            return result;
        }
        }
        return redraw;
    }
};
inline void handleLeagueEvent(State& s, Port* port) {
    LeagueEvents call(s, 0x103366f0, port);
    call.finish<17>(0x1e0, call.run());
}
} // namespace cm::aot::setup_start
