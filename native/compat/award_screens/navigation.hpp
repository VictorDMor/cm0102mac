#pragma once
#include "screen.hpp"
#include <bit>

namespace cm::aot::award_screens {

// These three leaf callbacks own no fields. The history handlers for
// annual and monthly awards let the menu bar handle the command.
inline void unchanged(State& s, Port*) { guest::Cpu(s).finish(); }
inline void unhandled(State& s, Port*) {
    guest::Cpu c(s);
    c.set(3, 0);
    c.finish();
}

// The linker shared both deleting destructors with other callers.
// The sign test is on the low half, even for a nonzero full word.
template<Word entry> void destroy(State& s, Port* port) {
    Screen f(s, entry, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word self = f.keep(31, c.r(3));
    f.record(self);
    f.push(0x40);
    if (self) {
        const Word release = f.keep(0, std::int16_t(c.r(4)));
        f.record(release);
        if (Int(release) > 0) f.invoke<0x107735a0>(entry + 0x24);
    }
    f.restore<31>(0x40, self);
}

struct Navigation : Screen {
    using Screen::Screen;
    Manager manager{};
    Word pool{}, error{};

    void begin() {
        save<32>();
        spill(31);
        pool = load(31, -0x5a10);
        spill(30);
        error = load(30, -0x7ba8);
        spill(29);
        manager.base = load(29, -0x7bb0);
        spill(28);
        record(keep(28, c.r(3)));
        push(0x70);
    }
    void missing(Word line, Word back) {
        source_alert(*this, pool, error, {line, 0x40, 0x38, back}, {0, 0x12, 0x1f});
        load(3, -0x7bac);
        c.set(0, 0);
        c.put8(c.r(3), 0);
    }
    void setValue(Word index, Word value, Word back) {
        invoke<0x1073f1e0>(back, {manager.base, index, value, 0});
    }
    // Opening from a link and switching awards from inside the screen
    // install the same two callbacks, with different scratch registers.
    void history(Word subject, Word back, bool switching) {
        if (!subject) return missing(90, back - 0x5c);
        load(4, -0x5a14);
        c.set(3, manager.base);
        load(5, -0x5a18);
        if (!flag(invoke<0x1073e4b0>(back, {manager.base, c.r(4), c.r(5), 0, 0, 0}))) return;
        load(3, -0x7bb4);
        c.set(4, subject);
        c.set(3, c.u32(c.r(3)));
        const auto selected = invoke<0x10437a00>(back + 0x18);
        if (!switching) c.set(0, selected);
        setValue(0, selected, back + (switching ? 0x2c : 0x30));
        setValue(1, 0, back + (switching ? 0x40 : 0x44));
    }

    void nominees(Award award) {
        if (!award.base) return missing(964, 0x100025f8);
        c.set(0, c.i16(manager.active()));
        c.set(3, c.u32(award.shortlist()));
        c.set(0, c.r(0) * 0x2c0);
        c.set(4, manager.base + c.r(0));
        c.set(4, c.u32(c.r(4) + 4));
        // Only an eligible manager without a vote gets -1. Subtracting
        // the signed result from -1 always sets carry.
        const Word voter = invoke<0x10439c10>(0x10002650);
        c.set(0, std::int16_t(voter));
        load(4, -0x5a20);
        c.set(0, ~c.r(0));
        c.s.wr<1>(guest::reg::xer_ca, 1);
        load(5, -0x5a24);
        c.set(0, std::countl_zero(c.r(0)));
        const auto ballot = keep(30, c.r(0) >> 5);
        if (flag(invoke<0x1073e4b0>(0x1000267c, {manager.base, c.r(4), c.r(5), ballot, 0, 0}))) {
            setValue(0, award.base, 0x10002698);
            setValue(1, ballot, 0x100026ac);
        }
    }
};

inline void openHistory(State& s, Port* port) {
    Navigation f(s, 0x10000070, port);
    f.begin();
    f.history(f.c.r(28), 0x10000114, false);
    f.restore<28>(0x70);
}
inline void openNominees(State& s, Port* port) {
    Navigation f(s, 0x100025b0, port);
    f.begin();
    f.nominees({f.c.r(28)});
    f.restore<28>(0x70);
}

inline void openFromNews(State& s, Port* port) {
    Screen f(s, 0x100024d0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    c.set(31, c.r(4));
    c.set(4, 0);
    f.spill(30);
    c.set(30, c.r(3));
    c.set(5, 0);
    f.push(0x130);
    const Word message = c.sp() + 0x38;
    f.invoke<0x102bdf90>(0x100024fc, {message});
    f.load(3, -0x7bf0);
    c.set({{4, c.r(30)}, {5, c.r(31)}, {6, message}});
    c.set(3, c.u32(c.r(3)));
    f.invoke<0x102ccdd0>(0x10002514);
    const Word category = f.keep(31, f.invoke<0x102cb570>(0x10002520, {message, 0}));
    const Word number = f.invoke<0x102cb570>(0x10002530, {message, 1});
    f.load(5, -0x7bb4);
    c.set({{4, category * 4}, {0, number * 4}});
    c.set(3, c.u32(c.r(5)));
    c.set(3, c.u32(c.r(3) + 8));
    c.set(3, c.u32(c.r(3) + c.r(4)));
    c.set(3, c.u32(c.r(3) + 4));
    c.set(3, c.u32(c.r(3) + c.r(0)));
    f.invoke<0x100025b0>(0x10002554);
    f.restore<30>(0x130);
}
} // namespace cm::aot::award_screens
