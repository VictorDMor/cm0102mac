#pragma once
#include "manager_dialog.hpp"

namespace cm::aot::setup_start {
struct ControlDialog : ManagerDialog {
    using ManagerDialog::ManagerDialog;

    void open(bool enterPassword) {
        save<32>();
        spill(31);
        manager.base = load(31, -0x7bb0);
        spill(30);
        const auto staff = keep(30, c.r(3));
        const int builder = enterPassword ? -0x4ea4 : -0x4eac;
        const Word back = enterPassword ? 0x1033c2d8 : 0x1033c938;
        push(0x40);
        if (flag(invoke<0x1073e4b0>(back, {manager.base, c.toc(builder), c.toc(builder - 4), 1, 0, 0}))) {
            history(0, staff, back + 0x1c);
            if (enterPassword) {
                humans = c.toc(-0x7a54);
                keep(31, 0);
                c.put8(password(0x1033c308, true, staff), 0);
            }
        }
        restore<30>(0x40);
    }
    void prepare() {
        ink = load(27, -0x7bc8);
        style = load(28, -0x7bc4);
        message = load(29, -0x7bb8);
        pool = load(31, -0x4e18);
    }
    void entryForm() {
        save<21>();
        manager.base = load(30, -0x7bb0);
        humans = load(26, -0x7a54);
        prepare();
        push(0xa0);
        c.put16(c.sp() + 0x68, c.u16(c.r(2) - 0x389c));
        const auto staff = keep(23, invoke<0x1073ef70>(0x1033c36c, {manager.base, 0}));
        invoke<0x10712d00>(0x1033c374);
        name(staff, 0x1033c388);
        title(21, 0x1033c390, 0x776);
        const auto input = password(0x1033c3e0, true, staff);
        keep(21, 34);
        keep(22, 0);
        keep(25, manager.base + 0x2c58);
        keep(24, manager.base + 0x24);
        extra({34, c.u16(c.toc(-0x7bdc)), 0, 140, 4, c.u16(ink), input, 50, 34, 0, Word(-1)});
        c.set({{3, c.u32(current() + 0x24)}, {4, 24}, {5, 150}, {6, 310}, {7, 740}, {8, 370}, {9, 0}, {10, 0}});
        owned<try_modern_display>(0x10719740, 0x1033c464);
        const auto panel = keep(21, footer(c.sp() + 0x68, 0x1033c4ac));
        invoke<0x10727890>(0x1033c4bc, {message, pool + 0x544});
        button(panel, 0, 35, 0x1033c4fc);
        invoke<0x10727890>(0x1033c508, {message, pool + 0x785});
        password(0x1033c514, true, staff);
        if (present(invoke<0x1077dbd0>(0x1033c518))) {
            button(panel, 1, 36, 0x1033c560);
        } else {
            extra({c.u16(ink), message});
            invoke<0x107445a0>(0x1033c594, {manager.base, panel, 1, 0, 48, c.u16(style), 44, 3});
        }
        finish<21>(0xa0, c.r(3));
    }

    // A manager may have a national team, a club, both or neither.
    void singleJob(Word staff, Word field, Word back, Word caption) {
        invoke<0x10713050>(back, {c.r(3), 0, 0});
        const auto team = c.u32(staff + field);
        const Word grammar = c.i8(team + 0x242);
        invoke<0x10727890>(back + 0x20, {message, pool + caption, grammar, grammar, team + 0x1ee});
    }
    void describe(Word staff) {
        const auto nation = keep(3, c.u32(staff + 0x20));
        if (present(nation) && present(c.u32(staff + 0x24))) {
            invoke<0x10713050>(0x1033ca2c, {nation, 0, 0});
            const auto side = c.u32(staff + 0x20), club = c.u32(staff + 0x24);
            const Word clubForm = c.i8(club + 0x23b), sideForm = c.i8(side + 0x23b);
            invoke<0x10727890>(0x1033ca60, {message, pool + 0x7fc, clubForm, clubForm, sideForm, sideForm,
                                            side + 0x221, club + 0x221});
        } else if (present(nation)) {
            singleJob(staff, 0x20, 0x1033ca78, 0x836);
        } else if (present(keep(3, c.u32(staff + 0x24)))) {
            singleJob(staff, 0x24, 0x1033cab4, 0x85c);
        } else {
            invoke<0x10712d00>(0x1033cadc);
            invoke<0x10727890>(0x1033cae8, {message, pool + 0x880});
        }
    }
    void resumeQuestion() {
        save<25>();
        manager.base = load(30, -0x7bb0);
        prepare();
        push(0x70);
        c.put16(c.sp() + 0x48, c.u16(c.r(2) - 0x3898));
        const auto staff = keep(25, invoke<0x1073ef70>(0x1033c9a8, {manager.base, 0}));
        name(staff, 0x1033c9bc);
        title(26, 0x1033c9c4, 0x68a);
        describe(staff);
        question(37, 0x1033cb20);
        finish<25>(0x70, c.r(3));
    }
};

inline void openManagerPassword(State& s, Port* port) {
    ControlDialog(s, 0x1033c2a0, port).open(true);
}
inline void buildManagerPassword(State& s, Port* port) {
    ControlDialog(s, 0x1033c330, port).entryForm();
}
inline void openResumeControl(State& s, Port* port) {
    ControlDialog(s, 0x1033c900, port).open(false);
}
inline void buildResumeControl(State& s, Port* port) {
    ControlDialog(s, 0x1033c970, port).resumeQuestion();
}
} // namespace cm::aot::setup_start
