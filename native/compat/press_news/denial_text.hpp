#pragma once
#include "text.hpp"

namespace cm::aot::press_news {
struct DenialText : Text {
    using Text::Text;
    static constexpr Person player{27, 26, 25, 24}, chairman{23, 20, 21, 22};
    bool quoted() {
        c.compare(0, Int(c.r(23)), -1);
        return Int(c.r(23)) >= 0;
    }
    void statement(Word pattern, Word back, Word first = 0x130, Word second = 0, bool shortName = false) {
        c.set(6, c.r(30) * 584);
        c.set(0, c.u32(c.r(29)));
        c.set({{3, c.r(28)}, {4, c.r(17) + pattern}, {5, c.r(0) + c.r(6)}, {8, local(first)}});
        c.set(5, c.u8(c.r(5) + 571));
        c.set(7, c.r(0) + c.r(6) + 545);
        if (second) c.set(9, local(second));
        c.set(5, byte(c.r(5)));
        if (shortName) c.set(10, local(0xb8));
        c.set(6, c.r(5));
        format(back);
    }
    void notForSale() {
        if (!quoted()) return statement(0x841, 0x100ea4d8);
        c.set(4, c.r(30) * 584);
        c.set(9, c.u32(c.r(29)));
        c.set(3, c.r(9) + c.r(4));
        const bool stadium = test(c.r(3) + 60, 7);
        c.set(5, c.u8(c.r(3) + 571));
        if (stadium) {
            c.set({{8, c.r(4) + 545}, {3, local(0xb8)}, {0, c.r(7) + 24}});
            c.put32(local(), c.r(3));
            c.set({{5, byte(c.r(5))}, {8, c.r(9) + c.r(8)}, {3, c.r(28)}});
            c.put32(local(0x3c), c.r(0));
            c.set({{4, c.r(17) + 0x5be}, {6, c.r(5)}, {9, local(0x130)}});
            c.set(7, c.u8(c.r(7) + 75));
            c.set({{10, local(0x40)}, {7, byte(c.r(7))}});
            format(0x100ea474);
        } else {
            c.set({{7, c.r(9) + c.r(4) + 545}, {3, c.r(28)}, {5, byte(c.r(5))}, {4, c.r(17) + 0x70d},
                   {8, local(0x130)}, {9, local(0x40)}, {10, local(0xb8)}});
            c.set(6, c.r(5));
            format(0x100ea4a4);
        }
    }
    void body() {
        c.compare(0, Int(c.r(18)), 1);
        if (c.r(18) == 1) {
            if (quoted()) statement(0x473, 0x100ea3dc, 0x40, 0x130);
            else statement(0x530, 0x100ea410);
            return;
        }
        if (Int(c.r(18)) < 1) c.compare(0, Int(c.r(18)), 0);
        if (c.r(18)) return notForSale();
        if (!quoted()) return statement(0x3e6, 0x100ea39c);
        // An odd chairman key gives the chairman the opening sentence.
        c.set({{3, c.r(23) >> 31}, {0, c.r(23) & 1}});
        record(c.r(0));
        if (c.r(0)) statement(0x226, 0x100ea32c, 0x40, 0x130);
        else statement(0x2e2, 0x100ea368, 0x130, 0x40, true);
    }
    void links() {
        if (profileLink(player, 16, 19, 31, 0x130, 0x100ea544, 2007)) {
            c.set(0, c.u32(c.r(19)));
            c.set({{3, c.r(31)}, {4, local(0xb8)}, {5, 2007}, {6, c.r(0) + c.r(16)}});
            link(0x100ea57c);
        }
        if (quoted()) profileLink(chairman, 16, 19, 31, 0x40, 0x100ea5a4, 2007);
        c.set(0, c.r(30) * 584);
        c.set(4, c.u32(c.r(29)));
        c.set({{3, c.r(31)}, {5, 2005}, {6, c.r(4) + c.r(0)}});
        c.set(4, c.r(6) + 545);
        link(0x100ea5e0);
    }
    void run() {
        save<16>();
        c.set(16, c.r(4));
        c.set(19, c.toc(-0x7be0));
        c.set(17, c.toc(-0x55fc));
        c.set(21, c.r(3));
        c.set(28, c.toc(-0x7bb8));
        c.set(31, c.r(5));
        c.set(29, c.toc(-0x7be8));
        c.set(4, 0);
        push(0x1f0);
        readName(c.r(21), player, 0, 0x100ea194);
        field(c.r(21), 4, 0x100ea1e4);
        field(c.r(21), 5, 0x100ea1f0);
        c.set(30, c.r(3));
        field(c.r(21), 6, 0x100ea200);
        c.set(18, c.r(3));
        readName(c.r(21), chairman, 7, 0x100ea210);
        name(player, 0x130, 1, 0x100ea274, 120);
        name(player, 0xb8, 5, 0x100ea294, 120);
        if (quoted()) name(chairman, 0x40, 1, 0x100ea2bc, 120);
        c.set(0, byte(c.r(16)));
        record(c.r(0));
        const bool full = c.r(0);
        if (full) body();
        else statement(0x8c3, 0x100ea518, 0xb8);
        c.set({{3, c.r(31)}, {4, c.r(28)}});
        publish(full ? 0x100ea4e4 : 0x100ea524);
        links();
        finish<16>(0x1f0, c.r(3));
    }
};
inline void denialText(State& s, Port* p) { DenialText(s, 0x100ea160, p).run(); }
} // namespace cm::aot::press_news
