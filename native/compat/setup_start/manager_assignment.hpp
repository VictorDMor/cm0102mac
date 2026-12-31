#pragma once
#include "identity.hpp"
#include "manager_slots.hpp"
#include "club_records_adapter.hpp"
#include "match_day_adapter.hpp"

namespace cm::aot::setup_start {
struct ManagerAssignment : Identity {
    using Identity::Identity;

    Word restoreManagers() {
        save<22>();
        humans = load(25, -0x7a54);
        bool prompt = keep(24, 0);
        ManagerSlots slots;
        slots.count = load(26, -0x7be4);
        slots.table = load(27, -0x7be0);
        const auto closed = load(28, -0x63d8);
        const auto opened = load(29, -0x63d4);
        manager.base = load(30, -0x7bb0);
        const auto host = load(31, -0x62b0);
        push(0x60);
        for (Word i = 0; i < ManagerSlots::capacity; ++i) {
            keep(23, i);
            const auto count = c.u32(slots.count);
            const auto base = keep(4, c.u32(slots.table));
            const auto staff = keep(22, ManagerSlots::address(base, count, i));
            if (c.u8(staff + 0x6b) != 1) continue;
            if (!hasPassword(0x10354f14, staff) && !flag(c.u8(host))) {
                assignManager(staff, opened, closed, 0x10354f9c);
                continue;
            }
            c.set({{3, c.u32(humans)}, {4, staff}});
            owned<try_modern_human_manager>(0x10147e70, 0x10354f38);
            if (flag(c.r(3))) {
                prompt = true;
                keep(24, 1);
            } else {
                c.set({{3, c.u32(humans)}, {4, 1}, {5, staff}});
                owned<try_modern_human_manager>(0x101492d0, 0x10354f50);
            }
        }
        // The holiday calls above update the shared total.
        const auto holidays = c.u32(c.u32(humans) + 8);
        c.compare(0, std::int32_t(holidays), 0);
        return prompt || holidays;
    }
    void open() {
        save<32>();
        spill(31);
        humans = load(4, -0x7a54);
        save_link();
        const auto handler = load(5, -0x4e24);
        allocate_frame(0x40);
        manager.base = load(31, -0x7bb0);
        const auto records = keep(6, c.u32(humans));
        const auto builder = load(4, -0x4e20);
        if (c.i32(records + 8) > 0 || c.i32(records + 12) > 0) {
            managerList(builder, handler, 0x10355240);
        } else if (flag(c.u8(load(6, -0x745c)))) {
            c.set({{3, 0}, {4, 0}, {5, 0}, {6, 0}, {7, 0}});
            owned<try_modern_club_records>(0x1001d410, 0x10355430);
            invoke<0x10339920>(0x10355434);
        } else if (!c.i16(current())) {
            invoke<0x10339920>(0x10355414);
        } else {
            const auto group = std::int16_t(c.r(3));
            const auto count = keep(3, manager.base + Word(group) * 2) + 0x2c38;
            if (c.i16(count) != 1) {
                invoke<0x10339920>(0x1035540c);
            } else if (flag(c.u8(load(3, -0x62ac)))) {
                managerList(builder, handler, 0x10355310);
            } else {
                managerList(builder, handler, 0x10355394);
                invoke<0x10339920>(0x10355404);
            }
        }
        restore<31>(0x40);
    }
    void close() {
        save<32>();
        spill(31);
        manager.base = load(3, -0x7bb0);
        save_link();
        humans = load(31, -0x7a54);
        allocate_frame(0x40);
        const auto group = keep(3, current());
        const auto staff = keep(4, c.u32(group + 4));
        if (present(staff)) {
            const auto type = keep(3, c.u8(staff + 0x6b));
            if (!type || type == 5) {
                c.put8(staff + 0x6b, 0);
            } else if (present(keep(3, c.u32(humans)))) {
                // Both services resolve the current manager themselves.
                c.set(4, 0);
                owned<try_modern_human_manager>(0x10147e70, 0x103554b8);
                if (!flag(c.r(3))) {
                    c.set({{3, c.u32(humans)}, {4, 1}, {5, 0}});
                    owned<try_modern_human_manager>(0x10147fd0, 0x103554d0);
                }
            }
        }
        owned<try_modern_match_day>(0x101cea10, 0x103554d4);
        restore<31>(0x40);
    }
};
inline void restoreManagers(State& s, Port* port) {
    ManagerAssignment call(s, 0x10354eb0, port);
    call.finish<22>(0x60, call.restoreManagers());
}
inline void managerGroupOpened(State& s, Port* port) { ManagerAssignment(s, 0x103551f0, port).open(); }
inline void managerGroupClosed(State& s, Port* port) { ManagerAssignment(s, 0x10355450, port).close(); }
inline void editingManager(State& s, Port* port) {
    Identity call(s, 0x103557e0, port);
    auto& c = call.c;
    call.manager.base = c.toc(-0x7bb0);
    const auto staff = c.u32(call.current() + 4);
    bool editing = false;
    if (call.present(staff)) {
        const auto type = c.u8(staff + 0x6b);
        c.compare(0, type, 5);
        editing = type == 5;
    }
    c.set(3, editing);
    c.finish();
}
} // namespace cm::aot::setup_start
