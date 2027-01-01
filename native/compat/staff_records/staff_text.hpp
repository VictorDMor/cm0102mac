#pragma once
#include "deal_text.hpp"
#include "comp_util_adapter.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::staff_records {
struct StaffText : DealText {
    using DealText::DealText;
    void employment() {
        c.set(0, byte(c.u32(item() + 16)));
        c.compare(0, Int(c.r(0)), 1);
        Word id = 0x88, back = 0x10386dfc;
        if (c.r(0) != 1) {
            record(c.r(0));
            id = c.r(0) ? 0xfa : 0xbe;
            back = c.r(0) ? 0x10386e6c : 0x10386e38;
        }
        c.set(0, c.u32(item() + 8));
        c.set(3, text());
        c.set(8, c.u32(c.r(28)));
        c.set({{4, pattern(id)}, {6, c.r(0) * 584}});
        c.set(5, c.r(8) + c.r(6));
        c.set(5, c.u8(c.r(5) + 578));
        c.set(7, c.r(8) + c.r(6) + 494);
        gender();
        format(back);
        publish(0x10386e78);
        c.set(0, c.u32(item() + 8));
        c.set(3, c.r(31));
        c.set(4, c.u32(c.r(28)));
        c.set({{5, 2005}, {0, c.r(0) * 584}});
        c.set(6, c.r(4) + c.r(0));
        c.set(4, c.r(6) + 545);
        link(0x10386e98);
    }
    void otherTeam(bool debut) {
        if (debut) {
            c.set(5, c.u32(item() + 16));
            c.set(3, text());
            c.set(0, c.u32(item() + 20));
            c.set({{4, pattern(0x517)}, {22, c.r(5) * 584}});
            c.set(6, c.u32(c.r(28)));
            c.set(8, byte(c.r(0)));
        } else {
            c.set(0, c.u32(item() + 16));
            c.set(3, text());
            c.set(6, c.u32(c.r(28)));
            c.set({{4, pattern(0xe1e)}, {22, c.r(0) * 584}});
        }
        c.set(5, c.r(6) + c.r(22));
        c.set(5, c.u8(c.r(5) + 571));
        c.set(7, c.r(6) + c.r(22) + 545);
        gender();
        format(debut ? 0x10387450 : 0x10388024);
        publish(debut ? 0x1038745c : 0x10388030);
        clubLink(22, debut ? 0x10387474 : 0x10388048);
    }
    void roundName(unsigned comp, unsigned stage, Word round, Word mode, Word at, Word back) {
        c.set({{3, c.r(comp)}, {4, c.r(stage)}, {5, round}, {6, mode}, {7, local(at)}, {8, mode * 200}});
        owned<try_modern_comp_util>(0x104769d0, back);
        c.set({{3, c.r(comp)}, {4, c.r(stage)}, {5, round}, {6, mode}});
        owned<try_modern_comp_util>(0x10476ec0, back + 20);
    }
    void stage(Word code) {
        const bool group = code == 7;
        const unsigned comp = group ? 24 : 25, key = group ? 3 : 4;
        const Word name = group ? 0x994 : code == 3 ? 0xcb4 : 0xb24;
        const Word back = group ? 0x10387610 : code == 3 ? 0x103874c8 : 0x10387570;
        c.set(key, c.u32(item() + 16));
        c.set(comp, 0);
        if (!group) c.set(3, c.u32(item() + 20));
        c.set(0, c.u32(item() + (group ? 20 : 24)));
        c.compare(0, Int(c.r(key)), -1);
        c.set(23, half(c.r(group ? 0 : 3)));
        if (!group) c.set(24, half(c.r(0)));
        if (c.r(key) != Word(-1)) {
            c.set(0, c.r(key) * 108);
            c.set(3, c.u32(c.r(22)));
            c.set(comp, c.r(3) + c.r(0));
        }
        roundName(comp, 23, group ? 0 : c.r(24), 2, name, back);
        c.set({{5, byte(c.r(3))}, {3, text()}, {4, pattern(group ? 0x605 : code == 3 ? 0x574 : 0x5bc)},
               {7, local(name)}});
        c.set(6, c.r(5));
        format(back + 44);
        publish(back + 56);
        c.compare_logical(0, c.r(comp), 0);
        if (c.r(comp)) {
            c.set({{3, c.r(31)}, {6, c.r(comp)}, {4, local(name)}, {5, 2000}});
            link(back + 84);
        }
    }
    void positionInLeague() {
        c.set(0, c.u32(item() + 16));
        c.set(7, local(0x1c4));
        c.set(4, c.u32(item() + 20));
        c.set({{5, 0}, {0, c.r(0) * 108}});
        c.set(3, c.u32(c.r(22)));
        c.set(8, c.u32(item() + 24));
        c.set({{22, half(c.r(4))}, {6, 1}, {23, c.r(3) + c.r(0)}, {24, byte(c.r(8))}});
        roundName(23, 22, 0, 1, 0x1c4, 0x10387784);
        c.set({{22, byte(c.r(3))}, {3, c.r(24)}, {4, Word(-1)}});
        owned<try_modern_utils>(0x107467a0, 0x103877a8);
        c.set({{7, c.r(3)}, {3, text()}, {5, c.r(22)}, {6, c.r(22)}, {4, pattern(0x6d7)}, {8, local(0x1c4)}});
        format(0x103877c4);
        publish(0x103877d0);
        c.set({{3, c.r(31)}, {6, c.r(23)}, {4, local(0x1c4)}, {5, 2000}});
        link(0x103877e4);
    }
    void render() {
        c.set(0, c.u8(item() + kind));
        if (is(150)) return employment();
        if (is(151)) return managerName();
        if (podium()) return;
        if (is(52)) return individual();
        if (is(50)) return teamSelection();
        if (is(51)) return monthly();
        if (is(53)) return fanChoice();
        if (is(6)) return otherTeam(true);
        if (is(3) || is(4) || is(7)) return stage(c.r(0));
        if (is(8)) return division(true);
        if (is(9)) return division(false);
        if (is(10)) return positionInLeague();
        if (is(100)) return deal(true);
        if (is(101)) return deal(false);
        if (is(102)) return moved();
        if (is(104)) return left(false);
        if (is(103)) {
            c.set({{3, text()}, {4, pattern(0xdab)}});
            format(0x10387f08);
            return publish(0x10387f14);
        }
        if (is(105)) return left(true);
        if (is(106)) otherTeam(false);
    }
    void run() {
        save<19>();
        c.set(24, c.toc(-0x753c));
        c.set(23, c.r(4));
        c.set(29, c.toc(-0x7bb8));
        c.set(31, c.r(5));
        c.set(28, c.toc(-0x7be8));
        c.set(22, c.toc(-0x7bbc));
        c.set(27, c.toc(-0x7be0));
        c.set(30, c.toc(-0x4d94));
        push(0x1070);
        render();
        finish<19>(0x1070, c.r(3));
    }
};
inline void describe(State& s, Port* p) { StaffText(s, 0x10386d80, p).run(); }
} // namespace cm::aot::staff_records
