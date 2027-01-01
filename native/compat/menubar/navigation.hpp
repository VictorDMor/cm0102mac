#pragma once
#include "answers.hpp"

namespace cm::aot::menubar {
struct Navigation : Answers {
    using Answers::Answers;
    // Test a fresh control on a potentially different manager's screen.
    bool fresh(Int code, unsigned offset = 3, unsigned area = 3) {
        const Word slot = keep(3, c.i16(active()));
        c.set(0, id());
        c.compare(0, id(), -1);
        const Word row = keep(offset, slot * 704);
        const Word screen = keep(3, c.u32(c.r(18) + row));
        return equal(command(directory(), id(), screen, area), code);
    }
    bool is(Int code, unsigned area = 4) {
        c.set(0, id());
        c.compare(0, id(), -1);
        return equal(command(directory(), id(), c.r(3), area), code);
    }
    // This group retains the manager offset and screen in r0 and r3.
    bool personal(Int code) {
        const Int event = keep(4, id());
        c.compare(0, event, -1);
        if (event == -1) c.set(4, 0);
        else {
            const Word delta = keep(4, Word(event) * controlSize);
            const Word area = keep(5, c.r(3) + 0xc0000);
            c.set(4, c.u32(keep(4, area + delta) - 0x5794));
        }
        const Word type = keep(4, std::int16_t(c.r(4)));
        record(type);
        if (!type) {
            c.set(4, directory() + 0x260000);
            c.set(4, c.i16(c.r(4) - 0x7e62));
        }
        return equal(keep(4, std::int16_t(c.r(4))), code);
    }
    void managerChoice(bool nation) {
        const Word name = nation ? 0x784 : 0x914, colors = nation ? 88 : 92;
        c.set({{3, directory() + c.r(0)}, {4, at(name)}});
        const Word person = keep(13, c.u32(c.r(3) + 4));
        invoke<0x100caeb0>(nation ? 0x102a712c : 0x102a7024, {person, at(name), 200, 1});
        const bool enabled = nation ? flag(invoke<0x101484b0>(0x102a713c, {manager(), 0, 0})) :
                                      flag(invoke<0x101481d0>(0x102a7030, {manager(), 0}));
        const Word field = nation ? 32 : 36;
        const Word side = keep(6, c.u32(person + field));
        const Word offset = nation ? (enabled ? 0x783 : 0x7b4) : (enabled ? 0x729 : 0x758);
        c.set({{3, text()}, {4, pool() + offset}});
        c.set(5, c.u8(side + 571));
        c.set(7, side + 545);
        c.set(5, std::int8_t(c.r(5)));
        c.set(6, c.r(5));
        invoke<0x10727890>((nation ? 0x102a7164 : 0x102a7058) + (enabled ? 0 : 36));
        invoke<0x100c7a50>(nation ? 0x102a719c : 0x102a7090,
                           {c.u32(person + field), 1, at(colors + 2), at(colors)});
        format(nation ? 0x102a71a8 : 0x102a709c, at(name - 200), 0x5d5);
        prompt(at(name), text(), colors, nation ? 68 : 10, nation ? 0x102a71d0 : 0x102a70c4);
    }
    void managerList(bool nation) {
        c.set(4, directory() + c.r(0));
        load(3, -0x79f0);
        c.set(4, c.u32(c.r(4) + 4));
        c.set(3, c.u32(c.r(3)));
        c.set(4, c.u32(c.r(4) + (nation ? 32 : 36)));
        invoke<0x101aa650>(nation ? 0x102a7234 : 0x102a72e8);
    }
    void teamView(bool nation) {
        c.set(3, directory() + c.r(0));
        c.set(3, c.u32(c.r(3) + 4));
        invoke<0x101c8ed0>(nation ? 0x102a7344 : 0x102a73a0, {c.u32(c.r(3) + (nation ? 32 : 36))});
    }
    void profile() {
        load(3, -0x7b1c);
        c.set(4, directory() + c.r(0));
        const Word person = keep(14, c.u32(c.r(4) + 4));
        c.set(4, 1);
        c.set(13, invoke<0x103101b0>(0x102a7404, {c.u32(c.r(3))}));
        load(3, -0x7b1c);
        c.set(4, 2);
        const Word second = invoke<0x103101b0>(0x102a7418, {c.u32(c.r(3))});
        if (present(c.r(13)) && present(second)) invoke<0x10389bf0>(0x102a7440, {person, 1, 1, 1, 0});
        else invoke<0x103acc10>(0x102a7450, {person});
    }
    void staffQuestion(bool switched) {
        const Word name = switched ? 0x464 : 0x5f4, colors = switched ? 80 : 84;
        const Word base = switched ? 0x102a7dd8 : 0x102a7684;
        const Word person = c.r(13);
        invoke<0x10147fd0>(base, {manager(), 0, 0});
        invoke<0x100caeb0>(base + 20, {person, at(name), 200, 1});
        if (present(keep(3, c.u32(person + 36))))
            invoke<0x100c7a50>(base + 48, {c.r(3), 1, at(colors + 2), at(colors)});
        else if (present(keep(3, c.u32(person + 32))))
            invoke<0x100c7a50>(base + 80, {c.r(3), 1, at(colors + 2), at(colors)});
        c.set(13, format(base + 92, text(), 0x7da));
        format(base + 108, at(name - 200), 0x5d5);
        prompt(at(name), c.r(13), colors, 42, base + 148);
    }
    Result personalLinks() {
        if (fresh(-2) && !flag(invoke<0x1073eb00>(0x102a6cf4, {directory(), 0}))) return -2;
        if (fresh(-3) && !flag(invoke<0x1073ea20>(0x102a6d5c, {directory()}))) return -3;
        const Word slot = keep(0, c.i16(active()));
        c.set(4, id());
        c.compare(0, id(), -1);
        const Word offset = keep(0, slot * 704);
        c.set(3, c.u32(c.r(18) + offset));
        if (personal(0x3e8)) {
            CM_PROFILE_EVENT("Continue requested");
            c.set(3, directory() + offset);
            if (equal(keep(3, c.i16(c.r(3) + 20)), 0) && news(offset, 0x102a6de4)) return -4;
            return proceed(0x102a6e08);
        }
        if (personal(0x418)) {
            load(3, -0x7420);
            c.set(4, c.u32(c.r(3)));
            c.set(3, directory() + offset);
            c.set(3, c.u32(c.r(3) + 4));
            c.set(4, c.u32(c.r(4) + 56));
            c.set(4, c.u32(c.r(4) + 100));
            invoke<0x1028eca0>(0x102a6f1c);
        } else if (personal(0x42e)) invoke<0x101c42f0>(0x102a6f6c);
        else if (personal(0x41e)) invoke<0x101c7370>(0x102a6fbc);
        else if (personal(0x425)) managerChoice(false);
        else if (personal(0x433)) managerChoice(true);
        else if (personal(0x41d)) managerList(true);
        else if (personal(0x3f2)) invoke<0x101c9880>(0x102a7284);
        else if (personal(0x41c)) managerList(false);
        else if (personal(0x420)) teamView(true);
        else if (personal(0x41f)) teamView(false);
        else if (personal(0x434)) profile();
        else if (personal(0x3e9)) {
            c.set({{3, directory() + offset}, {4, 0}});
            invoke<0x102ce710>(0x102a74ac, {c.u32(c.r(3) + 4)});
        } else if (personal(0x3eb)) invoke<0x1031ad90>(0x102a7500, {Word(-1)});
        else if (personal(0x415)) invoke<0x10426970>(0x102a7550);
        else if (personal(0x3ec)) {
            c.set({{3, directory() + offset}, {4, 5}});
            invoke<0x10389660>(0x102a75b8, {c.u32(c.r(3) + 4), 5, 1, 0, 0});
        } else if (personal(0x3ef)) invoke<0x101c9e70>(0x102a7608);
        else if (personal(0x3f0)) {
            c.set({{4, directory() + offset}, {3, 1}});
            c.set(13, c.u32(c.r(4) + 4));
            c.put16(at(86), invoke<0x10355d30>(0x102a7664));
            c.put16(at(84), invoke<0x10355d30>(0x102a7670, {0}));
            staffQuestion(false);
        } else if (personal(0x42d)) {
            c.set({{3, directory() + offset}, {0, Word(-1)}});
            c.put32(c.r(3) + 40, -1);
            return -11;
        } else return {};
        return -4;
    }
};
} // namespace cm::aot::menubar
