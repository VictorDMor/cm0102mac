#pragma once
#include "identity.hpp"
#include "database_adapter.hpp"
#include "display_adapter.hpp"
#include "fog_of_war_adapter.hpp"
#include "gui_utils_adapter.hpp"
#include "match_day_adapter.hpp"

namespace cm::aot::setup_start {
inline void openClubConfirmation(State& s, Port* port) {
    Launch call(s, 0x1033bd50, port);
    auto& c = call.c;
    call.save<32>();
    call.spill(31);
    call.manager.base = call.load(31, -0x7bb0);
    call.spill(30);
    const auto club = call.keep(30, c.r(3));
    call.push(0x40);
    if (call.flag(call.invoke<0x1073e4b0>(0x1033bd88, {call.manager.base, c.toc(-0x4e9c), c.toc(-0x4ea0), 0, 0, 0})))
        call.history(0, club, 0x1033bda4);
    call.restore<30>(0x40);
}

struct ClubConfirmation : Identity {
    using Identity::Identity;
    Word ink{}, style{};
    void button(Word panel, bool yes) {
        invoke<0x10727890>(yes ? 0x1033bf78 : 0x1033bf2c, {message, pool + (yes ? 0x239 : 0x23d)});
        c.put32(c.sp() + 0x38, c.u16(ink));
        c.put32(c.sp() + 0x3c, message);
        c.put32(c.sp() + 0x40, yes ? 33 : 32);
        c.put32(c.sp() + 0x44, 0);
        invoke<0x107444e0>(yes ? 0x1033bfb8 : 0x1033bf6c, {manager.base, panel, yes, 0, 48, c.u16(style), 12, 3});
    }
    void build() {
        save<24>();
        manager.base = load(30, -0x7bb0);
        ink = load(27, -0x7bc8);
        style = load(28, -0x7bc4);
        message = load(29, -0x7bb8);
        pool = load(31, -0x4e18);
        push(0x70);
        c.put16(c.sp() + 0x48, c.u16(c.r(2) - 0x38a0));
        const auto club = keep(25, invoke<0x1073ef70>(0x1033bdf8, {manager.base, 0}));
        keep(24, manager.base + 0x2c58);
        const auto screen = current();
        const auto staff = keep(26, c.u32(screen + 4));
        invoke<0x10713050>(0x1033be1c, {club, 0, 0, screen});
        c.set({{3, staff}, {4, message}, {5, 2000}, {6, 1}});
        owned<try_modern_database>(0x100caeb0, 0x1033be30);
        const auto highlight = keep(26, invoke<0x10355d30>(0x1033be38, {1}));
        const auto normal = invoke<0x10355d30>(0x1033be44, {0});
        invoke<0x10744250>(0x1033be58, {manager.base, normal, highlight, message});
        invoke<0x102a1070>(0x1033be64, {4, 0});
        invoke<0x10727890>(0x1033be70, {message, pool + 0x68a});
        invoke<0x107442f0>(0x1033be7c, {manager.base, message});
        const Word grammar = c.i8(club + 0x242);
        invoke<0x10727890>(0x1033be98, {message, pool + 0x699, grammar, grammar, club + 0x1ee});
        c.put32(c.sp() + 0x38, c.u16(ink));
        c.put32(c.sp() + 0x3c, message);
        c.put32(c.sp() + 0x40, 0);
        c.set({{3, 110}, {4, 145}, {5, 780}, {6, 535}, {7, 2}, {8, 0}, {9, 16}, {10, 4}});
        owned<try_modern_gui_utils>(0x1074a350, 0x1033bed0);
        c.put32(c.sp() + 0x38, 0);
        c.put32(c.sp() + 0x3c, 1);
        c.put32(c.sp() + 0x40, 0);
        c.put32(c.sp() + 0x44, Word(-1));
        c.set({{3, c.u32(current() + 0x24)}, {4, 100}, {5, 555}, {6, 790}, {7, 590}, {8, 2}, {9, c.sp() + 0x48}, {10, 1}});
        owned<try_modern_display>(0x107198c0, 0x1033bf1c);
        const auto panel = keep(25, c.r(3));
        button(panel, false);
        button(panel, true);
        finish<24>(0x70, c.r(3));
    }
};
inline void buildClubConfirmation(State& s, Port* port) {
    ClubConfirmation(s, 0x1033bdc0, port).build();
}

struct ConfirmationEvent : Identity {
    using Identity::Identity;
    Word warning(Word club, bool occupied) {
        const auto name = c.sp() + 0x1c8;
        if (occupied) {
            c.set({{3, c.u32(club + 0x90)}, {4, name}, {5, 200}, {6, 1}});
            owned<try_modern_database>(0x100caeb0, 0x1033c108);
        }
        const auto paper = keep(occupied ? 26 : 27, Word(std::int16_t(invoke<0x10355d30>(
            occupied ? 0x1033c110 : 0x1033c1a8, {0}))));
        const auto ink = keep(30, Word(std::int16_t(invoke<0x10355d30>(occupied ? 0x1033c11c : 0x1033c1b4, {1}))));
        // Warnings use the short club name and its own grammatical form.
        const Word grammar = c.i8(club + 0x23b);
        if (occupied) c.set(8, club + 0x221);
        const auto body = keep(occupied ? 28 : 29, invoke<0x10727890>(occupied ? 0x1033c140 : 0x1033c1d4,
            {message, pool + (occupied ? 0x6d3 : 0x721), grammar, grammar, occupied ? name : club + 0x221}));
        const auto title = keep(occupied ? 27 : 28, invoke<0x10727890>(occupied ? 0x1033c150 : 0x1033c1e4,
            {c.sp() + (occupied ? 0x100 : 0x38), pool + (occupied ? 0x6c0 : 0x710)}));
        invoke<0x10355cf0>(occupied ? 0x1033c158 : 0x1033c1ec);
        c.set({{4, title}, {5, body}, {6, 0}, {7, ink}, {8, paper}, {9, occupied ? 59u : 0u}});
        owned<try_modern_file_screens>(0x100f05a0, occupied ? 0x1033c174 : 0x1033c208);
        return handled;
    }
    Word accept(Word screen) {
        const auto staff = keep(26, c.u32(screen + 4));
        const auto club = keep(28, invoke<0x1073ef70>(0x1033c0d4, {manager.base, 0}));
        c.set({{4, 1}, {5, 1}, {6, 0}, {7, 0}});
        owned<try_modern_human_manager>(0x1014c2e0, 0x1033c0ec);
        if (flag(c.r(3))) return warning(club, true);
        const auto queue = keep(3, c.u32(c.toc(-0x7420)));
        if (present(queue)) {
            c.set({{4, club}, {5, 0}});
            owned<try_modern_match_day>(0x101cd250, 0x1033c198);
            if (flag(c.r(3))) return warning(club, false);
        }
        c.put8(staff + 0x6b, 1);
        c.set({{3, staff}, {4, club}});
        owned<try_modern_setup_start>(0x103414d0, 0x1033c224);
        if (flag(c.u8(load(3, -0x797c)))) {
            c.set({{3, c.u32(c.toc(-0x7978))}, {4, staff}});
            owned<try_modern_fog_of_war>(0x106fda80, 0x1033c244);
        }
        c.put32(manager.path(), 0);
        return Word(-10);
    }
    Word run() {
        save<26>();
        manager.base = load(30, -0x7bb0);
        const auto event = keep(28, c.r(3));
        message = load(29, -0x7bb8);
        pool = load(31, -0x4e18);
        push(0x2b0);
        if (flag(c.u8(manager.base + 0x2c5f))) {
            const auto pending = c.u32(manager.action());
            c.compare(0, std::int32_t(pending), 59);
            if (pending == 59) {
                c.put32(keep(4, manager.action()), 0);
                return Word(-2);
            }
        }
        const auto offset = keep(5, slot() * 0x2c0);
        const auto screen = manager.base + offset;
        const auto dialog = keep(4, c.u32(screen + 0x24));
        const auto index = std::int16_t(event);
        const auto control = index == -1 ? 0 : std::int16_t(c.u32(dialog + 0xba86c + Word(index) * 0x17c));
        const auto action = control ? control : c.i16(manager.fallback());
        c.compare(0, action, 32);
        if (action == 32) return Word(-2);
        c.compare(0, action, 33);
        if (action == 33) return accept(screen);
        const auto menu = invoke<0x102a54b0>(0x1033c260, {event});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(0x1033c274, {event});
        carry(result | (0 - result), 31);
        return result;
    }
};
inline void confirmClub(State& s, Port* port) {
    ConfirmationEvent call(s, 0x1033bfd0, port);
    call.finish<26>(0x2b0, call.run());
}
} // namespace cm::aot::setup_start
