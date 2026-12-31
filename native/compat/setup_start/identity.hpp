#pragma once
#include "launch.hpp"
#include "date_adapter.hpp"
#include "file_screens_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "localization_lookup_adapter.hpp"

namespace cm::aot::setup_start {
struct Identity : Launch {
    using Launch::Launch;
    Word humans{};
    Word slot() const { return Word(c.i16(manager.base + 0x2c58)); }
    Word current() const { return manager.base + slot() * 0x2c0; }

    // The first manager goes directly into the current slot. Queue any
    // additional manager through the screen manager's group protocol.
    void assignManager(Word staff, Word opened, Word closed, Word back) {
        const auto key = current() + 4;
        if (!present(c.u32(key))) {
            c.put32(key, staff);
            c.put32(manager.base + 0x2581b0, opened);
            c.put32(manager.base + 0x2581b4, closed);
        } else {
            c.set({{3, manager.base}, {4, opened}, {5, closed}, {6, staff}});
            owned<try_modern_screen_manager>(0x1073f860, back);
        }
    }

    // While entering the name, the two temporary human-record buffers
    // hold the password and its confirmation. The names live on the staff.
    Word password(Word back, bool confirmation = false, Word staff = 0) {
        c.set({{3, c.u32(humans)}, {4, staff}});
        owned<try_modern_human_manager>(confirmation ? 0x10149010 : 0x10148eb0, back);
        return c.r(3);
    }
    bool hasPassword(Word back, Word staff = 0) {
        password(back, false, staff);
        return present(invoke<0x1077dbd0>(back + 4));
    }
};

struct IdentityStart : Identity {
    using Identity::Identity;
    // Unlike league selection, the second language has its own nation
    // and an unknown language silently uses the first nation's ID.
    bool nationality(Word staff, Word english, Word nations, Word caller) {
        owned<try_modern_localization_lookup>(0x10727880, 0x103399ac);
        const auto language = keep(0, Word(std::int8_t(c.r(3))));
        c.compare_logical(0, language, 10);
        Word id = english;
        if (language <= 10) {
            const auto table = load(3, -0x4e7c);
            const auto target = keep(3, c.u32(table + keep(0, language * 4)));
            c.s.wr<4>(guest::reg::ctr, target);
            if (target != 0x103399cc && target != 0x10339afc) {
                constexpr std::array slots{-0x7a20, -0x7a00, -0x7af4, -0x7a14, -0x7a18,
                                           -0x750c, -0x7a28, -0x7504, -0x79fc, -0x7514};
                const Word delta = target - 0x103399e4;
                if (delta % 28 || delta / 28 >= slots.size()) {
                    resume(target, caller);
                    return false;
                }
                id = c.toc(slots[delta / 28]);
                keep(4, c.u32(nations));
            }
        }
        c.put32(staff + 0xc, c.u32(nations) + c.u32(id) * 0x128);
        return true;
    }
    void run() {
        const auto caller = c.lr();
        save<27>();
        manager.base = load(31, -0x7bb0);
        const auto english = load(28, -0x7a10);
        const auto records = keep(27, manager.base + 4);
        const auto nations = load(30, -0x7b98);
        keep(29, manager.base + 0x2c58);
        push(0x50);
        if (!present(c.u32(current() + 4))) {
            const auto staff = keep(29, invoke<0x103554f0>(0x1033995c));
            c.put32(records + slot() * 0x2c0, staff);
            for (Word field : {0x28, 0x2c, 0x30})
                c.put8(keep(8, c.u32(staff + field)), 0);
            c.set({{3, staff + 0x34}, {4, 1}, {5, 0}, {6, 1966}, {7, Word(-1)}});
            owned<try_modern_date>(0x107158a0, 0x103399a0);
            c.put16(staff + 0x5c, 1966);
            if (!nationality(staff, english, nations, caller)) return;
            c.put32(staff + 0x20, 0);
            c.put32(staff + 0x24, 0);
            c.put8(staff + 0x6b, 5);
            c.set({{3, c.u32(c.toc(-0x7a54))}, {4, staff}, {5, 0}});
            owned<try_modern_human_manager>(0x10145fd0, 0x10339b34);
        }
        if (flag(invoke<0x1073e4b0>(0x10339b50, {manager.base, c.toc(-0x4e74), c.toc(-0x4e78), 1, 0, 0})))
            history(0, 0, 0x10339b6c);
        finish<27>(0x50, c.r(3));
    }
};
inline void openIdentity(State& s, Port* port) {
    IdentityStart(s, 0x10339920, port).run();
}

inline void openNationality(State& s, Port* port) {
    Launch call(s, 0x1033a6e0, port);
    auto& c = call.c;
    call.save<32>();
    call.spill(31);
    call.manager.base = call.load(31, -0x7bb0);
    call.push(0x40);
    if (call.flag(
            call.invoke<0x1073e4b0>(0x1033a710, {call.manager.base, c.toc(-0x4e80), c.toc(-0x4e84), 0, 0, 0})))
        for (Word i = 0; i < 4; ++i)
            call.history(i, i == 2, 0x1033a72c + 20 * i);
    call.restore<31>(0x40);
}

struct IdentityEvents : Identity {
    using Identity::Identity;
    Word paper{}, ink{};
    Word warning(Word back, Word title, Word detail, Word offset = 0x100) {
        const auto body = keep(26, invoke<0x10727890>(back, {message, pool + detail}));
        const auto heading = keep(25, invoke<0x10727890>(back + 0x10, {c.sp() + offset, pool + title}));
        invoke<0x10355cf0>(back + 0x18);
        c.set({{4, heading}, {5, body}, {6, 0}, {7, Word(c.i16(ink))}, {8, Word(c.i16(paper))}, {9, 0}});
        owned<try_modern_file_screens>(0x100f05a0, back + 0x3c);
        return handled;
    }
    Word advance(Word staff) {
        keep(5, staff);
        const auto first = keep(4, c.u8(c.u32(staff + 0x28)));
        const auto last = c.u8(c.u32(staff + 0x2c));
        if (!first && !last) return warning(0x1033a4c4, 0x550, 0x560);
        if (!first) return warning(0x1033a518, 0x58e, 0x5a2);
        if (!last) return warning(0x1033a574, 0x5c3, 0x5d8);
        if (hasPassword(0x1033a5c4)) {
            const auto other = keep(25, password(0x1033a5dc, true));
            const auto value = password(0x1033a5ec);
            const auto difference = invoke<0x1077dc90>(0x1033a5f4, {value, other});
            c.compare(0, std::int32_t(difference), 0);
            if (difference) {
                keep(25, 0);
                c.put8(password(0x1033a60c), 0);
                c.put8(password(0x1033a620, true), 0);
                history(0, 2, 0x1033a638);
                return warning(0x1033a644, 0x5fa, 0x610, 0x38);
            }
        }
        invoke<0x1033a6e0>(0x1033a68c);
        return handled;
    }
    Word cancel(Word staff) {
        c.set({{5, 0}, {6, manager.base + 4}});
        c.put8(staff + 0x6b, 0);
        const auto index = keep(4, slot());
        const auto depth = c.i16(manager.base + 0x2c38 + index * 2);
        c.compare(0, depth, 1);
        const auto at = manager.base + 4 + index * 0x2c0;
        if (depth <= 1) {
            c.put32(at, 0);
            return Word(-9);
        }
        invoke<0x1073f900>(0x1033a41c, {manager.base, c.u32(at), Word(-1)});
        return 0;
    }
    Word run() {
        save<25>();
        manager.base = load(30, -0x7bb0);
        const Word event = keep(25, c.r(3));
        humans = load(26, -0x7a54);
        paper = load(27, -0x7a80);
        ink = load(28, -0x7bc8);
        message = load(29, -0x7bb8);
        pool = load(31, -0x4e18);
        push(0x1f0);
        const auto screen = current();
        const auto dialog = c.u32(screen + 0x24);
        const auto index = std::int16_t(event);
        c.set(4, manager.base + 0x2c58);
        if (index != -1) c.set(6, dialog + 0xc0000);
        const auto id = index == -1 ? 0 : std::int16_t(c.u32(dialog + 0xba86c + Word(index) * 0x17c));
        const auto action = keep(5, Word(id ? id : c.i16(manager.fallback())));
        c.compare(0, std::int32_t(action), 26);
        if (action == 26) {
            keep(25, 0);
            c.put8(password(0x1033a364, true), 0);
            if (hasPassword(0x1033a374)) history(0, 3, 0x1033a394);
            return Word(-11);
        }
        c.compare(0, std::int32_t(action), 27);
        if (action == 27) return cancel(c.u32(screen + 4));
        c.set(4, index == -1 ? Word(-1) : Word(index) * 0x17c);
        c.compare(0, std::int32_t(action), -3);
        if (action == Word(-3)) return advance(c.u32(screen + 4));
        const auto menu = invoke<0x102a54b0>(0x1033a69c, {event});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(0x1033a6b0, {event});
        carry(result | (0 - result), 31);
        return result;
    }
};
inline void handleIdentityEvent(State& s, Port* port) {
    IdentityEvents call(s, 0x1033a2d0, port);
    call.finish<25>(0x1f0, call.run());
}
} // namespace cm::aot::setup_start
