#pragma once
#include "league_ratings.hpp"

namespace cm::aot::staff_records {
struct Promotion : LeagueRatings<8> {
    using LeagueRatings::LeagueRatings;
    void run() {
        save<19>();
        c.set({{25, c.r(5)}, {24, c.r(4)}});
        record(team());
        c.set(27, c.toc(-0x7b40));
        c.set(23, records.address);
        c.set(28, c.toc(-0x7b7c));
        c.set(21, c.r(6));
        c.set(29, c.toc(-0x7b80));
        c.set(20, league());
        c.set(30, c.toc(-0x4d98));
        c.set(31, c.toc(-0x7be4));
        c.set(22, c.toc(-0x7ba8));
        c.set(19, c.toc(-0x4d94));
        push(0x140);
        if (team()) c.compare_logical(0, league(), 0);
        if (!team() || !league()) {
            alert(19, 22, {0x301, 0x40, 0x38, 0x10382344});
            stop(3, false);
        } else {
            prepare();
            changeDivision();
            officials([&] { ratings(); });
            c.set({{19, 0}, {20, 0}});
            do {
                celebrate(goingUp, 20, 0x1038272c);
                c.set(19, c.r(19) + 1);
                c.set(20, c.r(20) + 4);
                c.compare(0, Int(c.r(19)), 50);
            } while (Int(c.r(19)) < 50);
            clubRecord();
        }
        finish<19>(0x140, c.r(3));
    }
};

struct Relegation : League<9> {
    using League::League;
    void lower(Word field) {
        if (field == 40) {
            c.set(0, rating());
            c.set(3, c.u32(team() + 144));
            c.set(0, c.r(0) * c.r(5));
            c.set(4, c.u32(c.r(3) + 28));
        } else {
            c.set(3, c.u32(team() + 144));
            c.set(0, rating());
            c.set(4, c.u32(c.r(3) + 28));
            c.set(0, 0u - c.r(0) * (field == 42 ? 16 : 8));
        }
        c.set(3, Word(c.i16(c.r(4) + field)));
        c.set(0, c.r(3) + half(c.r(0)));
        c.put16(c.r(4) + field, c.r(0));
        c.set(3, c.u32(team() + 144));
        c.set(3, c.u32(c.r(3) + 28));
        c.set(4, Word(c.i16(c.r(3) + field)));
        c.compare(0, Int(c.r(4)), 1);
        if (Int(c.r(4)) < 1) c.set(0, 1);
        else {
            c.compare(0, Int(c.r(4)), 10000);
            c.set(0, Int(c.r(4)) > 10000 ? 10000 : c.r(4));
        }
        c.put16(c.r(3) + field, c.r(0));
    }
    void ratings() {
        c.set(4, c.u32(team() + 44));
        c.set(5, 1);
        owned<try_modern_database>(0x100cab10, 0x10382f70);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        c.set(5, c.r(0) ? Word(-8) : Word(-16));
        for (Word field : {42, 40, 44}) lower(field);
    }
    void writeRating(Word out, Word addr) {
        guest::Fpu fp(c);
        c.set_f(0, fp.fmul(c.f(2), c.f(0)));
        c.put64(at(out), fp.fctiwz(0, c.f(0)));
        c.set(0, c.u32(at(out + 4)));
        c.put16(addr, c.r(0));
    }
    // Contract categories 1 and 2 lose 10% and can trigger a review.
    // Categories 3, 4 and 5 lose 5%. The two paths through the 5% rule
    // allocate the same floating temporaries in opposite order.
    void scale(Word kind) {
        c.set(4, c.u32(c.r(19) + 20));
        c.compare_logical(0, c.r(4), 0);
        if (!c.r(4)) return;
        const bool reverse = kind == 3 || kind == 4;
        const Word from = reverse ? 0xf4 : 0xcc, to = reverse ? 0xcc : 0xf4;
        c.set(3, Word(c.i16(c.r(4) + 10)));
        c.set(0, 0x43300000);
        c.put32(at(from), c.r(0));
        c.set(3, c.r(3) ^ 0x80000000);
        c.set_f(1, c.f64(c.r(27) + 24));
        c.put32(at(from + 4), c.r(3));
        c.set_f(2, c.f64(c.r(27) + (kind < 3 ? 40 : 32)));
        c.set_f(0, c.f64(at(from)));
        c.put32(at(reverse ? 0xe4 : 0xdc), c.r(0));
        guest::Fpu fp(c);
        c.set_f(0, fp.fsub(c.f(0), c.f(1)));
        c.put32(at(reverse ? 0xd4 : 0xec), c.r(0));
        writeRating(reverse ? 0xec : 0xd4, c.r(4) + 10);
        for (Word field : {8, 12}) {
            const Word temp = field == 8 ? (reverse ? 0xe4 : 0xdc) : (reverse ? 0xd4 : 0xec);
            c.set(3, c.u32(c.r(19) + 20));
            c.set(0, Word(c.i16(c.r(3) + field)) ^ 0x80000000);
            c.put32(at(temp + 4), c.r(0));
            c.set_f(0, c.f64(at(temp)));
            c.set_f(0, fp.fsub(c.f(0), c.f(1)));
            writeRating(field == 8 ? (reverse ? 0xdc : 0xe4) : to, c.r(3) + field);
        }
    }
    void member() {
        c.set(0, c.r(23) + 152);
        c.set(19, c.u32(team() + c.r(0)));
        if (!eligible(goingDown) || !adjust(goingDown, 0x103830f8, -15)) return;
        const Word kind = contractKind();
        c.compare(0, Int(kind), 5);
        if (kind == 5) return scale(kind);
        if (kind > 5) return;
        c.compare(0, Int(kind), 3);
        if (kind >= 3) return scale(kind);
        c.compare(0, Int(kind), 1);
        if (kind < 1) return;
        scale(kind);
        review(goingDown, 0x103832a0);
    }
    void run() {
        save<19>();
        c.set(30, c.r(4));
        record(team());
        c.set(24, c.toc(-0x7b40));
        c.set(25, c.toc(-0x7b7c));
        c.set(29, records.address);
        c.set(26, c.toc(-0x7b80));
        c.set(31, c.r(5));
        c.set(27, c.toc(-0x4d98));
        c.set(28, c.toc(-0x7be4));
        c.set(20, c.toc(-0x7ba8));
        c.set(19, c.toc(-0x4d94));
        push(0x140);
        if (team()) c.compare_logical(0, league(), 0);
        if (!team() || !league()) {
            alert(19, 20, {0x476, 0x40, 0x38, 0x10382eac});
            stop(3, false);
        } else {
            prepare();
            changeDivision();
            officials([&] { ratings(); });
            c.set({{20, 0}, {23, 0}});
            do {
                member();
                c.set(20, c.r(20) + 1);
                c.set(23, c.r(23) + 4);
                c.compare(0, Int(c.r(20)), 50);
            } while (Int(c.r(20)) < 50);
            clubRecord();
        }
        finish<19>(0x140, c.r(3));
    }
};
inline void promotion(State& s, Port* p) { Promotion(s, 0x103822e0, p).run(); }
inline void relegation(State& s, Port* p) { Relegation(s, 0x10382e50, p).run(); }
} // namespace cm::aot::staff_records
