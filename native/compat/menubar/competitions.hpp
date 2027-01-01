#pragma once
#include "lists.hpp"
#include "inter_amer_cup_retirement.hpp"

namespace cm::aot::menubar {
struct CompetitionMenu : ListMenu {
    using ListMenu::ListMenu;
    Word directory() const { return c.r(22); }
    Word text() const { return c.r(20); }
    Word pool() const { return c.r(21); }
    Word calendar() const { return c.r(29); }
    Palette colors() const { return {c.r(17), c.r(18), c.r(19)}; }
    Word groups() const { return at(112); }

    void split(Word back, unsigned reg = 28) {
        c.set(reg, submenu(directory(), c.r(15), c.r(18), back));
    }
    void standard(Word caption, Word back) {
        if (back == 0x102a984c) invoke<0x10727890>(back, {text(), pool() + caption});
        else invoke<0x10727890>(back, {text(), pool() + caption, pool() + 0x2a1});
        c.set(15, directory() + 0x2c58);
        group(directory(), colors(), text(), c.r(24), back + 120);
        split(back + 196);
    }
    void associated(Word subject) {
        const Word label = at(156);
        invoke<0x10167f80>(0x102a9afc, {subject, label, 100, 20});
        c.set({{0, 16}, {11, 1}});
        put(56, 16);
        c.set({{3, label}, {0, 0}, {15, directory() + 0x2c58}});
        const Word paper = keep(7, c.u16(c.r(18)));
        c.set({{4, 2}, {5, 0}, {6, 0}});
        put(60, paper);
        c.set({{7, 0}, {8, 0}, {9, 0}});
        const Word shade = keep(12, c.u16(c.r(19)));
        c.set(10, 0);
        put(64, shade);
        put(68, 1);
        put(72, 1);
        put(76, keep(11, c.u16(c.r(17))));
        content(label, 0, 0, c.r(24));
        display(directory());
        invoke<0x10719740>(0x102a9b78);
        split(0x102a9bc4);
    }
    void country() {
        const Int count = keep(0, std::int8_t(invoke<0x101933f0>(0x102a9bec, {groups()})));
        c.compare(0, count, 1);
        bool start = false;
        if (count > 1) {
            const Int id = keep(3, std::int8_t(invoke<0x101934f0>(0x102a9c04, {groups(), c.u32(calendar())})));
            const Int previous = keep(0, std::int8_t(c.r(26)));
            c.compare(0, previous, id);
            start = previous != id;
        }
        if (start) {
            c.set(26, invoke<0x101934f0>(0x102a9c20, {groups(), c.u32(calendar())}));
            invoke<0x10193420>(0x102a9c38, {groups(), text(), 2000, c.r(26)});
            c.set(15, directory() + 0x2c58);
            group(directory(), colors(), text(), c.r(24), 0x102a9cb0);
            split(0x102a9cfc, 27);
        } else {
            const Int live = keep(0, std::int8_t(invoke<0x101933f0>(0x102a9d0c, {groups()})));
            c.compare(0, live, 1);
            if (live == 1) c.set(27, c.r(24));
        }
        c.set({{0, 16}, {3, 1}});
        put(56, 16);
        c.set({{0, 0}, {15, directory() + 0x2c58}, {4, 2}});
        rowColors(c.r(18), c.r(19), c.r(17), 1, 11, 3);
        const Word name = keep(3, keep(3, c.u32(calendar())) + 174);
        content(name, 0, 0, c.r(27));
        display(directory());
        invoke<0x10719740>(0x102a9d9c);
        split(0x102a9de8);
    }
    void missingCountry() {
        invoke<0x10739890>(0x102a9e08, {pool() + 0x8ac, 0, 0, at(124), at(104)});
        const Word label = invoke<0x10768810>(0x102a9e0c);
        invoke<0x1077b720>(0x102a9e28, {c.r(14), pool() + 0x8b8, label, at(124), at(104), 0xc82});
        invoke<0x10769b60>(0x102a9e38, {pool() + 0x8c5, c.r(14), 0});
        const Word running = load(3, -0x7bac);
        c.set(0, 0);
        c.put8(running, 0);
    }
    bool section(Word raw) {
        const Int code = keep(3, std::int8_t(raw));
        const Word row = keep(29, c.r(13) + keep(0, code * 76));
        if (!present(keep(0, c.u32(row + 16)))) return false;
        if (!flag(raw)) standard(0x832, 0x102a984c);
        else if (c.compare(0, code, 1); code == 1) standard(0x83c, 0x102a9930);
        else if (c.compare(0, code, 2); code == 2) standard(0x875, 0x102a9a14);
        else if (present(keep(3, c.u32(row + 4)))) associated(c.r(3));
        else if (present(keep(3, c.u32(row)))) {
            if (!flag(keep(0, c.u8(c.r(3) + 288)))) return false;
            country();
        } else {
            missingCountry();
            return false;
        }
        return true;
    }
    void item(Word subject) {
        const Word competition = keep(3, c.u32(subject + 4));
        c.set({{0, 16}, {11, 1}, {4, 2}});
        put(56, 16);
        c.set({{0, competition + 77}, {5, 0}, {6, 0}});
        const Word paper = keep(9, c.u16(c.r(18)));
        c.set({{7, 0}, {8, 0}, {10, 0}});
        put(60, paper);
        c.set(9, 0);
        put(64, keep(12, c.u16(c.r(19))));
        put(68, 1);
        put(72, 1);
        put(76, keep(11, c.u16(c.r(17))));
        put(80, c.r(0));
        c.set(0, 0);
        put(84, 0);
        put(88, c.r(25));
        put(92, competition);
        put(96, c.r(28));
        display(directory());
        invoke<0x10719740>(0x102a9ef0);
    }
    void divider(unsigned active, Word back) {
        c.set({{4, 0x1000010}, {3, 1}, {0, 0}});
        put(56, c.r(4));
        c.set({{active, directory() + 0x2c58}, {4, 1}, {5, 0}});
        const Word paper = keep(9, c.u16(c.r(18)));
        c.set({{6, 0}, {7, 0}, {8, 0}});
        put(60, paper);
        c.set({{9, 0}, {10, 0}});
        put(64, keep(11, c.u16(c.r(19))));
        put(68, 1);
        put(72, 1);
        put(76, keep(3, c.u16(c.r(17))));
        content(0, 0, 0, c.r(28));
        display(directory());
        invoke<0x10719740>(back);
    }
    void award(Word awards, Word back) {
        invoke<0x10727890>(back - 132, {text(), pool() + 0x8cb});
        c.set({{0, 16}, {3, 1}});
        put(56, 16);
        c.set({{0, 0}, {12, 0x7d4}, {4, 2}});
        rowColors(c.r(18), c.r(19), c.r(17), 1, 11, 3);
        put(80, text());
        put(84, 0);
        put(88, c.r(12));
        const Word rows = keep(3, c.u32(awards + 4));
        const Word first = keep(3, c.u32(rows));
        put(92, keep(0, c.u32(first + 8)));
        put(96, c.r(28));
        display(directory());
        invoke<0x10719740>(back);
    }
    void extra(Word label, Word code, Word back) {
        invoke<0x10727890>(back - 120, {text(), pool() + label});
        c.set({{0, 16}, {11, 1}});
        put(56, 16);
        c.set({{3, 0}, {0, code}, {4, 2}});
        rowColors(c.r(18), c.r(19), c.r(17));
        content(text(), code, 0, c.r(28));
        display(directory());
        invoke<0x10719740>(back);
    }
    void rows() {
        if (!present(keep(0, c.u32(calendar() + 16)))) return;
        c.set({{30, 0}, {15, 0}});
        for (;;) {
            const Int total = keep(0, c.u32(calendar() + 12));
            c.compare(0, c.r(30), total);
            if (Int(c.r(30)) >= total) break;
            const Word table = keep(3, c.u32(calendar() + 16));
            const Word subject = keep(3, c.u32(table + c.r(15)));
            if (present(subject) && !inter_amer_cup_retired_object(c.s, subject)) item(subject);
            c.set({{15, c.r(15) + 4}, {30, c.r(30) + 1}});
        }
        const Word nation = keep(4, c.u32(calendar()));
        if (!present(nation)) return;
        const Word awards = keep(15, invoke<0x104371d0>(0x102a9f18, {c.u32(c.r(16))}));
        record(awards);
        if (awards) {
            divider(29, 0x102a9f9c);
            award(awards, 0x102aa02c);
        }
    }
    void specials() {
        const Word raw = keep(3, c.u8(c.r(23)));
        bool common = !flag(raw);
        if (!common) {
            const Int code = keep(0, std::int8_t(raw));
            c.compare(0, code, 1);
            common = code == 1;
        }
        if (common) {
            divider(15, 0x102aa0c0);
            const Word offset = flag(keep(0, c.u8(c.r(23)))) ? 4 : 0;
            const Word manager = keep(3, c.u32(c.r(16)));
            const Word list = keep(3, c.u32(manager + 8));
            award(keep(29, c.u32(list + offset)), 0x102aa178);
            extra(0x8d2, 0x3f3, 0x102aa1fc);
        }
        const Word code = keep(0, c.u8(c.r(23)));
        c.compare(0, code, 3);
        if (code == 3) {
            divider(29, 0x102aa284);
            const Word manager = keep(5, c.u32(c.r(16)));
            c.set({{3, text()}, {4, pool() + 0x8cb}});
            const Word list = keep(5, c.u32(manager + 8));
            award(keep(15, c.u32(list + 8)), 0x102aa320);
            extra(0x8e0, 0x40c, 0x102aa3a4);
        }
    }
};
inline void competitions(State& s, Port* port) {
    CompetitionMenu f(s, 0x102a97b0, port);
    auto& c = f.c;
    f.save<13>();
    c.set(24, c.r(3));
    f.load(16, -0x7bb4);
    f.load(14, -0x7ba8);
    c.set(25, c.r(4));
    f.load(13, -0x7b44);
    c.set(26, -1);
    f.load(17, -0x7bd4);
    c.set(3, 0);
    f.load(18, -0x7bcc);
    f.load(19, -0x7bd0);
    f.load(20, -0x7bb8);
    f.load(21, -0x5150);
    f.load(22, -0x7bb0);
    f.push(336);
    c.set(0, f.invoke<0x10192f30>(0x102a97f8));
    c.set(15, c.r(0));
    f.invoke<0x101932f0>(0x102a9814, {f.groups(), 0, c.r(15), 0});
    c.set({{31, 0}, {23, c.r(15)}});
    do {
        if (f.section(f.keep(4, c.u8(c.r(23))))) {
            f.rows();
            f.specials();
        }
        c.set({{31, c.r(31) + 1}, {23, c.r(23) + 1}});
        c.compare(0, c.r(31), 34);
    } while (c.r(31) < 34);
    f.finish<13>(336, c.r(3));
}
} // namespace cm::aot::menubar
