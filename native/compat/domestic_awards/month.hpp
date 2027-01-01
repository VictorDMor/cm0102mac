#pragma once
#include "rule_fixes.hpp"
#include "group.hpp"
#include "compat/month_award/calendar.hpp"
#include "month_award_adapter.hpp"
#include "month_ratings_adapter.hpp"
#include "staff_records_adapter.hpp"

namespace cm::aot::domestic_awards {
struct Monthly : Call {
    guest::Cpu& c = cpu;
    Group group;
    Monthly(State& state, Word entry, Port* port) : Call(state, entry, port), group{c.r(3)} {}

    // Russia has no annual calendar advance. Polish saves can also
    // have missed a rollover. Derive the season from registered months
    // so a break never clears the previous winners.
    void alignSeason(Word slot, Word month, Word year) {
        if (month >= 12 || !year || slot >= c.u16(group.count()) || !c.u32(group.awards())) return;
        const auto object = c.u32(Group::slot(c.u32(group.awards()), slot));
        if (!object) return;
        const month_award::Award prize{c, object};
        const int size = prize.size();
        if (size <= 0 || size > int(month_award::Award::slots)) return;
        const Word first = c.u8(prize.row(0) + 8);
        if (first >= 12 || (month + 12 - first) % 12 >= Word(size)) return;
        const Word start = year - (month < first);
        const Word current = c.u16(prize.row(0) + 10);
        if (current == start) return;
        // A new group built in spring can start in the coming July.
        // Only an empty calendar may move back to the previous July.
        if (current > start) {
            for (int i = 0; i < size; ++i)
                if (c.u32(prize.row(i)) != Word(-1)) return;
        }
        for (int i = 0; i < size; ++i) {
            const Word row = prize.row(i);
            c.put16(row + 10, start + (c.u8(row + 8) < first));
            c.put32(row, Word(-1));
            c.put32(row + 4, Word(-1));
        }
    }

    bool extraDivision() {
        c.set(3, c.u32(group.nation()));
        c.set(0, c.u8(c.r(3) + 0x120) & 4);
        record(c.r(0));
        return c.r(0);
    }

    // The first manager lookup reads the competition before the
    // staff records. Subsequent lookups do so in reverse order.
    void startManagers(Int firstDivision) {
        save<32>();
        spill(31);
        c.set(4, c.toc(firstDivision));
        spill(30);
        c.set(30, group.address);
        c.set(31, c.toc(-0x7b48));
        push(0x40);
        c.set(4, c.u32(c.r(4)));
        c.set(3, c.u32(c.r(31)));
    }
    void nextDivision(Int cell) {
        c.set(4, c.toc(cell));
        c.set(3, c.u32(c.r(31)));
        c.set(4, c.u32(c.r(4)));
    }
    void manager(Word back, Word slot, unsigned records = 31) {
        owned<try_modern_staff_records>(0x103889e0, back);
        c.set(4, c.r(3));
        record(c.r(4));
        if (!c.r(4)) return;
        c.set(6, c.u32(c.r(records)));
        c.set(5, c.u32(c.r(4) + 0x24));
        c.set(3, c.u32(group.awards()));
        c.set(0, c.u16(c.r(6) + 20));
        c.set(7, c.u16(c.r(6) + 22));
        c.set(3, c.u32(Group::slot(c.r(3), slot)));
        c.set(6, Word(std::int8_t(c.r(0))));
        c.set(4, c.u32(c.r(4)));
        c.set(5, c.u32(c.r(5)));
        owned<try_modern_month_award>(0x10442e10, back + 0x30);
    }
    void player(Word slot, Int age, Word back) {
        c.set(3, c.u32(group.awards()));
        c.set(5, Word(age));
        c.set(4, c.u32(group.ratings()));
        c.set(3, c.u32(Group::slot(c.r(3), slot)));
        owned<try_modern_month_award>(0x10442d60, back);
    }

    // Scotland and Russia select by division directly. A winner without a club
    // still reaches registration, with zero in the club field.
    void scottishPlayer(unsigned competition, Word slot, Int age, Word back) {
        c.set(3, c.u32(group.ratings()));
        c.set(5, Word(age));
        c.set(4, c.u32(c.r(competition)));
        selectAndRegister(slot, back);
    }

    void selectAndRegister(Word slot, Word back) {
        owned<try_modern_month_ratings>(0x10444180, back);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(4, c.u32(c.r(3)));
        c.set(6, c.u32(group.ratings()));
        c.set(0, c.r(4) * 0x70);
        c.set(3, c.u32(c.r(30)));
        c.set(5, c.u16(c.r(6) + 14));
        c.set(6, c.u8(c.r(6) + 12));
        c.set(3, c.r(3) + c.r(0));
        c.set(0, Word(std::int16_t(c.r(5))));
        c.set(3, c.u32(c.r(3) + 0x24));
        c.compare_logical(0, c.r(3), 0);
        c.set(5, c.r(3) ? c.u32(c.r(3)) : 0);
        c.set(3, c.u32(group.awards()));
        c.set(7, c.r(0) & 0xffff);
        c.set(3, c.u32(Group::slot(c.r(3), slot)));
        owned<try_modern_month_award>(0x10442e10, back + 0x50);
    }
};

inline void monthEngland(State& s, Port* port) {
    Monthly call(s, 0x1043e2d0, port);
    call.startManagers(-0x67a0);
    call.manager(0x1043e2fc, 3);
    for (Word league = 1; league < 4; ++league) {
        call.nextDivision(-0x67a0 - 4 * Int(league));
        call.manager(0x1043e2fc + 0x40 * league, 3 + 6 * league);
    }
    if (call.extraDivision()) {
        call.nextDivision(-0x6874);
        call.manager(0x1043e40c, 27);
    }
    for (Word league = 0; league < 4; ++league) {
        call.player(4 + 6 * league, -1, 0x1043e450 + 0x28 * league);
        call.player(5 + 6 * league, 20, 0x1043e464 + 0x28 * league);
    }
    if (call.extraDivision()) {
        call.player(28, -1, 0x1043e500);
        call.player(29, 20, 0x1043e514);
    }
    call.restore<30>(0x40);
}

inline void monthGermany(State& s, Port* port) {
    Monthly call(s, 0x1043fda0, port);
    call.save<32>();
    call.spill(31);
    call.c.set(31, call.group.address);
    call.c.set(5, Word(-1));
    call.push(0x40);
    call.player(7, -1, 0x1043fdc8);
    // Both German divisions award Player of the Month, with no youth prize.
    call.player(11, rule_fixes_enabled() ? -1 : 20, 0x1043fddc);
    call.restore<31>(0x40);
}

inline void monthNorway(State& s, Port* port) {
    Monthly call(s, 0x104479c0, port);
    call.startManagers(-0x6894);
    call.manager(0x104479ec, 6);
    call.nextDivision(-0x6898);
    call.manager(0x10447a2c, 9);
    call.player(7, -1, 0x10447a70);
    call.player(10, -1, 0x10447a84);
    call.restore<30>(0x40);
}

inline void monthScotland(State& s, Port* port) {
    Monthly call(s, 0x10449280, port);
    auto& c = call.c;
    call.save<25>();
    c.set(27, c.toc(-0x67c0));
    c.set(31, call.group.address);
    c.set(25, c.toc(-0x7b48));
    c.set(30, c.toc(-0x7be0));
    c.set(28, c.toc(-0x67cc));
    c.set(29, c.toc(-0x67c8));
    c.set(26, c.toc(-0x67c4));
    call.push(0x60);
    constexpr unsigned divisions[] = {27, 26, 29, 28};
    for (Word league = 0; league < 4; ++league) {
        c.set(3, c.u32(c.r(25)));
        c.set(4, c.u32(c.r(divisions[league])));
        call.manager(0x104492b8 + league * 0x3c, 4 + league * 6, 25);
    }
    for (Word league = 0; league < 4; ++league) {
        call.scottishPlayer(divisions[league], 5 + league * 6, -1, 0x104493ac + league * 0xc0);
        call.scottishPlayer(divisions[league], 6 + league * 6, 21, 0x1044940c + league * 0xc0);
    }
    call.finish<25>(0x60, c.r(3));
}

inline void singlePlayer(State& s, Port* port, Word entry, Word slot) {
    Monthly call(s, entry, port);
    auto& c = call.c;
    call.save<32>();
    c.set(5, Word(-1));
    call.push(0x40);
    c.set(6, c.u32(call.group.awards()));
    c.set(4, c.u32(call.group.ratings()));
    c.set(3, c.u32(Group::slot(c.r(6), slot)));
    call.owned<try_modern_month_award>(0x10442d60, entry + 0x20);
    call.restore<32>(0x40);
}

inline void monthUsa(State& s, Port* port) { singlePlayer(s, port, 0x1044c7a0, 0); }
inline void monthOldFinland(State& s, Port* port) { singlePlayer(s, port, 0x106b2290, 5); }

inline void monthAustralia(State& s, Port* port) {
    Monthly call(s, 0x106ae7a0, port);
    call.startManagers(-0x7a44);
    call.manager(0x106ae7cc, 1);
    call.player(2, -1, 0x106ae810);
    call.player(3, 21, 0x106ae824);
    call.restore<30>(0x40);
}

inline void monthFinland(State& s, Port* port) {
    Monthly call(s, 0x106af940, port);
    call.startManagers(-0x698c);
    call.manager(0x106af96c, 6);
    call.nextDivision(-0x699c);
    call.manager(0x106af9ac, 11);
    call.player(5, -1, 0x106af9f0);
    call.player(10, -1, 0x106afa04);
    call.restore<30>(0x40);
}

// Ireland adds a player award before the two manager selections.
inline void monthIreland(State& s, Port* port) {
    Monthly call(s, 0x106b0e10, port);
    call.save<32>();
    call.spill(31);
    call.c.set(31, call.c.toc(-0x7b48));
    call.c.set(5, Word(-1));
    call.spill(30);
    call.c.set(30, call.group.address);
    call.push(0x40);
    call.player(3, -1, 0x106b0e40);
    call.nextDivision(-0x69b0);
    call.manager(0x106b0e50, 10);
    call.nextDivision(-0x69b4);
    call.manager(0x106b0e90, 17);
    call.restore<30>(0x40);
}

inline void monthNorthernIreland(State& s, Port* port) {
    Monthly call(s, 0x106b1900, port);
    call.startManagers(-0x6a4c);
    call.manager(0x106b192c, 6);
    call.nextDivision(-0x6a50);
    call.manager(0x106b196c, 12);
    call.restore<30>(0x40);
}

inline void monthOldIreland(State& s, Port* port) {
    Monthly call(s, 0x106b3eb0, port);
    call.startManagers(-0x69b0);
    call.manager(0x106b3edc, 9);
    call.nextDivision(-0x69b4);
    call.manager(0x106b3f1c, 16);
    call.restore<30>(0x40);
}

inline void monthPoland(State& s, Port* port) {
    Monthly call(s, 0x106b46d0, port);
    call.startManagers(-0x7b58);
    if (rule_fixes_enabled()) {
        const Word records = call.c.r(3);
        const auto month = call.c.u16(records + 20);
        for (Word slot : {4, 9}) call.alignSeason(slot, month, call.c.u16(records + 22));
    }
    call.manager(0x106b46fc, 4);
    call.nextDivision(-0x69fc);
    call.manager(0x106b473c, 9);
    call.restore<30>(0x40);
}

inline void monthRussia(State& s, Port* port) {
    Monthly call(s, 0x106b4da0, port);
    auto& c = call.c;
    call.save<32>();
    call.spill(31);
    c.set(31, call.group.address);
    call.spill(30);
    c.set(30, c.toc(-0x7be0));
    call.push(0x40);
    c.set(3, c.u32(call.group.ratings()));
    c.set(0, c.u8(c.r(3) + 12));
    c.compare(0, Int(c.r(0)), 5);
    if (c.r(0) != 5) {
        if (rule_fixes_enabled())
            for (Word slot : {3, 6}) call.alignSeason(slot, c.r(0), c.u16(c.r(3) + 14));
        c.set(4, c.toc(-0x6acc));
        c.set(5, Word(-1));
        c.set(4, c.u32(c.r(4)));
        call.selectAndRegister(3, 0x106b4ddc);
        c.set(4, c.toc(-0x6ac8));
        c.set(5, Word(-1));
        c.set(3, c.u32(call.group.ratings()));
        c.set(4, c.u32(c.r(4)));
        call.selectAndRegister(6, 0x106b4e40);
    }
    call.restore<30>(0x40);
}

inline void monthWales(State& s, Port* port) {
    Monthly call(s, 0x106b5a70, port);
    call.startManagers(-0x6ae8);
    call.manager(0x106b5a9c, 5);
    call.restore<30>(0x40);
}
} // namespace cm::aot::domestic_awards
