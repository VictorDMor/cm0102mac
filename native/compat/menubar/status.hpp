#pragma once
#include "commands.hpp"

namespace cm::aot::menubar {
struct Status : AutoSave {
    using AutoSave::AutoSave;
    Word button() { return c.i16(current() + 218); }
    Word alert() { return c.i16(current() + 222); }
    bool state(Word code) { return equal(keep(0, c.u8(current() + 220)), code); }
    void setButton(Word back, Word mode, Word style, Word command) {
        invoke<0x10740620>(back, {directory(), button(), mode});
        invoke<0x10741450>(back + 16, {directory(), button(), style});
        invoke<0x10741da0>(back + 32, {directory(), button(), text()});
        invoke<0x10742100>(back + 48, {directory(), button(), command});
        redraw(back + 64);
        c.put8(current() + 220, keep(0, mode == 1 ? 2 : command == 0x418 ? 3 : 1));
    }
    bool matchAvailable() {
        const Word slot = load(3, -0x7420);
        const Word live = keep(3, c.u32(slot));
        if (!present(live)) return false;
        const Word match = keep(3, c.u32(live + 56));
        if (!present(match)) return false;
        const Int mode = keep(0, std::int8_t(keep(0, c.u8(match + 104))));
        return !equal(mode, 2) && !equal(mode, 8) && !present(keep(0, c.u32(current() + 236)));
    }
    bool leaveButton() {
        if (matchAvailable()) {
            if (!state(3)) {
                format(0x102a57dc, text(), 0xa5);
                setButton(0x102a57ec, 2, 12, 0x418);
            }
        } else if (flag(invoke<0x103557e0>(0x102a583c)) ||
                   (flag(invoke<0x1073ec00>(0x102a584c, {directory()})) &&
                    !flag(invoke<0x1073ecd0>(0x102a585c, {directory()}))) ||
                   present(keep(0, c.u32(current() + 4)))) {
            if (!state(2)) {
                format(0x102a5960, text(), 0xc7);
                setButton(0x102a5970, 1, 44, 0);
            }
        } else if (!state(1)) {
            const Word offset = selected();
            c.set(3, directory());
            c.set(4, directory() + offset);
            c.set(4, c.u32(c.r(4) + 4));
            if (flag(invoke<0x1073fdf0>(0x102a5894))) {
                format(0x102a58a8, text(), 0xb3);
                invoke<0x10740e10>(0x102a58b8, {directory(), button(), 0x1061});
            } else {
                if (state(3)) return true;
                format(0x102a58dc, text(), 0xc7);
                invoke<0x10740e10>(0x102a58ec, {directory(), button(), 0x1021});
            }
            setButton(0x102a58fc, 2, 12, 0x3e8);
        }
        return false;
    }
    void update(Word back) {
        const Word comparison = invoke<0x1077dc90>(back, {current() + 18, text()});
        if (equal(comparison, 0)) return;
        invoke<0x10741da0>(back + 24, {directory(), Word(c.i16(current() + 16)), text()});
        redraw(back + 40);
        invoke<0x1077dbf0>(back + 52, {current() + 18, text()});
    }
    bool progress() {
        const Word slot = load(3, -0x7420);
        const Word live = keep(5, c.u32(slot));
        if (!present(live)) return false;
        const Word total = keep(0, c.u32(live + 36));
        if (!equal(total, 0)) {
            c.set(3, c.u32(live + 40));
            c.set(3, c.r(3) * 100);
            c.set(3, divide_signed<4>(c.r(3), total));
        } else c.set(3, 0);
        const Int percent = keep(3, std::int8_t(c.r(3)));
        c.compare(0, percent, 100);
        if (percent >= 100) return false;
        load(3, -0x6430);
        c.set(3, c.u8(c.r(3)));
        const Word enabled = keep(3, std::int8_t(c.r(3)));
        record(enabled);
        if (!enabled) return false;
        c.compare(0, total, 0);
        c.set({{3, text()}, {4, pool() + 92}});
        if (total) {
            c.set(5, c.u32(live + 40));
            c.set(5, c.r(5) * 100);
            c.set(0, divide_signed<4>(c.r(5), total));
        } else c.set(0, 0);
        c.set(5, std::int8_t(c.r(0)));
        invoke<0x10727890>(0x102a5a64);
        update(0x102a5a70);
        return true;
    }
    void clock() {
        const Int tick = invoke<0x10746a30>(0x102a59bc);
        const Int due = keep(0, c.u32(current() + 12));
        c.compare(0, tick, due);
        if (tick < due) return;
        const Word old = keep(0, c.u8(current() + 8));
        c.set(0, 1 - old);
        c.s.wr<1>(guest::reg::xer_ca, old <= 1);
        c.put8(current() + 8, c.r(0));
        const Word now = invoke<0x10746a30>(0x102a59d8);
        c.put32(current() + 12, keep(0, now + 1000));
        const Word phase = keep(4, c.u8(current() + 8));
        if (equal(phase, 1) && progress()) return;
        const bool score = equal(keep(0, std::int8_t(phase)), 1) ||
                           mask(keep(0, c.u32(keep(3, c.u32(options())) + 4)), 0x10000);
        if (score && present(keep(4, c.u32(current() + 236)))) {
            const Word second = keep(5, c.u32(c.r(4) + 36));
            c.set(3, text());
            const Word first = keep(6, c.u32(c.r(4) + 32));
            c.set(4, pool() + 121);
            c.set(7, c.u8(second + 571));
            c.set(10, second + 545);
            c.set(5, c.u8(first + 571));
            c.set({{9, first + 545}, {7, Word(std::int8_t(c.r(7)))}, {5, Word(std::int8_t(c.r(5)))}});
            c.set({{6, c.r(5)}, {8, c.r(7)}});
            invoke<0x10727890>(0x102a5b04);
            update(0x102a5b10);
        } else {
            load(6, -0x79ec);
            c.set({{3, date()}, {4, text()}, {5, 2000}});
            c.set(6, c.u8(c.r(6)));
            invoke<0x10716130>(0x102a5b60);
            update(0x102a5b6c);
        }
    }
    void notify(Word back, Word label, Word command) {
        invoke<0x10741a80>(back);
        invoke<0x10741da0>(back + 16, {directory(), alert(), label});
        invoke<0x10742100>(back + 32, {directory(), alert(), command});
        redraw(back + 48);
    }
    void message(Word mode, Word offset, Word command, Word back) {
        if (equal(keep(0, c.u8(current() + 224)), mode)) return;
        format(back - 16, text(), offset);
        c.set(4, alert());
        c.set(3, directory());
        c.set(5, c.u16(c.r(16)));
        notify(back, text(), command);
        c.set({{3, mode}, {0, 0}});
        c.put8(current() + 224, mode);
        c.put32(current() + 228, 0);
        c.put32(current() + 232, 0);
    }
    void waiting() {
        if (equal(c.r(0), 3)) {
            c.set(0, c.u32(current() + 228));
            if (equal(c.r(16), c.r(0))) {
                c.set(0, c.u32(current() + 232));
                if (equal(c.r(17), c.r(0))) return;
            }
        }
        if (equal(c.r(17), 2)) format(0x102a5d84, text(), 0x502);
        else invoke<0x10727890>(0x102a5d9c, {text(), pool() + 0x511, c.r(16), c.r(17)});
        const Word color = load(5, -0x7bd0);
        c.set(3, directory());
        c.set(4, alert());
        c.set(5, c.u16(color));
        notify(0x102a5db0, text(), 0x3fc);
        c.put8(current() + 224, keep(0, 3));
        c.put32(current() + 228, c.r(16));
        c.put32(current() + 232, c.r(17));
    }
    void alerts() {
        c.set(0, c.i16(active()));
        const Word local = keep(17, directory() + 20);
        const Word offset = keep(4, c.r(0) * 704);
        if (equal(keep(0, c.i16(local + offset)), 0)) {
            const Word news = keep(3, c.u32(load(3, -0x7bf0)));
            if (present(news)) {
                c.set({{4, directory() + offset}, {5, 0}});
                c.set(4, c.u32(c.r(4) + 4));
                if (positive(invoke<0x102cd440>(0x102a5bd8)) && !equal(keep(0, c.u8(current())), 3))
                    return message(1, 0x4e7, 0x3e9, 0x102a5c14);
            }
        }
        const Word owner = selected();
        c.set(3, directory() + owner);
        const Word person = keep(3, c.u32(c.r(3) + 4));
        if (present(person)) {
            const Word limit = load(4, -0x7be4);
            c.set(3, c.u32(person));
            c.set(4, c.u32(limit));
            const Word dirty = load(5, -0x63b8);
            c.set(3, c.r(3) - c.r(4));
            c.set(3, c.r(3) + 16);
            c.set(3, std::int16_t(c.r(3)));
            c.set(3, c.u8(dirty + c.r(3)));
            const Word changed = keep(3, std::int8_t(c.r(3)));
            record(changed);
            if (changed && !equal(keep(3, c.u8(current())), 3))
                return message(2, 0x4f5, 0x421, 0x102a5cd0);
        }
        if (equal(keep(0, c.i16(local + owner)), 0)) {
            const Word count = keep(16, invoke<0x103556e0>(0x102a5d2c, {1}));
            record(count);
            if (Int(count) > 0 && !equal(keep(0, c.u8(current())), 3)) {
                const Word which = invoke<0x103556e0>(0x102a5d48, {0});
                c.set(0, c.u8(current() + 224));
                c.set(17, which);
                return waiting();
            }
        }
        if (flag(keep(0, c.u8(current() + 224)))) {
            const Word color = load(5, -0x7bd4);
            c.set(3, directory());
            c.set(4, alert());
            c.set(5, c.u16(color));
            notify(0x102a5e14, pool() + 0x2a1, 0);
            c.set(0, 0);
            c.put8(current() + 224, 0);
            c.put32(current() + 228, 0);
            c.put32(current() + 232, 0);
        }
    }
};
} // namespace cm::aot::menubar
