#pragma once
#include "nominees.hpp"

namespace cm::aot::award_screens {
struct Menu : Builder {
    using Builder::Builder;
    Word shadow{}, fill{};
    AwardGroup group{};

    void display(Word active) {
        c.set(0, c.i16(active));
        c.set(3, c.r(0) * 0x2c0);
        c.set(0, c.r(3) + 36);
        c.set(3, c.u32(manager.base + c.r(0)));
    }

    enum class Item { competition, general, selected, other };
    void append(Item kind, Word label, Word action, Word item, Word grid, Word back) {
        const bool general = kind == Item::general, other = kind == Item::other;
        const bool selected = kind == Item::selected;
        c.set(0, 16);
        if (!general) c.set(other ? 12 : 11, 1);
        if (general) c.set(3, 1);
        c.put32(c.sp() + 0x38, 16);
        if (other) c.set({{11, label}, {3, 0}});
        else if (!general) c.set(3, label);
        c.set(0, other ? 2 : 0);
        c.set(4, selected ? 0x2002 : 2);
        const Word colour = keep(general ? 9 : other ? 7 : 8, c.u16(fill));
        c.set({{5, 0}, {6, 0}});
        c.put32(c.sp() + 0x3c, colour);
        c.set({{7, 0}, {8, 0}, {9, 0}, {10, 0}});
        c.put32(c.sp() + 0x40, keep(general ? 11 : other ? 15 : 12, c.u16(accent)));
        c.put32(c.sp() + 0x44, 1);
        c.put32(c.sp() + 0x48, 1);
        c.put32(c.sp() + 0x4c, keep(general ? 3 : other ? 12 : 11, c.u16(shadow)));
        c.put32(c.sp() + 0x50, label);
        c.put32(c.sp() + 0x54, 0);
        c.put32(c.sp() + 0x58, action);
        c.put32(c.sp() + 0x5c, item);
        c.put32(c.sp() + 0x60, grid);
        display(other || selected ? c.r(18) : manager.active());
        invoke<0x10719740>(back);
    }
};

// Keep the ordinal of the current award within a contiguous run of
// one competition. A shorter destination defaults to its first prize.
struct Competitions : Menu {
    using Menu::Menu;

    Word ordinal() {
        load(4, -0x7bb4);
        c.set(16, Word(-1));
        const Word category = keep(0, c.u32(current.category()));
        c.set(6, 0);
        const Word awards = keep(4, c.u32(c.r(4)));
        c.set(0, category * 4);
        const Word groups = keep(4, c.u32(awards + 8));
        group.base = keep(22, c.u32(groups + category * 4));
        for (Word distance = 0;; ++distance) {
            c.set(6, distance);
            const Word number = keep(4, c.u32(current.number()));
            const Word position = keep(18, std::int8_t(distance));
            const Word index = keep(0, number - position);
            record(index);
            if (Int(index) <= 0) return position;
            c.set(4, index);
            const Word list = keep(5, c.u32(group.prizes()));
            c.set(4, index - 1);
            const Word competition = keep(0, c.u32(current.competition()));
            const Word offset = keep(4, (index - 1) * 4);
            const Award previous{keep(4, c.u32(list + offset))};
            const Word other = keep(4, c.u32(previous.competition()));
            c.compare_logical(0, other, competition);
            if (other != competition) return position;
        }
    }

    // Both passes compare adjacent competitions. The entry pointer
    // walks forward in words even when the signed byte index wraps.
    bool startsRun(Word list, Word index, Award entry) {
        if (!index) return true;
        c.set(0, index - 1);
        const Word competition = keep(4, c.u32(entry.competition()));
        const Word offset = keep(0, (index - 1) * 4);
        const Award previous{keep(3, c.u32(list + offset))};
        const Word other = keep(0, c.u32(previous.competition()));
        c.compare_logical(0, competition, other);
        return competition != other;
    }

    bool hasChoices() {
        Word runs = 0;
        for (Word i = 0;; ++i) {
            c.set({{7, runs}, {8, i}, {5, i * 4}});
            const Word count = keep(0, c.i16(group.count()));
            const Word index = keep(4, std::int8_t(i));
            c.compare(0, Int(index), Int(count));
            if (Int(index) >= Int(count)) break;
            const Word list = keep(6, c.u32(group.prizes()));
            record(keep(0, index));
            const Award entry{keep(3, c.u32(list + i * 4))};
            if (startsRun(list, index, entry)) ++runs;
        }
        const Word choices = keep(0, std::int8_t(runs));
        c.compare(0, Int(choices), 2);
        return Int(choices) >= 2;
    }

    void create() {
        c.set(0, 0);
        c.put32(c.sp() + 0x38, 1);
        c.put32(c.sp() + 0x3c, c.r(30));
        for (Word offset : {0x40, 0x44, 0x48}) c.put32(c.sp() + offset, 0);
        const Word button = invoke<0x10744430>(0x10002ff8, {manager.base, 105, 15, 120, 35, 48, c.r(29), 12});
        c.set({{4, 0}, {0, 48}});
        c.put32(c.sp() + 0x38, 0);
        c.set({{5, 0}, {6, 0}});
        c.put32(c.sp() + 0x3c, 48);
        c.set({{7, 0}, {8, 0}, {9, 0}});
        c.set(0, c.u16(fill));
        c.set(10, 0);
        c.put32(c.sp() + 0x40, c.r(0));
        c.put32(c.sp() + 0x44, button);
        display(manager.active());
        c.set(16, invoke<0x107198c0>(0x10003044));
    }

    void choose(Award first, Word index, Word position) {
        const Word grid = keep(0, std::int16_t(c.r(16)));
        c.compare(0, Int(grid), -1);
        if (grid == Word(-1)) create();
        const Word count = keep(0, c.i16(group.count()));
        const Word destination = keep(3, index + position);
        c.compare(0, Int(destination), Int(count));
        Award chosen = first;
        if (Int(destination) < Int(count)) {
            const Word list = keep(4, c.u32(group.prizes()));
            const Word offset = keep(3, destination * 4);
            const Word competition = keep(0, c.u32(first.competition()));
            const Award candidate{keep(4, c.u32(list + offset))};
            const Word other = keep(3, c.u32(candidate.competition()));
            c.compare_logical(0, other, competition);
            if (other == competition) chosen.base = keep(21, candidate.base);
        }
        const Word competition = keep(3, c.u32(chosen.competition()));
        if (present(competition)) append(Item::competition, competition + 77, c.r(31), chosen.base, c.r(16), 0x100030fc);
        else {
            invoke<0x10727890>(0x1000310c, {message, pool + 0xda});
            append(Item::general, message, c.r(31), chosen.base, c.r(16), 0x10003180);
        }
    }

    Word populate() {
        const Word position = ordinal();
        if (!hasChoices()) return 0;
        for (Word i = 0;; ++i) {
            c.set({{17, i}, {20, i * 4}});
            const Word count = keep(0, c.i16(group.count()));
            const Word index = keep(19, std::int8_t(i));
            c.compare(0, Int(index), Int(count));
            if (Int(index) >= Int(count)) return 1;
            const Word list = keep(3, c.u32(group.prizes()));
            record(keep(0, index));
            const Award entry{keep(21, c.u32(list + i * 4))};
            if (startsRun(list, index, entry)) choose(entry, index, position);
        }
    }
};

inline void awardMenu(State& s, Port* port) {
    Competitions f(s, 0x10002e10, port);
    auto& c = f.c;
    f.save<16>();
    f.current = Award{c.r(3)};
    f.present(f.current.base);
    f.shadow = f.load(23, -0x7bd4);
    f.accent = f.load(24, -0x7bd0);
    c.set(29, c.r(4));
    f.fill = f.load(25, -0x7bcc);
    c.set(30, c.r(5));
    f.message = f.load(26, -0x7bb8);
    c.set(31, c.r(6));
    f.manager.base = f.load(27, -0x7bb0);
    const Word error = f.load(16, -0x7ba8);
    f.pool = f.load(28, -0x5a10);
    f.push(0xd0);
    if (!f.current.base) {
        source_alert(f, f.pool, error, {1181, 0x70, 0x68, 0x10002e68}, {0, 0x12, 0x1f});
        f.load(4, -0x7bac);
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(4), 0);
        f.finish<16>(0xd0, 0);
    } else f.finish<16>(0xd0, f.populate());
}
} // namespace cm::aot::award_screens
