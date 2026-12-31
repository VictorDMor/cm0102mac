#pragma once
#include "identity.hpp"
#include "database_adapter.hpp"

namespace cm::aot::setup_start {
// Both routes back to a manager share the group check, schedule changes
// and screen callbacks. Only the entry form has an editable value.
template <bool Entry> struct ControlEvents : Identity {
    using Identity::Identity;
    static constexpr unsigned first = Entry ? 23 : 24;
    static constexpr Word frame = Entry ? 0x2c0 : 0x1f0;
    static constexpr Word close = Word(-9);
    Word staff{}, opened{}, closed{};

    Word inUse() {
        const auto buffer = c.sp() + (Entry ? 0x1c8 : 0x100);
        const Word back = Entry ? 0x1033c738 : 0x1033cd58;
        c.set({{3, staff}, {4, buffer}, {5, 200}, {6, 1}});
        owned<try_modern_database>(0x100caeb0, back);
        const auto paper = keep(first + 3, Word(std::int16_t(invoke<0x10355d30>(back + 8, {0}))));
        const auto ink = keep(first + 2, Word(std::int16_t(invoke<0x10355d30>(back + 0x14, {1}))));
        if constexpr (!Entry) message = c.toc(-0x7bb8);
        const auto body = keep(first + 1, invoke<0x10727890>(back + 0x28, {message, pool + 0x788, buffer}));
        const auto title = keep(first, invoke<0x10727890>(
            back + 0x38, {c.sp() + (Entry ? 0x100 : 0x38), pool + 0x6c0}));
        invoke<0x10355cf0>(back + 0x40);
        c.set({{4, title}, {5, body}, {6, 0}, {7, ink}, {8, paper}, {9, 59}});
        owned<try_modern_file_screens>(0x100f05a0, back + 0x5c);
        return handled;
    }
    bool matches(Word left, Word right, Word back) {
        const auto diff = invoke<0x1077dc90>(back, {left, right});
        c.compare(0, std::int32_t(diff), 0);
        return diff == 0;
    }
    bool accepted() {
        const auto input = keep(23, password(0x1033c7a8, true, staff));
        const auto stored = password(0x1033c7b8, false, staff);
        if (matches(stored, input, 0x1033c7c0)) return true;
        return matches(password(0x1033c7d4, true, staff), pool + 0x7b4, 0x1033c7dc);
    }
    Word retry() {
        keep(23, 0);
        c.put8(password(0x1033c7f4, true, staff), 0);
        const auto body = keep(24, invoke<0x10727890>(0x1033c804, {message, pool + 0x7d9}));
        const auto title = keep(23, invoke<0x10727890>(0x1033c814, {c.sp() + 0x38, pool + 0x7c6}));
        invoke<0x10355cf0>(0x1033c81c);
        c.set({{4, title}, {5, body}, {6, 0}, {7, Word(c.i16(c.toc(-0x7bc8)))},
               {8, Word(c.i16(c.toc(-0x7a80)))}, {9, 0}});
        owned<try_modern_file_screens>(0x100f05a0, 0x1033c848);
        return handled;
    }
    Word resumeManager() {
        c.set({{3, manager.base}, {4, staff}});
        owned<try_modern_screen_manager>(0x1073ffe0, Entry ? 0x1033c718 : 0x1033cd38);
        const auto group = std::int16_t(c.r(3));
        c.compare(0, group, -1);
        if (group >= 0) return inUse();
        if constexpr (Entry) {
            if (!accepted()) return retry();
        }
        c.set({{3, c.u32(humans)}, {4, 0}, {5, staff}});
        owned<try_modern_human_manager>(0x101492d0, Entry ? 0x1033c860 : 0x1033cdcc);
        c.set({{3, c.u32(humans)}, {4, 0}, {5, staff}});
        owned<try_modern_human_manager>(0x10147fd0, Entry ? 0x1033c870 : 0x1033cddc);
        // Both calls can change the active group. Read its key only now.
        const auto key = current() + 4;
        if (!present(c.u32(key))) {
            c.put32(key, staff);
            c.put32(manager.base + 0x2581b0, opened);
            c.put32(manager.base + 0x2581b4, closed);
        } else {
            c.set({{3, manager.base}, {4, opened}, {5, closed}, {6, staff}});
            owned<try_modern_screen_manager>(0x1073f860, Entry ? 0x1033c8b0 : 0x1033ce1c);
        }
        return close;
    }
    Word run() {
        save<first>();
        manager.base = load(30, -0x7bb0);
        const auto event = keep(first, c.r(3));
        humans = load(first + 3, -0x7a54);
        closed = load(first + 4, -0x63d8);
        opened = load(first + 5, -0x63d4);
        if constexpr (Entry) message = load(29, -0x7bb8);
        pool = load(31, -0x4e18);
        push(frame);
        if (flag(c.u8(manager.base + 0x2c5f))) {
            const auto pending = c.u32(manager.action());
            c.compare(0, std::int32_t(pending), 59);
            if (pending == 59) {
                c.put32(keep(4, manager.action()), 0);
                return close;
            }
        }
        staff = keep(first + 1, invoke<0x1073ef70>(Entry ? 0x1033c618 : 0x1033cc84, {manager.base, 0}));
        keep(first + 2, manager.base + 0x2c58);
        const auto display = c.u32(current() + 0x24);
        const auto index = std::int16_t(event);
        const auto row = display + 0xc0000 + Word(index) * 0x17c;
        const auto command = index == -1 ? 0 : std::int16_t(c.u32(row - 0x5794));
        const auto action = command ? command : c.i16(manager.fallback());
        // The generic menu sees r4 left by the control lookup.
        c.set(4, Entry ? (command ? row : manager.base + 0x260000) : display);
        if constexpr (Entry) {
            c.compare(0, action, 34);
            if (action == 34) return Word(-11);
        }
        c.compare(0, action, Entry ? 35 : 37);
        if (action == (Entry ? 35 : 37)) return close;
        c.compare(0, action, Entry ? 36 : 38);
        if (action == (Entry ? 36 : 38)) return resumeManager();
        const auto menu = invoke<0x102a54b0>(Entry ? 0x1033c8c0 : 0x1033ce2c, {event});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(Entry ? 0x1033c8d4 : 0x1033ce40, {event});
        carry(result | (0 - result), 31);
        return result;
    }
    void handle() { finish<first>(frame, run()); }
};
inline void handleManagerPassword(State& s, Port* port) {
    ControlEvents<true>(s, 0x1033c5b0, port).handle();
}
inline void handleResumeControl(State& s, Port* port) {
    ControlEvents<false>(s, 0x1033cc20, port).handle();
}
} // namespace cm::aot::setup_start
