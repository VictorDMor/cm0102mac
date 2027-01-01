#pragma once
#include "squad.hpp"
#include "rule_fixes.hpp"
#include <algorithm>
#include <bit>

namespace cm::aot::staff_records {
// The three podium places share a match report. Club reputation is
// updated directly. The manager's three ratings travel in the match
// summary until match_day applies them to staff.
template<unsigned Place> struct Final : SquadEvent {
    using SquadEvent::SquadEvent;
    static constexpr bool won = Place == 0, second = Place == 1;
    static constexpr unsigned first = won ? 15 : second ? 20 : 19;
    static constexpr Word frame = won ? 0x150 : second ? 0x130 : 0x140;
    static constexpr unsigned side = won ? 29 : second ? 31 : 30, match = won ? 30 : second ? 24 : 31;
    static constexpr unsigned stats = second ? 25 : 24, factors = won ? 27 : 21, competition = won ? 31 : second ? 27 : 26;
    static constexpr unsigned staff = won ? 21 : second ? 28 : 27, count = won ? 23 : second ? 29 : 28;
    static constexpr unsigned year = won ? 19 : 23, leap = won ? 20 : second ? 26 : 25;
    static constexpr unsigned weight = won ? 18 : second ? 20 : 19, queue = won ? 17 : 20;
    static constexpr Word reward = won ? 400 : second ? 300 : 200, maximum = won ? 750 : second ? 350 : 200;
    static constexpr Word length = 0x664, note = 0x94;
    Word team() const { return c.r(side); }
    Word fixture() const { return c.r(match); }
    Word cup() const { return c.r(competition); }
    Word level() const { return Word(c.i16(cup() + 24)); }

    void start() {
        save<first>();
        c.set(side, c.r(4));
        record(team());
        if constexpr (won) {
            c.set(17, c.toc(-0x7a64));
            c.set(16, c.toc(-0x7b94));
            c.set(28, records.address);
            c.set(25, c.toc(-0x7b40));
            c.set(30, c.r(5));
            c.set(26, c.toc(-0x7b7c));
            c.set(24, c.r(6));
            c.set(22, c.toc(-0x7b80));
            c.set(27, c.toc(-0x4d98));
            c.set(21, c.toc(-0x7be0));
            c.set(23, c.toc(-0x7be4));
            c.set(18, c.toc(-0x7ba8));
        } else {
            if constexpr (!second) c.set(20, c.toc(-0x7a64));
            c.set(22, c.toc(-0x7b80));
            if constexpr (!second) c.set(29, records.address);
            c.set(21, c.toc(-0x4d98));
            if constexpr (second) c.set(30, records.address);
            else c.set(31, c.r(5));
            c.set(staff, c.toc(-0x7be0));
            if constexpr (second) c.set(24, c.r(5));
            else c.set(24, c.r(6));
            c.set(count, c.toc(-0x7be4));
            if constexpr (second) c.set(25, c.r(6));
            c.set(23, c.toc(-0x7ba8));
        }
        c.set(first, c.toc(-0x4d94));
        push(frame);
    }
    bool valid() {
        if (team()) {
            c.compare_logical(0, fixture(), 0);
            if (fixture()) {
                c.compare_logical(0, c.r(stats), 0);
                if (c.r(stats)) return true;
            }
        }
        alert(first, won ? 18 : 23, {won ? 0x51eu : second ? 0x5f6u : 0x67bu, 0x40, 0x38,
                                    won ? 0x10383484u : second ? 0x10383bd4u : 0x10384088u});
        stop(3, false);
        return false;
    }
    void clubRating() {
        constexpr unsigned initial = won ? 4 : 3;
        c.set(won ? 3 : competition, c.u32(fixture() + 20));
        c.set(initial, Word(c.i16(team() + reputation)));
        const Int before = Int(c.r(initial));
        c.set(0, Word(c.i16(c.r(won ? 3 : competition) + 24)));
        if constexpr (won) c.set(31, c.r(3));
        c.set(0, c.r(0) * 500);
        c.compare(0, Int(c.r(initial)), Int(c.r(0)));
        if (Int(c.r(initial)) >= Int(c.r(0))) return;
        c.set(3, c.r(0) - c.r(initial));
        c.set(0, maximum);
        c.compare(0, Int(c.r(3)), maximum);
        if (Int(c.r(3)) <= Int(maximum)) c.set(0, c.r(3));
        c.set(3, Word(c.i16(team() + reputation)));
        c.set(0, c.r(3) + half(c.r(0)));
        c.put16(team() + reputation, c.r(0));
        c.set(3, Word(c.i16(team() + reputation)));
        c.compare(0, Int(c.r(3)), 1);
        if (Int(c.r(3)) < 1) c.set(0, 1);
        else {
            c.compare(0, Int(c.r(3)), 10000);
            c.set(0, Int(c.r(3)) > 10000 ? 10000 : c.r(3));
        }
        c.put16(team() + reputation, c.r(0));
        // Match day will replace the club rating with this side's pending
        // target. Carry only the actual podium gain into that target.
        if (rule_fixes_enabled()) {
            const bool away = c.u32(fixture() + 32) == team();
            if (!away && c.u32(fixture() + 28) != team()) return;
            const Word target = c.r(stats) + (away ? length : 0) + 402;
            const Int gain = Int(c.r(0)) - before;
            c.put16(target, std::clamp<Int>(c.i16(target) + gain, 1, 10000));
        }
    }
    void prepare() {
        initialize(won ? 0x10383534 : second ? 0x10383c80 : 0x10384134, note);
        c.set(3, c.u8(c.r(22) + 4));
        c.set(0, Place);
        c.set(5, c.u16(c.r(22) + 2));
        c.set(year, c.r(22) + 2);
        c.set(4, Word(c.i16(c.r(22))));
        c.set(leap, c.r(22) + 4);
        c.put16(at(note) + 2, c.r(5));
        c.put16(at(note), c.r(4));
        c.put8(at(note) + 4, c.r(3));
        c.put8(at(note) + type, Place);
        indirect(team(), at(note) + club);
        c.set(3, c.u32(fixture() + 20));
        indirect(c.r(3), at(note) + data);
    }

    void weights() {
        c.set(4, c.toc(-0x7b5c));
        c.set(0, c.u32(fixture()));
        c.set(4, c.u32(c.r(4)));
        c.set(0, c.r(0) * 4);
        c.set(4, c.u32(c.r(4) + c.r(0)));
        c.set(0, c.u8(c.r(4) + 66));
        c.compare(0, Int(c.r(0)), 1);
        if (c.r(0) != 1) {
            c.set({{0, reward}, {weight, reward}});
            return;
        }
        c.set(4, c.u32(team() + 44));
        c.set({{weight, reward / 2}, {5, 1}});
        owned<try_modern_database>(0x100cab10, won ? 0x103835bc : second ? 0x10383d08 : 0x103841bc);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        c.set(0, c.r(0) ? reward / 2 : reward);
    }
    void raise(Word field, Word scratch) {
        const bool initial = field == 396;
        if (initial) {
            c.set(4, level());
            c.set(3, 0x43300000);
            c.set(5, c.u32(fixture() + 32));
            c.set(4, c.r(4) * reward);
            c.put32(at(scratch), c.r(3));
            if constexpr (won) c.set(5, team() - c.r(5));
            c.set_f(2, c.f64(c.r(factors) + 24));
            if constexpr (!won) c.set(5, team() - c.r(5));
            c.set_f(0, c.f64(c.r(factors) + 8));
            c.set(3, c.r(4) ^ 0x80000000);
            c.put32(at(scratch + 4), c.r(3));
        } else {
            c.set(3, 0x43300000);
            c.set(0, half(c.r(field == 398 ? 0 : weight)));
            c.set_f(2, c.f64(c.r(factors) + 24));
            c.set(4, level());
            c.set(5, c.u32(fixture() + 32));
            c.set(4, c.r(4) * c.r(0));
            c.put32(at(scratch), c.r(3));
            c.set(3, team() - c.r(5));
            c.set_f(0, c.f64(c.r(factors) + 8));
            c.set(5, std::countl_zero(c.r(3)));
            c.set(3, c.r(4) ^ 0x80000000);
            c.put32(at(scratch + 4), c.r(3));
        }
        const bool away = initial ? !c.r(5) : c.r(5) == 32;
        c.set(3, away);
        if (!initial) c.set(3, c.r(3) * length);
        c.set_f(1, c.f64(at(scratch)));
        if (initial) c.set(3, c.r(3) * length);
        guest::Fpu fp(c);
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set(5, c.r(stats) + c.r(3));
        c.set(4, Word(c.i16(c.r(5) + field)));
        c.set_f(0, fp.fdiv(c.f(1), c.f(0)));
        c.put64(at(scratch - 8), fp.fctiwz(0, c.f(0)));
        c.set(3, c.u32(at(scratch - 4)));
        c.set(3, c.r(4) + c.r(3));
        c.put16(c.r(5) + field, c.r(3));
    }
    void floor(Word field) {
        const bool initial = field == 396;
        const unsigned target = initial ? 6 : 4, value = initial ? 5 : 0;
        c.set(3, c.u32(fixture() + 32));
        c.set(4, level());
        const Word offset = c.r(3) == team() ? length : 0;
        c.set(4, c.r(4) * (initial ? reward : c.r(0)));
        if (!initial) {
            c.set(0, offset);
            c.set(3, half(c.r(4)));
        } else c.set(3, offset);
        c.set(target, c.r(stats) + offset);
        c.set(value, Word(c.i16(c.r(target) + field)));
        if (initial) c.set(3, half(c.r(4)));
        c.compare(0, Int(c.r(3)), Int(c.r(value)));
        if (Int(c.r(3)) <= Int(c.r(value))) {
            c.compare(0, Int(c.r(value)), 10000);
            c.set(3, Int(c.r(value)) > 10000 ? 10000 : c.r(value));
        }
        c.put16(c.r(target) + field, c.r(3));
    }
    void ratings() {
        weights();
        // Each pass selects the side again before applying the floor.
        // Both the rating and its floor are signed 16-bit values.
        for (Word i = 0; i < 3; ++i) {
            raise(396 + i * 2, 0xf4 - i * 16);
            floor(396 + i * 2);
        }
    }
    void trophy() {
        manager(team(), 0x103837f0, 18);
        if (!c.r(18)) return;
        c.set(3, Word(c.i16(c.r(18) + 144)));
        c.set(0, 0x43300000);
        c.put32(at(0xcc), c.r(0));
        c.set(0, c.r(3) + 1);
        c.set_f(1, c.f64(c.r(factors) + 24));
        c.put16(c.r(18) + 144, c.r(0));
        c.set_f(2, c.f64(c.r(factors) + 48));
        c.set(3, c.u32(fixture() + 20));
        c.set(0, Word(c.i16(c.r(3) + 24)) ^ 0x80000000);
        c.put32(at(0xd0), c.r(0));
        c.set_f(0, c.f64(at(0xcc)));
        guest::Fpu fp(c);
        c.set_f(1, fp.fsub(c.f(0), c.f(1)));
        power(0x10383830);
        c.set_f(0, c.f64(c.r(factors) + 56));
        c.set(3, team());
        c.set(0, c.u32(c.r(18) + 192));
        c.set_f(0, fp.fmul(c.f(1), c.f(0)));
        c.put64(at(0xd4), fp.fctiwz(0, c.f(0)));
        c.set(15, c.u32(at(0xd8)));
        addPoints(c.r(18) + 192, 15);
        points(212, 15, 18);
        category(0x10383868, 15, 18);
    }
    void officials() {
        c.set(3, c.u32(team() + 144));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            c.set(0, c.u32(c.r(3) + 28));
            c.compare_logical(0, c.r(0), 0);
            if (c.r(0)) ratings();
            c.set(4, c.u32(team() + 144));
            submit(c.r(4), won ? 0x103837e0 : second ? 0x10383f2c : 0x103843e0, note);
            if constexpr (won) trophy();
        }
        c.set(4, c.u32(team() + 128));
        c.compare_logical(0, c.r(4), 0);
        if (c.r(4)) submit(c.r(4), won ? 0x103838a4 : second ? 0x10383f44 : 0x103843f8, note);
    }

    // Unlike the monthly ratings, this list includes unused substitutes.
    void player(Word address) {
        c.set(0, c.u32(address));
        c.compare(0, Int(c.r(0)), -1);
        if (c.r(0) == Word(-1)) return;
        c.set(0, c.r(0) * 112);
        c.set(3, c.u32(c.r(staff)));
        c.set(4, c.r(3) + c.r(0));
        record(c.r(4));
        if (c.r(4)) {
            c.set(3, c.u32(c.r(4)));
            c.set(0, c.u32(c.r(count)));
            c.compare(0, Int(c.r(3)), Int(c.r(0)));
            if (Int(c.r(3)) >= Int(c.r(0))) return;
        }
        c.set(0, c.u32(team() + 144));
        c.compare_logical(0, c.r(4), c.r(0));
        if (c.r(4) != c.r(0)) submit(c.r(4), won ? 0x10383914 : second ? 0x10383fb4 : 0x10384464, note);
    }
    void lineup() {
        constexpr unsigned slot = won ? 15 : second ? 20 : 21, index = won ? 18 : second ? 21 : 19;
        c.set(0, c.u32(fixture() + 28));
        c.set(index, 0);
        c.set(0, c.r(0) != team());
        c.set(3, c.r(0) * length);
        c.set(slot, c.r(stats) + c.r(3) + 404);
        do {
            player(c.r(slot));
            c.set(index, c.r(index) + 1);
            c.set(slot, c.r(slot) + 76);
            c.compare(0, Int(c.r(index)), 20);
        } while (Int(c.r(index)) < 20);
    }
    void winners() {
        c.set({{21, 0}, {18, 0}});
        for (;;) {
            c.compare(0, Int(c.r(21)), 50);
            if (Int(c.r(21)) >= 50) return;
            c.set(3, level());
            c.set(0, Word(c.i16(team() + reputation)));
            c.set(3, c.r(3) * 400);
            c.compare(0, Int(c.r(3)), Int(c.r(0)));
            if (Int(c.r(3)) < Int(c.r(0))) return;
            celebrate(cupWin, 18, 0x10383984);
            c.set(18, c.r(18) + 4);
            c.set(21, c.r(21) + 1);
        }
    }
    void retire() {
        c.set(3, c.u32(c.r(queue)));
        c.set(4, c.u32(fixture() + 20));
        owned<try_modern_national_teams>(0x102aed80, won ? 0x10383aa8 : 0x10384480);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        if (!c.r(0)) return;
        if constexpr (won) {
            c.set(3, c.u32(c.r(queue)));
            c.set(4, c.u32(fixture() + 20));
            owned<try_modern_national_teams>(0x102b70a0, 0x10383abc);
        } else {
            for (Word field : {28, 32}) {
                c.set(3, c.u32(c.r(queue)));
                c.set(4, c.u32(fixture() + field));
                c.set(5, c.u32(fixture() + 20));
                owned<try_modern_national_teams>(0x102b7140, field == 28 ? 0x10384498 : 0x103844a8);
            }
        }
    }
    void run() {
        start();
        if (valid()) {
            clubRating();
            prepare();
            officials();
            lineup();
            if constexpr (won) winners();
            if constexpr (!second) retire();
            initialize(won ? 0x10383ac4 : second ? 0x10383fcc : 0x103844b0, 0x60);
            clubHeader(0x60, Place, 22, year, leap, side);
            indirect(cup(), at(0x6c));
            submitClub(won ? 0x10383afc : second ? 0x10384004 : 0x103844e8);
            if constexpr (won) media(16, 29, 31, 0x10383b24, true);
        }
        finish<first>(frame, c.r(3));
    }
};
inline void winFinal(State& s, Port* p) { Final<0>(s, 0x10383410, p).run(); }
inline void loseFinal(State& s, Port* p) { Final<1>(s, 0x10383b70, p).run(); }
inline void placeFinal(State& s, Port* p) { Final<2>(s, 0x10384020, p).run(); }
} // namespace cm::aot::staff_records
