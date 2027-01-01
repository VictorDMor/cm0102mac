#pragma once
#include "navigation.hpp"

namespace cm::aot::award_screens {
constexpr Word handled = Word(-4), refresh = Word(-11), closeBallot = Word(-9);

struct Action : Navigation {
    using Navigation::Navigation;
    Word input{};
    Control controls{};

    Word index() {
        const Word value = keep(0, std::int16_t(input));
        c.compare(0, Int(value), -1);
        return value;
    }
    // The pending command can also supply an action for a valid control
    // whose own action is zero. Each test reads it again.
    bool matches(Word value, unsigned scratch) {
        const Word i = index();
        if (i != Word(-1)) {
            c.set(0, i * 0x17c);
            c.set(scratch, controls.display + 0xc0000 + c.r(0));
            c.set(0, c.u32(controls.command(i)));
        } else c.set(0, 0);
        record(keep(0, std::int16_t(c.r(0))));
        if (!c.r(0)) {
            c.set(scratch, manager.base + 0x260000);
            c.set(0, c.i16(manager.command()));
        }
        c.set(0, std::int16_t(c.r(0)));
        c.compare(0, Int(c.r(0)), Int(value));
        return c.r(0) == value;
    }
    Word item(unsigned destination) {
        const Word i = index();
        if (i == Word(-1)) return keep(destination, 0);
        c.set(0, i * 0x17c);
        c.set(3, controls.display + 0xc0000 + c.r(0));
        return keep(destination, c.u32(controls.item(i)));
    }

    Word menu(Word first) {
        const Word value = invoke<0x102a54b0>(first, {input});
        c.compare(0, Int(value), 0);
        if (!value) {
            const Word result = invoke<0x102a83a0>(first + 0x14, {input});
            const Word sign = result | (0u - result);
            carry(sign, 31);
            c.set(0, Word(Int(sign) >> 31));
        }
        return c.r(3);
    }

    Word historySelection(Award current) {
        if (matches(1, 5)) {
            const Award link{item(3)};
            const Word subject = keep(27, c.u32(link.subject()));
            present(subject);
            history(subject, 0x100021d4, true);
            return handled;
        }
        if (matches(2, 5)) {
            setValue(0, item(5), 0x10002294);
            return refresh;
        }
        if (matches(3, 4)) {
            invoke<0x100025b0>(0x100022e4, {current.base});
            return handled;
        }
        // Known award kinds each have a dedicated handler. The original
        // leaves the incoming r28 untouched for any other signed kind.
        c.set(3, c.u8(current.kind()));
        const auto kind = keep(0, std::int8_t(c.r(3)));
        c.compare(0, Int(kind), 1);
        if (kind == 1) keep(28, invoke<0x10002390>(0x10002304, {input}));
        else {
            c.compare(0, Int(kind), 2);
            if (kind == 2) keep(28, invoke<0x100023a0>(0x1000231c, {input}));
            else {
                record(kind);
                if (!kind) keep(28, invoke<0x100023b0>(0x10002334, {input}));
            }
        }
        c.compare(0, Int(c.r(28)), 0);
        return c.r(28) ? c.r(28) : menu(0x10002350);
    }

    void ballot(Word awards, Award current, Word selected, Word back) {
        // This stages the selection while the staff screen is open.
        // It does not record a vote here.
        c.set(4, manager.base + c.r(5));
        c.set(3, c.u32(awards));
        c.set(4, c.u32(c.r(4) + 4));
        c.set(5, selected);
        c.set(6, c.u32(current.category()));
        c.set(7, c.u32(current.number()));
        invoke<0x10437850>(back);
    }
};

inline void historyAction(State& s, Port* port) {
    Action f(s, 0x100020b0, port);
    auto& c = f.c;
    f.save<27>();
    f.manager.base = f.load(29, -0x7bb0);
    f.input = f.keep(27, c.r(3));
    f.error = f.load(30, -0x7ba8);
    c.set(4, 0);
    f.pool = f.load(31, -0x5a10);
    c.set(3, f.manager.base);
    f.push(0x80);
    const Award current{f.invoke<0x1073ef70>(0x100020dc)};
    c.set(4, c.i16(f.manager.active()));
    f.index();
    c.set(4, f.manager.slot(c.r(4)));
    f.controls.display = f.keep(4, c.u32(c.r(4) + 0x24));
    f.finish<27>(0x80, f.historySelection(current));
}

inline void changeTeam(State& s, Port* port) {
    Action f(s, 0x100023b0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    f.manager.base = f.load(31, -0x7bb0);
    c.set(4, 1);
    f.spill(30);
    f.input = f.keep(30, c.r(3));
    c.set(3, f.manager.base);
    f.push(0x40);
    const Word page = f.invoke<0x1073ef70>(0x100023d8);
    c.set(4, c.i16(f.manager.active()));
    f.index();
    c.set(5, page);
    c.set(3, f.manager.slot(c.r(4)));
    f.controls.display = f.keep(4, c.u32(c.r(3) + 0x24));
    Word answer = refresh;
    if (f.matches(4, 3)) f.setValue(1, page + 1, 0x10002444);
    else if (f.matches(5, 3)) f.setValue(1, page - 1, 0x100024a4);
    else answer = 0;
    f.restore<30>(0x40, answer);
}

inline void nomineeAction(State& s, Port* port) {
    Action f(s, 0x10002c70, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    f.manager.base = f.load(31, -0x7bb0);
    c.set(4, 0);
    f.spill(30);
    const Word awards = f.load(30, -0x7bb4);
    f.spill(29);
    f.input = f.keep(29, c.r(3));
    c.set(3, f.manager.base);
    f.push(0x50);
    f.invoke<0x1073ef70>(0x10002ca0);
    c.set(4, c.i16(f.manager.active()));
    f.index();
    const Award current{f.keep(7, c.r(3))};
    c.set(5, c.r(4) * 0x2c0);
    c.set(3, f.manager.base + c.r(5));
    f.controls.display = f.keep(4, c.u32(c.r(3) + 0x24));
    Word answer;
    if (f.matches(1, 3)) {
        const Word candidate = f.item(29);
        f.ballot(awards, current, candidate, 0x10002d38);
        f.invoke<0x10389660>(0x10002d50, {candidate, 1, 1, 0, 0});
        answer = handled;
    } else if (f.matches(2, 3)) {
        f.ballot(awards, current, 0, 0x10002db8);
        answer = closeBallot;
    } else answer = f.menu(0x10002dc8);
    f.restore<29>(0x50, answer);
}
} // namespace cm::aot::award_screens
