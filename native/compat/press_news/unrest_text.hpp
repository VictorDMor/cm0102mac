#pragma once
#include "text.hpp"

namespace cm::aot::press_news {
struct UnrestText : Text {
    using Text::Text;
    // The last comparison is visible to the formatter.
    Word reason(Word last) {
        for (Word i = 0; i <= last; ++i) {
            c.compare(0, Int(c.r(19)), Int(i));
            if (c.r(19) == i) return i;
        }
        return last + 1;
    }
    Int kind(unsigned reg) {
        const auto type = Int(c.r(reg));
        c.compare(0, type, 1);
        if (type < 1) c.compare(0, type, 0);
        return type;
    }
    void one(Word pattern, Word back) {
        c.set({{3, c.r(31)}, {4, c.r(30) + pattern}, {5, local(0x1c8)}});
        format(back);
    }
    void body() {
        constexpr Person first{28, 27, 26, 25}, second{24, 23, 22, 21};
        readName(c.r(19), first, 0, 0x100eaac4);
        readName(c.r(19), second, 4, 0x100eab14);
        field(c.r(19), 8, 0x100eab64);
        c.set(18, c.r(3));
        field(c.r(19), 9, 0x100eab74);
        c.set(19, c.r(3));
        name(first, 0x1c8, 1, 0x100eab98);
        name(second, 0x38, 1, 0x100eabb8);
        const auto type = kind(18);
        if (!type) {
            constexpr Word patterns[] = {0x921, 0x9ae, 0xa33, 0xaaf};
            constexpr Word backs[] = {0x100eabec, 0x100eac08, 0x100eac24, 0x100eac38};
            Word which = reason(2);
            one(patterns[which], backs[which]);
        } else if (type == 1) {
            c.set(6, local());
            one(0xb14, 0x100eac50);
        } else {
            constexpr Word patterns[] = {0xb87, 0xc12, 0xca8, 0xd1d, 0xd9f, 0xe45};
            const Word which = reason(4);
            if (!which) {
                c.set({{3, c.r(31)}, {4, c.r(30) + 0xb87}, {6, local(0x1c8)}, {7, local()}, {5, 100}});
                format(0x100eac74);
            } else {
                c.set(6, local());
                one(patterns[which], which == 5 ? 0x100ead0c : 0x100eac74 + which * 32);
            }
        }
        c.set({{3, c.r(20)}, {4, c.r(31)}});
        publish(0x100ead18);
        profileLink(first, 18, 29, 20, 0x1c8, 0x100ead38);
        profileLink(second, 18, 29, 20, 0x38, 0x100ead78);
    }
    void brief() {
        constexpr Person first{18, 22, 23, 24};
        readName(c.r(19), first, 0, 0x100eada4);
        field(c.r(19), 8, 0x100eadf4);
        c.set(21, c.r(3));
        field(c.r(19), 9, 0x100eae04);
        c.set(19, c.r(3));
        name(first, 0x1c8, 5, 0x100eae28);
        const auto type = kind(21);
        if (!type) {
            c.compare(0, Int(c.r(19)), 0);
            if (c.r(19)) c.compare(0, Int(c.r(19)), 1);
            if (c.r(19) <= 1) one(0xec9, 0x100eae64);
            else one(0xf09, 0x100eae78);
        } else if (type == 1) one(0xf41, 0x100eae8c);
        else {
            c.set(0, c.r(19) - 1);
            c.compare_logical(0, c.r(0), 1);
            if (c.r(0) > 1) c.compare(0, Int(c.r(19)), 3);
            if (c.r(0) <= 2) one(0xf79, 0x100eaeb4);
            else {
                c.set({{3, c.r(31)}, {4, c.r(30) + 0xfad}});
                format(0x100eaec4);
            }
        }
        c.set({{3, c.r(20)}, {4, c.r(31)}});
        publish(0x100eaed0);
        profileLink(first, 18, 29, 20, 0x1c8, 0x100eaef0);
    }
    void render() {
        save<18>();
        c.set(29, c.toc(-0x7be0));
        c.set(19, c.r(3));
        c.set(30, c.toc(-0x55fc));
        c.set(20, c.r(5));
        c.set(31, c.toc(-0x7bb8));
        push(0x390, 4);
        if (c.r(0)) body();
        else brief();
        finish<18>(0x390, c.r(3));
    }
};
inline void unrestText(State& s, Port* p) { UnrestText(s, 0x100eaa90, p).render(); }
} // namespace cm::aot::press_news
