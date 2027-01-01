#pragma once
#include "spells.hpp"
#include "database_adapter.hpp"
#include "league_base_adapter.hpp"

namespace cm::aot::staff_records {
struct Job : Spells<true> {
    using Spells::Spells;
    Word team() const { return c.r(27); }
    Word status() const { return Word(std::int8_t(c.r(28))); }

    bool empty(Word field, unsigned reg = 0) {
        c.set(reg, c.u32(row() + field));
        c.compare(0, Int(c.r(reg)), -1);
        return c.r(reg) == Word(-1);
    }
    void updateSpells() {
        if (empty(shortest, 3) || empty(current)) snapshot(shortest);
        else {
            c.compare(0, Int(c.r(3)), Int(c.r(0)));
            if (c.r(3) == c.r(0) && sameStart()) {
                c.put16(row() + shortest + 14, c.r(6));
                c.set(0, Word(c.i16(today())));
                c.put16(row() + shortest + 12, c.r(0));
                c.set(0, c.u8(today() + 4));
                c.put8(row() + shortest + 16, c.r(0));
            } else compareDuration(shortest, 0x10382a34);
        }
        if (empty(longest) || empty(current)) snapshot(longest);
        else compareDuration(longest, 0x10382aec);
    }
    void lookup(Word back) {
        c.set({{3, records.address}, {4, person()}, {5, 1}});
        owned<try_modern_staff_records>(0x103883d0, back);
    }
    void clubJob() {
        lookup(0x10382940);
        c.set(31, c.r(3));
        record(row());
        if (!row()) return;
        if (!beforeStart()) updateSpells();
        c.set(0, status());
        c.set(3, Word(-1));
        c.compare(0, Int(c.r(0)), 1);
        c.put32(row() + current, c.r(3));
        if (c.r(0) != 1) return;
        c.set(0, c.u32(team()));
        c.set({{3, at(0x48)}, {4, 13}, {5, 11}});
        c.put32(row() + current, c.r(0));
        c.set({{6, 1975}, {7, Word(-1)}});
        date(row() + current + 4, today(), c.r(year));
        owned<try_modern_date>(0x107156f0, 0x10382bc8);
        date(row() + current + 12, at(0x48));
        c.set(3, c.u8(row() + 188));
        c.set(0, c.r(3) + 1);
        c.put8(row() + 188, c.r(0));
    }
    void nationalJob() {
        c.set(0, status());
        c.compare(0, Int(c.r(0)), 1);
        if (c.r(0) != 1) return;
        lookup(0x10382c0c);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(4, c.u8(c.r(3) + 189));
        c.set(0, c.r(4) + 1);
        c.put8(c.r(3) + 189, c.r(0));
    }

    void employment() {
        const Word note = at(0xe4);
        initialize(0x10382c28, 0xe4);
        c.set(6, c.u8(today() + 4));
        c.set(0, 150);
        c.set(4, c.u16(today() + 2));
        c.set(28, status());
        c.set(7, Word(c.i16(today())));
        c.set(29, today() + 2);
        c.put16(note + 2, c.r(4));
        c.set({{31, today() + 4}, {3, records.address}, {4, person()}});
        c.put16(note, c.r(7));
        c.set(5, note);
        c.put8(note + 4, c.r(6));
        c.put8(note + type, 150);
        indirect(team(), note + club);
        c.put32(note + data, c.r(28));
        append(0x10382c70);
    }
    void chairman() {
        c.set(0, c.u32(team() + 128));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return;
        const Word note = at(0xac);
        initialize(0x10382c84, 0xac);
        c.set(4, c.u8(c.r(31)));
        c.set(0, 151);
        c.set(5, c.u16(c.r(year)));
        c.set(3, records.address);
        c.set(6, Word(c.i16(today())));
        c.put16(note + 2, c.r(5));
        c.set(5, note);
        c.put16(note, c.r(6));
        c.put8(note + 4, c.r(4));
        c.put8(note + type, 151);
        indirect(team(), note + club);
        c.put32(note + data, c.r(28));
        indirect(person(), note + data + 4);
        name(4, person(), note + data + 8);
        c.set(4, c.u32(team() + 128));
        append(0x10382cec);
    }
    void teamNote() {
        initialize(0x10382cf4, 0x78);
        clubHeader(0x78, 150, 30, 29, 31, 27);
        indirect(person(), at(0x84));
        name(6, person(), at(0x88));
        c.put32(at(0x94), c.r(28));
        submitClub(0x10382d54);
    }
    void run() {
        save<24>();
        c.set(27, c.r(5));
        record(team());
        c.set(30, c.toc(-0x7b80));
        c.set(29, c.toc(-0x7ba8));
        c.set(25, records.address);
        c.set(24, c.toc(-0x4d94));
        c.set({{26, c.r(4)}, {28, c.r(6)}});
        push(0x140);
        if (team()) c.compare_logical(0, person(), 0);
        if (!team() || !person()) {
            alert(24, 29, {0x3b1, 0x58, 0x50, 0x103828e0});
            stop(3, false);
        } else {
            c.set(3, team());
            owned<try_modern_database>(0x100c7d00, 0x10382928);
            c.set(0, Word(std::int8_t(c.r(3))));
            record(c.r(0));
            if (c.r(0)) nationalJob();
            else clubJob();
            employment();
            chairman();
            teamNote();
        }
        finish<24>(0x140, c.r(3));
    }
};
inline void managerChange(State& s, Port* p) { Job(s, 0x10382890, p).run(); }

struct LeaguePositions : Event {
    using Event::Event;
    void run() {
        save<32>();
        spill(31);
        c.set(31, c.toc(-0x7b80));
        spill(30);
        spill(29);
        c.set(29, c.r(4));
        spill(28);
        c.set(28, records.address);
        push(0x80);
        initialize(0x10382da0);
        c.set(3, c.u8(c.r(31) + 4));
        c.set(0, 10);
        c.set(5, c.u16(c.r(31) + 2));
        c.set(30, 0);
        c.set(4, Word(c.i16(c.r(31))));
        c.put16(at() + 2, c.r(5));
        c.put16(at(), c.r(4));
        c.put8(at() + 4, c.r(3));
        c.put8(at() + type, 10);
        c.set(3, c.u32(c.r(29) + 4));
        indirect(c.r(3), at() + data);
        c.set(0, Word(c.i16(c.r(29) + 58)));
        c.put32(at() + data + 4, c.r(0));
        for (;;) {
            c.set(0, Word(c.i16(c.r(29) + 62)));
            c.set(3, Word(std::int16_t(c.r(30))));
            c.compare(0, Int(c.r(3)), Int(c.r(0)));
            if (Int(c.r(3)) >= Int(c.r(0))) break;
            c.set({{31, c.r(3)}, {3, c.r(29)}, {4, c.r(3)}});
            owned<try_modern_league_base>(0x1049ea00, 0x10382dec);
            c.set(4, c.u32(c.r(3)));
            c.set(0, c.r(31) + 1);
            c.set(3, c.u32(c.r(4)));
            c.put32(at() + club, c.r(3));
            c.put32(at() + data + 8, c.r(0));
            c.set(4, c.u32(c.r(4) + 144));
            c.compare_logical(0, c.r(4), 0);
            if (c.r(4)) submit(c.r(4), 0x10382e18);
            c.set(30, c.r(30) + 1);
        }
        restore<28>(0x80);
    }
};
inline void leaguePositions(State& s, Port* p) { LeaguePositions(s, 0x10382d70, p).run(); }
} // namespace cm::aot::staff_records
