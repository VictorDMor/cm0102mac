#pragma once
#include "squad.hpp"

namespace cm::aot::staff_records {
// All three events use the league the team just played in for the
// history. Promotion may instead weight the manager's reputation with an
// associated competition. The percentages still use the original league.
template<unsigned Code> struct League : SquadEvent {
    using SquadEvent::SquadEvent;
    static constexpr bool title = Code == 5, promoted = Code == 8;
    static constexpr auto layout = title ? leagueWin : promoted ? goingUp : goingDown;
    static constexpr unsigned side = layout.team, date = layout.date, factors = layout.factors;
    static constexpr unsigned competition = title ? 28 : promoted ? 25 : 31, year = title ? 19 : 22;
    static constexpr unsigned leap = title ? 20 : promoted ? 26 : 21;
    static constexpr Word note = title ? 0xbc : 0x94, clubEntry = title ? 0x88 : 0x60;
    Word team() const { return c.r(side); }
    Word league() const { return c.r(competition); }
    Word rating() const { return Word(c.i16(league() + 24)); }

    void prepare() {
        if constexpr (!title) c.set(3, at(note));
        owned<try_modern_date>(0x10715880, title ? 0x10381da8 : promoted ? 0x1038238c : 0x10382ef4);
        c.set(3, c.u8(c.r(date) + 4));
        c.set(0, Code);
        c.set(5, c.u16(c.r(date) + 2));
        c.set(year, c.r(date) + 2);
        c.set(4, Word(c.i16(c.r(date))));
        c.set(leap, c.r(date) + 4);
        c.put16(at(note) + 2, c.r(5));
        c.put16(at(note), c.r(4));
        c.put8(at(note) + 4, c.r(3));
        c.put8(at(note) + type, Code);
        indirect(team(), at(note) + club);
        constexpr unsigned id = title ? 5 : 0;
        c.set(id, c.u32(league()));
        c.put32(at(note) + data, c.r(id));
    }
    void clubRecord() {
        initialize(title ? 0x1038224c : promoted ? 0x10382838 : 0x103833bc, clubEntry);
        clubHeader(clubEntry, Code, date, year, leap, side);
        indirect(league(), at(clubEntry + 12));
        submitClub(title ? 0x10382284 : promoted ? 0x10382870 : 0x103833f4);
    }
    void attendance() {
        // Test the existing maximum, then add the whole increment.
        constexpr unsigned temp = title ? 4 : 3, limit = temp + 1;
        c.set(temp, 0x20000);
        c.set(limit, c.u32(team() + 16));
        c.set(0, 150000);
        c.compare(0, Int(c.r(limit)), 150000);
        if (Int(c.r(limit)) >= 150000) return;
        c.set(temp, c.u32(team() + 8));
        c.set(0, c.r(temp) + 500);
        c.compare(0, Int(c.r(limit)), Int(c.r(0)));
        if (Int(c.r(limit)) >= Int(c.r(0))) return;
        c.set(0, rating());
        c.set(0, c.r(limit) + c.r(0) * (title ? 20 : 10));
        c.put32(team() + 16, c.r(0));
    }
    void changeDivision() {
        c.set(3, Word(c.i16(team() + reputation)));
        c.set(0, c.r(3) + (promoted ? 500 : -500));
        c.put16(team() + reputation, c.r(0));
        c.set(0, Word(c.i16(team() + reputation)));
        c.compare(0, Int(c.r(0)), promoted ? 10000 : 750);
        if (promoted ? Int(c.r(0)) > 10000 : Int(c.r(0)) < 750) {
            c.set(0, promoted ? 10000 : 750);
            c.put16(team() + reputation, c.r(0));
        }
        if constexpr (promoted) attendance();
    }
    void promotionPoints() {
        c.set(5, rating());
        c.set(4, 0x51ec0000);
        c.set(6, byte(c.r(21)));
        c.set(0, c.u32(c.r(3) + 192));
        c.set(5, c.r(5) * 2500);
        c.set(7, 0x51eb851f);
        // Divide the wrapped signed product by 100, toward zero.
        const Word upper = high(c.r(7), c.r(6) * c.r(5));
        carry(upper, 5);
        c.set(4, Word(Int(upper) >> 5));
        c.set(5, c.r(4) >> 31);
        c.set(4, c.r(4) + c.r(5));
        addPoints(c.r(3) + 192, 4);
        points(196, 4, 3);
        points(212, 4, 3);
    }
    void championPoints() {
        c.set(4, Word(c.i16(c.r(3) + 146)));
        c.set(0, c.r(4) + 1);
        c.put16(c.r(3) + 146, c.r(0));
        c.set(4, rating());
        c.set(0, c.u32(c.r(3) + 192));
        c.set(4, c.r(4) * 5000);
        addPoints(c.r(3) + 192, 4);
        points(212, 4, 3);
        points(196, 4, 3);
    }
    void officials(auto ratings) {
        c.set(3, c.u32(team() + 144));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            c.set(0, c.u32(c.r(3) + 28));
            c.compare_logical(0, c.r(0), 0);
            if (c.r(0)) ratings();
            c.set(4, c.u32(team() + 144));
            submit(c.r(4), title ? 0x10381fe8 : promoted ? 0x10382654 : 0x10383088, note);
            if constexpr (title || promoted) {
                c.set(4, c.u32(team() + 144));
                c.set({{3, records.address}, {5, 1}});
                owned<try_modern_staff_records>(0x103883d0, title ? 0x10381ff8 : 0x10382664);
                c.compare_logical(0, c.r(3), 0);
                if (c.r(3)) {
                    if constexpr (title) championPoints();
                    else promotionPoints();
                }
            }
        }
        c.set(4, c.u32(team() + 128));
        c.compare_logical(0, c.r(4), 0);
        if (c.r(4)) submit(c.r(4), title ? 0x10382050 : promoted ? 0x103826d0 : 0x103830a0, note);
    }
};
} // namespace cm::aot::staff_records
