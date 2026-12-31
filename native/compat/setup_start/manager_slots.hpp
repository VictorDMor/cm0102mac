#pragma once
#include "launch.hpp"

namespace cm::aot::setup_start {
// New managers reserve a slot with type 5. Only type 1 is an established
// human. All three scans start at the last staff record and walk backwards.
struct ManagerSlots {
    static constexpr Word capacity = 16;
    Word table{}, count{};
    static Word address(Word base, Word total, Word index) { return base + (total - index - 1) * 0x70; }
};

struct ManagerSearch : Launch {
    using Launch::Launch;
    Word missing(compat::AlertSite site) {
        compat::source_alert(*this, pool, message, site, {13, 23, 36});
        c.put8(keep(4, c.toc(-0x7bac)), 0);
        return 0;
    }
    Word find() {
        save<32>();
        spill(31);
        const auto table = load(3, -0x7be0);
        spill(30);
        const auto count = load(4, -0x7be4);
        save_link();
        message = load(30, -0x7ba8);
        allocate_frame(0x70);
        pool = load(31, -0x4e18);
        const auto staff = keep(5, c.u32(table));
        if (!present(staff)) return missing({0x3475, 0x40, 0x38, 0x10355538});
        const auto total = keep(4, c.u32(count));
        for (Word i = 0; i < ManagerSlots::capacity; ++i) {
            // The guest iterates in two groups of eight.
            c.s.wr<4>(guest::reg::ctr, 2 - i / 8);
            c.set(6, i);
            const auto candidate = ManagerSlots::address(staff, total, i);
            if (!flag(c.u8(candidate + 0x6b))) return candidate;
        }
        c.s.wr<4>(guest::reg::ctr, 0);
        c.set(6, ManagerSlots::capacity);
        return 0;
    }
    Word count() {
        save<26>();
        ManagerSlots slots;
        slots.table = load(27, -0x7be0);
        const auto disabledOnly = keep(31, c.r(3));
        slots.count = load(26, -0x7be4);
        manager.base = load(28, -0x7bb0);
        message = load(29, -0x7ba8);
        pool = load(30, -0x4e18);
        push(0x80);
        if (!present(c.u32(slots.table))) return missing({0x349a, 0x40, 0x38, 0x1035572c});
        Word found = keep(29, 0);
        Word i = 0;
        for (; i < ManagerSlots::capacity; ++i) {
            keep(30, i);
            // A group lookup can change either global before the next iteration.
            const auto total = c.u32(slots.count);
            const auto candidate = keep(4, ManagerSlots::address(c.u32(slots.table), total, i));
            const auto type = c.u8(candidate + 0x6b);
            c.compare(0, type, 1);
            if (type == 1 && (!flag(disabledOnly) || flag(invoke<0x1073fdf0>(0x103557ac, {manager.base, candidate}))))
                keep(29, ++found);
        }
        c.compare(0, i, ManagerSlots::capacity);
        return found;
    }
};
inline void freeManagerSlot(State& s, Port* port) {
    ManagerSearch call(s, 0x103554f0, port);
    call.restore<30>(0x70, call.find());
}
inline void countManagers(State& s, Port* port) {
    ManagerSearch call(s, 0x103556e0, port);
    call.finish<26>(0x80, call.count());
}
} // namespace cm::aot::setup_start
