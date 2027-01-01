#pragma once
#include "praise_text.hpp"

namespace cm::aot::press_news {
struct AwardText : PraiseText {
    using PraiseText::PraiseText;
    void body() {
        constexpr Person player{27, 26, 25, 24}, manager{23, 22, 21, 20};
        readStory(c.r(19), player, manager, 30, 31, 0x100ed420);
        c.set(4, c.toc(-0x7be8));
        c.set(0, c.r(3) * 104);
        c.set(5, c.toc(-0x753c));
        c.set(3, c.r(26));
        c.set(8, c.u32(c.r(4)));
        c.set({{4, c.r(25)}, {7, c.r(30) * 584}});
        c.set(6, c.u32(c.r(5)));
        c.set({{30, c.r(8) + c.r(7)}, {19, c.r(6) + c.r(0)}});
        name(player, 0x214, 1, 0x100ed520);
        name(manager, 0x84, 1, 0x100ed540);
        newspaper(31, 29, 0x50, 0x1d81, 0x100ed558);
        c.set(9, c.u8(c.r(19) + 100));
        c.set(0, c.r(30) + 494);
        c.set(5, c.u8(c.r(30) + 578));
        c.set({{4, local(0x214)}, {9, byte(c.r(9))}, {3, local(0x50)}});
        c.put32(local(), c.r(0));
        c.set({{5, byte(c.r(5))}, {7, local(0x84)}, {0, c.r(19) + 48}});
        c.put32(local(0x3c), c.r(4));
        c.set({{6, c.r(5)}, {10, c.r(9)}, {4, c.r(29) + 0x2086}});
        c.put32(local(0x40), c.r(3));
        c.set({{3, local(0x3a4)}, {8, 0}});
        c.put32(local(0x44), c.r(7));
        c.set(7, 0);
        c.put32(local(0x48), c.r(0));
        format(0x100ed5c0);
        show(18, 0x3a4, 0x100ed5cc);
        profileLink(player, 19, 28, 18, 0x214, 0x100ed5ec);
        clubLink(18, 30, 494, 0x100ed620);
    }
    void run() {
        save<18>();
        c.set(28, c.toc(-0x7be0));
        c.set(19, c.r(3));
        c.set(29, c.toc(-0x55fc));
        c.set(18, c.r(5));
        push(0x1770, 4);
        if (c.r(0)) body();
        else headline({20, 21, 22, 23}, 19, 28, 18, c.r(29) + 0x21c1, 0x214, 0x100ed62c);
        finish<18>(0x1770, c.r(3));
    }
};
inline void awardText(State& s, Port* p) { AwardText(s, 0x100ed3f0, p).run(); }
} // namespace cm::aot::press_news
