#pragma once
#include "status.hpp"
#include "holiday_return.hpp"
#include "profiling.hpp"
#include <optional>

namespace cm::aot::menubar {
struct Advance : Status {
    using Status::Status;
    using Result = std::optional<Word>;

    Word manager() { return c.u32(c.r(26)); }
    bool local() { return equal(keep(0, c.i16(directory() + selected())), 0); }
    bool news(Word offset, Word back) {
        const Word slot = load(3, -0x7bf0);
        const Word people = keep(13, directory() + 4);
        c.set(4, c.u32(people + offset));
        c.set(5, 1);
        if (!flag(invoke<0x102cd8b0>(back, {c.u32(slot)}))) return false;
        c.set(0, c.i16(active()));
        c.set(4, 0);
        c.set(0, c.r(0) * 704);
        invoke<0x102ce710>(back + 28, {c.u32(people + c.r(0))});
        return true;
    }
    bool belowLimit(Word result, Word limit) {
        c.set(4, limit);
        const Word bits = result ^ limit;
        carry(bits, 1);
        const Word half = keep(3, Int(bits) >> 1);
        const Word sign = keep(0, (half - (bits & limit)) >> 31);
        record(sign);
        return sign != 0;
    }
    Word proceed(Word base) {
        if (local() && belowLimit(invoke<0x1073afc0>(base + 28, {0}), 25)) {
            invoke<0x10147fd0>(base + 72, {manager(), 0, 0});
            invoke<0x10340d40>(base + 80, {3});
            return -4;
        }
        if (local() && belowLimit(invoke<0x1073b0b0>(base + 112), 2)) {
            invoke<0x10147fd0>(base + 156, {manager(), 0, 0});
            invoke<0x103410b0>(base + 164, {3});
            return -4;
        }
        if (base == 0x102a6e08) CM_PROFILE_EVENT("Continue accepted");
        return -5;
    }
    Result countdown() {
        if (!present(current()) || !flag(keep(0, c.u8(current() + 245)))) return {};
        invoke<0x1077f900>(0x102a5e7c, {at(100)});
        c.set(3, c.i16(active()));
        const Word now = keep(0, c.u32(at(100)));
        c.set(3, c.r(3) * 704);
        const Word owner = keep(4, directory() + c.r(3));
        const Word then = keep(3, c.u32(owner + 40));
        c.set(4, owner + 40);
        const Int elapsed = keep(16, now - then);
        c.compare(0, elapsed, 5);
        if (elapsed > 5) {
            c.set({{3, Word(-1)}, {0, 0}});
            c.put32(owner + 40, -1);
            c.put8(current() + 245, 0);
            const Word i = keep(0, c.i16(active()));
            const Word offset = keep(4, i * 704);
            c.set(3, directory() + offset);
            if (equal(keep(0, c.i16(c.r(3) + 20)), 0) && news(offset, 0x102a5edc)) return -4;
            return proceed(0x102a5f00);
        }
        const Word shown = keep(0, c.u32(current() + 248));
        if (!equal(shown, elapsed)) {
            c.set(5, 5 - Word(elapsed));
            c.s.wr<1>(guest::reg::xer_ca, Word(elapsed) <= 5);
            invoke<0x1077b720>(0x102a5fd0, {text(), pool() + 213});
            invoke<0x10741da0>(0x102a5fe0, {directory(), button(), text()});
            redraw(0x102a5ff0);
            c.put32(current() + 248, c.r(16));
        }
        return {};
    }
    bool vacant() {
        if (!flag(keep(0, c.u8(load(3, -0x745c))))) return false;
        if (present(keep(0, c.u32(directory() + 0x2c64)))) {
            const Int players = keep(0, std::int16_t(invoke<0x107435c0>(0x102a6134, {directory()})));
            c.compare(0, players, 1);
            if (players <= 1 || !local()) return false;
        }
        invoke<0x1077f900>(0x102a615c, {at(104)});
        if (flag(keep(0, c.u8(load(3, -0x7bac))))) {
            c.put32(c.r(2) - 0x38e4, keep(0, c.u32(at(104))));
        }
        const Word start = keep(3, c.u32(c.r(2) - 0x38e4));
        const Int now = keep(4, c.u32(at(104)));
        const Int threshold = keep(0, start + 5);
        c.compare(0, now, threshold);
        return now >= threshold;
    }
    Result idle() {
        if (auto result = countdown()) return result;
        c.set(0, c.i16(active()));
        const Word people = keep(16, directory() + 4);
        c.set(3, directory());
        const Word offset = keep(0, c.r(0) * 704);
        if (flag(invoke<0x1073fdf0>(0x102a600c, {directory(), c.u32(people + offset)}))) return {};
        if (present(keep(0, c.u32(people + selected())))) {
            if (!flag(invoke<0x10147e70>(0x102a6034, {manager(), 0}))) return {};
            const Word last = invoke<0x10148bf0>(0x102a6048, {manager(), 0});
            if (!holiday_return::pause(c.s)) c.set(16, last + 2000);
            const Int now = invoke<0x10746a30>(0x102a6050);
            c.compare(0, now, c.r(16));
            if (now >= Int(c.r(16))) return proceed(0x102a6058);
        } else if (vacant()) return proceed(0x102a6188);
        return {};
    }
    void stamp(Word back) {
        const Word now = invoke<0x10746a30>(back);
        c.set(4, now);
        invoke<0x10148d50>(back + 16, {manager(), now, 0});
    }
    Result process() {
        if (current() && !flag(keep(0, c.u8(directory() + 0x2c5f)))) {
            if (equal(keep(0, c.u8(current())), 2)) {
                if (leave()) return -4;
                if (leaveButton()) return -11;
                clock();
            }
            alerts();
        }
        if (equal(keep(0, id()), -1)) {
            if (auto result = idle()) return result;
        } else {
            const Word slot = keep(3, directory() + selected());
            if (present(keep(0, c.u32(slot + 4))) && flag(invoke<0x10147e70>(0x102a6260, {manager(), 0})))
                stamp(0x102a626c);
        }
        const Word match = invoke<0x1029a680>(0x102a6284, {event()});
        if (!equal(match, 0)) return match;
        return {};
    }
};
} // namespace cm::aot::menubar
