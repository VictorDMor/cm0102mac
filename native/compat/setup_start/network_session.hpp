#pragma once
#include "network_menu.hpp"
#include "network_adapter.hpp"

namespace cm::aot::setup_start {
struct SessionStart : NetworkScreen {
    using NetworkScreen::NetworkScreen;
    Word paper{}, warning{};

    Word fail(bool join) {
        if (present(c.u32(c.toc(-0x7b5c)))) invoke<0x1034dea0>(0x10355124, {0});
        const Word back = join ? 0x1035518c : 0x1035513c;
        const auto text = keep(27, invoke<0x10727890>(back, {message, pool + (join ? 0x25da : 0x2589), nameBuffer}));
        const auto title = keep(26, invoke<0x10727890>(
            back + 16, {c.sp() + 0x60, pool + (join ? 0x25cb : 0x2578)}));
        invoke<0x10355cf0>(back + 24);
        c.set({{4, title}, {5, text}, {6, 0}, {7, Word(c.i16(ink))}, {8, Word(c.i16(paper))}, {9, 0}});
        owned<try_modern_file_screens>(0x100f05a0, back + 60);
        return handled;
    }
    Word run() {
        save<24>();
        nameBuffer = keep(27, c.r(4));
        record(nameBuffer);
        paper = load(28, -0x7a80);
        ink = load(29, -0x7bc8);
        const auto mode = keep(26, c.r(3));
        message = load(30, -0x7bb8);
        manager.base = load(24, -0x7bb0);
        warning = load(25, -0x7ba8);
        pool = load(31, -0x4e18);
        push(0x150);
        if (!nameBuffer) {
            compat::source_alert(*this, pool, warning, {0x33dc, 0x40, 0x38, 0x1035502c}, {13, 23, 36});
            c.put8(load(4, -0x7bac), 0);
            return 0;
        }
        const bool join = (mode & 255) != 0;
        record(mode & 255);
        invoke<0x10727890>(join ? 0x10355094 : 0x10355084, {message, pool + (join ? 0x255f : 0x2545)});
        invoke<0x10743120>(0x103550ac, {manager.base, message, 0, 0, Word(-1)});
        c.put8(manager.base + 0x2c5e, !join);
        const auto slots = flag(c.u8(manager.base + 0x2c5e)) ? 16u : 1u;
        c.set({{3, manager.base + 0x12d6b0}, {4, slots}});
        owned<try_modern_display>(0x10718e20, 0x103550e0);
        if (present(keep(3, session()))) {
            c.set({{4, mode}, {5, nameBuffer}});
            owned<try_modern_network>(0x1073a2a0, 0x10355100);
            if (flag(c.r(3))) return 0;
        }
        return fail(join);
    }
};
inline void connectSession(State& s, Port* port) {
    SessionStart call(s, 0x10354fe0, port);
    call.finish<24>(0x150, call.run());
}
} // namespace cm::aot::setup_start
