#pragma once
#include "network_menu.hpp"
#include "compat/network/session_layout.hpp"
#include "memory_primitives_adapter.hpp"
#include "tcpip_adapter.hpp"

namespace cm::aot::setup_start {
struct GameList : NetworkScreen {
    using NetworkScreen::NetworkScreen;
    Word names{}, panel{};

    void open() {
        save<32>();
        spill(31);
        manager.base = load(31, -0x7bb0);
        push(0x40);
        if (flag(invoke<0x1073e4b0>(0x10338330, {manager.base, c.toc(-0x4e68), c.toc(-0x4e6c), 0, 0, 0}))) {
            history(0, 0, 0x1033834c);
            c.put8(load(3, -0x4e1c), 0);
        }
        restore<31>(0x40);
    }
    void refresh(Word base, Word back) {
        const network::Session host{base};
        c.put16(host.count(), 0);
        const auto request = pool + 0x319;
        const auto length = invoke<0x1077dbd0>(back, {request});
        c.set({{3, base}, {4, request}, {5, length + 1}, {6, network::gamePort}, {7, 0}, {8, 0}, {9, 0}});
        owned<try_modern_tcpip>(0x10745960, back + 0x24);
    }
    void controls() {
        invoke<0x10727890>(0x1033846c, {message, pool + 0x341});
        extra({1, c.u16(ink), message, 21, 0});
        invoke<0x10744430>(0x103384b8, {manager.base, 655, 145, 780, 165, 48, c.u16(c.toc(-0x7bc4)), 12});
        keep(22, manager.base + 0x2c58);
        keep(21, manager.base + 0x24);
        extra({0, 2, 0, Word(-1)});
        c.set({{3, display()}, {4, 190}, {5, 195}, {6, 700}, {7, 231}, {8, 2}, {9, c.sp() + 0x68}, {10, 1}});
        owned<try_modern_display>(0x107198c0, 0x10338508);
        const auto editor = keep(24, c.r(3));
        invoke<0x10727890>(0x10338518, {message, pool + 0x349});
        extra({c.u16(ink), message});
        invoke<0x107445a0>(0x10338548, {manager.base, editor, 0, 0, 1, 0, 12, 3});
        keep(28, 0);
        extra({1, 0, 0, 1, 3, c.u16(c.toc(-0x7bd8)), nameBuffer, 50, 22, 0, editor});
        c.set({{3, display()}, {4, 24}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 1}, {10, 0}});
        owned<try_modern_display>(0x10719740, 0x103385bc);
        extra({0, 1, 0, Word(-1)});
        c.set({{3, display()}, {4, 190}, {5, 234}, {6, 700}, {7, 510}, {8, 1}, {9, 0}, {10, 6}});
        owned<try_modern_display>(0x107198c0, 0x10338604);
        panel = keep(22, c.r(3));
    }
    Word copyNames() {
        const network::Session host{keep(4, session())};
        if (!present(host.base)) {
            // Without a session the original skips both assignments
            // and uses the signed low half of the caller's r20.
            return Word(std::int16_t(c.r(20)));
        }
        if (!present(names)) return 0;
        const auto count = keep(20, Word(c.i16(host.count())));
        c.set({{3, names}, {4, host.name(0)}, {5, 10 * network::fieldBytes}});
        auto& s = c.s;
        service<0x10739ef0, try_modern_memory_primitives, memory_primitives_entries>(
            0x10338638, s.memory_primitives_original, s.memory_primitives_entry_original,
            s.memory_primitives_original_resume, s.memory_primitives_observer);
        return count;
    }
    void rows() {
        Word row = keep(24, 0);
        const auto count = keep(20, copyNames());
        keep(28, 0);
        keep(23, 0);
        keep(21, 23);
        for (; std::int32_t(row) < std::int32_t(count); ++row) {
            const auto name = names + row * network::fieldBytes;
            extra({c.u16(ink), name, 23, name});
            invoke<0x107444e0>(0x10338690, {manager.base, panel, 0, row, 34, c.u16(style), 12, 4});
            keep(24, row + 1);
            keep(23, (row + 1) * network::fieldBytes);
            keep(28, row + 1);
        }
        history(0, count, 0x103386b8);
        keep(20, 0);
        for (; row < 6; ++row) {
            extra({c.u16(ink), 0});
            invoke<0x107445a0>(0x103386f0, {manager.base, panel, 0, row, 34, c.u16(style), 12, 4});
            keep(24, row + 1);
        }
    }
    void build() {
        save<20>();
        manager.base = load(29, -0x7bb0);
        names = load(25, -0x4e70);
        style = load(26, -0x7bdc);
        keep(23, manager.base + 0x2c64);
        ink = load(27, -0x7bc8);
        message = load(28, -0x7bb8);
        nameBuffer = load(30, -0x4e1c);
        pool = load(31, -0x4e18);
        push(0xa0);
        const auto previous = session();
        c.put16(c.sp() + 0x68, keep(3, c.u16(c.r(2) - 0x38b4)));
        if (!present(previous)) {
            connect(0x103383c4);
            const auto created = keep(21, session());
            if (present(created)) refresh(created, 0x103383e4);
        }
        heading(0x1033840c, 22, 21, 0x32d);
        controls();
        rows();
        nameNavigation(20, 0x10338704);
        finish<20>(0xa0, c.r(3));
    }

    Word join() {
        if (!present(invoke<0x1077dbd0>(0x1033896c, {nameBuffer}))) return Word(-11);
        const auto error = keep(25, invoke<0x10354fe0>(0x10338988, {1, nameBuffer}));
        record(error);
        if (error) {
            const auto host = keep(24, session());
            if (present(host)) refresh(host, 0x103389b0);
            return error;
        }
        invoke<0x1073da60>(0x103389e4, {manager.base});
        invoke<0x1073c5a0>(0x103389ec, {manager.base});
        invoke<0x1073f4e0>(0x103389f4, {manager.base});
        return Word(-2);
    }
    Word event() {
        save<24>();
        manager.base = load(29, -0x7bb0);
        const auto input = keep(25, c.r(3));
        nameBuffer = load(30, -0x4e1c);
        keep(27, manager.base + 0x24);
        pool = load(31, -0x4e18);
        keep(28, manager.base + 0x2c58);
        push(0x60);
        if (selection(input, display()).action == 21) {
            const auto host = keep(24, session());
            if (present(host)) refresh(host, 0x103387e8);
        }
        keep(26, manager.base + 0x2c64);
        const network::Session host{session()};
        const auto count = keep(24, host.base ? Word(c.i16(host.count())) : 0);
        const auto old = std::int16_t(invoke<0x1073ef70>(0x10338838, {manager.base, 0}));
        c.compare(0, std::int32_t(count), old);
        if (std::int32_t(count) != old) return Word(-11);

        // The history query can switch displays or change a fallback.
        const auto table = display();
        const auto [action, source] = selection(input, table);
        keep(4, source);
        c.compare(0, action, 22);
        if (action == 22) return Word(-11);
        c.compare(0, action, 23);
        if (action == 23) {
            const auto index = std::int16_t(input);
            const auto label = index == -1 ? 0 : table + 0xba8dc + Word(index) * 0x17c;
            invoke<0x1077dbf0>(0x10338918, {nameBuffer, label});
            return Word(-11);
        }
        c.compare(0, action, -3);
        if (action == -3) return join();
        c.compare(0, action, -2);
        if (action == -2) invoke<0x1073f4e0>(0x10338a48, {manager.base});
        return generic(input, 0x10338a50);
    }
};
inline void openGameList(State& s, Port* port) { GameList(s, 0x10338300, port).open(); }
inline void buildGameList(State& s, Port* port) { GameList(s, 0x10338370, port).build(); }
inline void handleGameList(State& s, Port* port) {
    GameList call(s, 0x10338750, port);
    call.finish<24>(0x60, call.event());
}
} // namespace cm::aot::setup_start
