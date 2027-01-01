#pragma once
#include "league.hpp"

namespace cm::aot::staff_records {
// Title and promotion adjust the manager's own profile immediately.
// A promotion can use the league above. Re-read the manager, profile
// and competition before each floor as well as before each increment.
template<unsigned Code> struct LeagueRatings : League<Code> {
    using Base = League<Code>;
    using Base::Base;
    using Base::c;
    using Base::at;
    using Base::team;
    using Base::league;
    using Base::title;
    using Base::factors;
    using Base::half;
    using Base::byte;
    static constexpr unsigned level = title ? 28 : 20, weight = title ? 18 : 19;

    void weights() {
        if constexpr (title) {
            c.set(4, c.u32(c.r(18)));
            c.set(0, c.r(5) * 4);
            c.set(4, c.u32(c.r(4) + c.r(0)));
            c.set(0, c.u8(c.r(4) + 66));
        } else {
            c.set(4, c.toc(-0x7b5c));
            c.set(0, c.u32(league()));
            c.set(4, c.u32(c.r(4)));
            c.set(0, c.r(0) * 4);
            c.set(5, c.u32(c.r(4) + c.r(0)));
            c.compare_logical(0, c.r(5), 0);
            if (c.r(5)) {
                c.set(0, c.u32(c.r(5) + 28));
                c.compare(0, Int(c.r(0)), -1);
                if (Int(c.r(0)) > -1) {
                    c.set(4, c.toc(-0x7bbc));
                    c.set(0, c.r(0) * 108);
                    c.set(4, c.u32(c.r(4)));
                    c.set(20, c.r(4) + c.r(0));
                    this->record(c.r(20));
                    if (!c.r(20)) c.set(20, league());
                }
            }
            // Even when the table lookup failed, the game reads this byte.
            c.set(0, c.u8(c.r(5) + 66));
        }
        c.compare(0, Int(c.r(0)), 1);
        if (c.r(0) != 1) {
            c.set({{0, 400}, {weight, 400}});
            return;
        }
        c.set(4, c.u32(team() + 44));
        c.set({{weight, 200}, {5, 1}});
        this->template owned<try_modern_database>(0x100cab10, title ? 0x10381e24 : 0x10382490);
        c.set(0, byte(c.r(3)));
        this->record(c.r(0));
        c.set(0, c.r(0) ? 200 : 400);
    }
    Word strength() { return Word(c.i16(c.r(level) + 24)); }
    Word increment(Word from, Word dest) {
        guest::Fpu fp(c);
        c.set_f(1, c.f64(at(from)));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set_f(0, fp.fdiv(c.f(1), c.f(0)));
        c.put64(at(dest), fp.fctiwz(0, c.f(0)));
        return c.u32(at(dest + 4));
    }
    void raiseCurrent() {
        constexpr Word temp = title ? 0x114 : 0xf4;
        c.set(4, strength());
        c.set(3, 0x43300000);
        c.set(5, c.u32(team() + 144));
        c.set(4, c.r(4) * 400);
        c.put32(at(temp), c.r(3));
        c.set_f(2, c.f64(c.r(factors) + 24));
        c.set_f(0, c.f64(c.r(factors) + 8));
        c.set(3, c.r(4) ^ 0x80000000);
        c.set(5, c.u32(c.r(5) + 28));
        c.put32(at(temp + 4), c.r(3));
        c.set(4, Word(c.i16(c.r(5) + 42)));
        c.set(3, increment(temp, title ? 0x11c : 0xec));
        c.set(3, c.r(4) + c.r(3));
        c.put16(c.r(5) + 42, c.r(3));
    }
    void raiseHome() {
        constexpr Word temp = title ? 0x10c : 0xe4;
        c.set(5, half(c.r(0)));
        c.set(3, 0x43300000);
        c.set_f(2, c.f64(c.r(factors) + 24));
        c.set(0, strength());
        c.set(4, c.u32(team() + 144));
        c.set(0, c.r(0) * c.r(5));
        c.put32(at(temp), c.r(3));
        c.set(4, c.u32(c.r(4) + 28));
        c.set_f(0, c.f64(c.r(factors) + 8));
        c.set(3, Word(c.i16(c.r(4) + 40)));
        c.set(0, c.r(0) ^ 0x80000000);
        c.put32(at(temp + 4), c.r(0));
        c.set(0, increment(temp, temp - 8));
        c.set(0, c.r(3) + c.r(0));
        c.put16(c.r(4) + 40, c.r(0));
    }
    void raiseWorld() {
        constexpr Word temp = title ? 0xfc : 0xd4;
        c.set(0, 0x43300000);
        c.set(6, half(c.r(weight)));
        c.set_f(2, c.f64(c.r(factors) + 24));
        c.set(3, strength());
        c.set(4, c.u32(team() + 144));
        c.set(3, c.r(3) * c.r(6));
        c.put32(at(temp), c.r(0));
        c.set(5, c.u32(c.r(4) + 28));
        c.set_f(0, c.f64(c.r(factors) + 8));
        c.set(4, Word(c.i16(c.r(5) + 44)));
        c.set(0, c.r(3) ^ 0x80000000);
        c.put32(at(temp + 4), c.r(0));
        c.set(0, increment(temp, temp - 8));
        c.set(0, c.r(4) + c.r(0));
        c.put16(c.r(5) + 44, c.r(0));
    }
    void floor(Word field, unsigned multiplier) {
        const unsigned limit = field == 42 ? 4 : 0, value = field == 42 ? 5 : 4;
        c.set(limit, strength());
        c.set(3, c.u32(team() + 144));
        c.set(limit, c.r(limit) * (multiplier ? c.r(multiplier) : 400));
        c.set(3, c.u32(c.r(3) + 28));
        c.set(value, Word(c.i16(c.r(3) + field)));
        c.set(limit, half(c.r(limit)));
        c.compare(0, Int(c.r(limit)), Int(c.r(value)));
        if (Int(c.r(limit)) <= Int(c.r(value))) {
            c.compare(0, Int(c.r(value)), 10000);
            c.set(limit, Int(c.r(value)) > 10000 ? 10000 : c.r(value));
        }
        c.put16(c.r(3) + field, c.r(limit));
    }
    void ratings() {
        weights();
        raiseCurrent();
        floor(42, 0);
        raiseHome();
        floor(40, 5);
        raiseWorld();
        floor(44, 6);
    }
};
} // namespace cm::aot::staff_records
