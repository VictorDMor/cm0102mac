#pragma once
#include "league_ratings.hpp"
#include "player_stats_adapter.hpp"

namespace cm::aot::staff_records {
struct Champions : LeagueRatings<5> {
    using LeagueRatings::LeagueRatings;
    bool locate() {
        if (team()) c.compare_logical(0, league(), 0);
        if (!team() || !league()) alert(19, 20, {0x21c, 0x68, 0x40, 0x10381be0});
        else {
            c.set(0, c.u32(league()));
            c.set(3, c.u32(c.r(18)));
            c.set(0, 4 * c.r(0));
            c.set(3, c.u32(c.r(3) + c.r(0)));
            c.compare_logical(0, c.r(3), 0);
            if (c.r(3)) return true;
            alert(19, 20, {0x224, 0x48, 0x38, 0x10381c4c});
        }
        c.set(0, 0);
        c.put8(c.r(24), 0);
        return false;
    }
    void clubRating() {
        c.set(0, rating());
        c.set(4, Word(c.i16(team() + reputation)));
        c.set(0, c.r(0) * 500);
        c.compare(0, Int(c.r(4)), Int(c.r(0)));
        if (Int(c.r(4)) >= Int(c.r(0))) return;
        c.set(4, c.r(0) - c.r(4));
        c.set(0, 750);
        c.compare(0, Int(c.r(4)), 750);
        if (Int(c.r(4)) <= 750) c.set(0, c.r(4));
        c.set(4, Word(c.i16(team() + reputation)));
        c.set(0, c.r(4) + half(c.r(0)));
        c.put16(team() + reputation, c.r(0));
        c.set(4, Word(c.i16(team() + reputation)));
        c.compare(0, Int(c.r(4)), 1);
        if (Int(c.r(4)) < 1) c.set(0, 1);
        else {
            c.compare(0, Int(c.r(4)), 10000);
            c.set(0, Int(c.r(4)) > 10000 ? 10000 : c.r(4));
        }
        c.put16(team() + reputation, c.r(0));
    }
    void ground() {
        for (Word field : {48, 60}) {
            c.set(0, c.u32(team() + field));
            c.compare_logical(0, c.r(0), 0);
            if (!c.r(0)) return;
        }
        attendance();
        c.set(5, c.u32(team() + 60));
        c.set(4, 0x20000);
        c.set(0, 120000);
        c.set(4, c.u32(c.r(5) + 12));
        c.compare(0, Int(c.r(4)), Int(c.r(0)));
        if (Int(c.r(4)) >= Int(c.r(0))) return;
        c.set(0, rating() * 25);
        c.set(4, c.r(0) + c.r(4));
        c.set(0, c.r(4) + 500);
        c.put32(c.r(5) + 12, c.r(0));
    }

    // A share of the scheduled games, rounded toward zero. The title
    // requires strictly more appearances than the truncated threshold.
    void minimum() {
        c.set(5, Word(c.i16(c.r(3) + 62)));
        c.set(0, 0x43300000);
        c.set(4, Word(c.i16(c.r(3) + 60)));
        c.set(3, at(note));
        c.set(5, c.r(5) - 1);
        c.put32(at(0x11c), c.r(0));
        c.set(0, c.r(5) * c.r(4));
        c.set_f(1, c.f64(c.r(31) + 24));
        c.set_f(2, c.f64(c.r(31)));
        c.set(0, c.r(0) ^ 0x80000000);
        c.put32(at(0x120), c.r(0));
        c.set_f(0, c.f64(at(0x11c)));
        guest::Fpu fp(c);
        c.set_f(0, fp.fsub(c.f(0), c.f(1)));
        c.set_f(0, fp.fmul(c.f(2), c.f(0)));
        c.put64(at(0x114), fp.fctiwz(0, c.f(0)));
        c.set(24, c.u32(at(0x118)));
    }
    void rewardPlayer() {
        c.set(5, c.u32(c.r(16)));
        if (!eligible(leagueWin)) return;
        c.set(3, c.u32(c.r(22)));
        c.set(5, 2);
        c.set_f(1, c.f32(c.r(23)));
        c.set(6, 1);
        owned<try_modern_player_stats>(0x10303560, 0x103820b8);
        c.set(3, half(c.r(24)) ^ 0x80000000);
        c.set(0, 0x43300000);
        c.put32(at(0xf4), c.r(0));
        c.set_f(2, c.f64(c.r(31) + 24));
        c.put32(at(0xf8), c.r(3));
        c.set_f(0, c.f64(at(0xf4)));
        guest::Fpu fp(c);
        c.set_f(0, fp.fsubs(c.f(0), c.f(2)));
        fp.fcmp(0, c.f(1), c.f(0));
        if (c.f(1) > c.f(0)) {
            c.set(4, c.u32(c.r(16)));
            submit(c.r(4), 0x103820f0, note);
            if (!adjust(leagueWin, 0x10382100, 20)) return;
            bonus(100);
            review(leagueWin, 0x10382170);
        } else if (adjust(leagueWin, 0x103821e0, 10, true)) bonus(50, true);
    }
    void run() {
        save<16>();
        c.set(27, c.r(4));
        record(team());
        c.set(17, c.toc(-0x7b94));
        c.set(29, c.toc(-0x7b40));
        c.set(26, records.address);
        c.set(30, c.toc(-0x7b7c));
        c.set(28, c.r(5));
        c.set(23, c.toc(-0x4d9c));
        c.set(22, c.toc(-0x7b3c));
        c.set(25, c.toc(-0x7b80));
        c.set(31, c.toc(-0x4d98));
        c.set(18, c.toc(-0x7b5c));
        c.set(21, c.toc(-0x7be4));
        c.set(24, c.toc(-0x7bac));
        c.set(20, c.toc(-0x7ba8));
        c.set(19, c.toc(-0x4d94));
        push(0x170);
        if (locate()) {
            clubRating();
            ground();
            minimum();
            prepare();
            officials([&] { ratings(); });
            c.set({{18, 0}, {16, team() + 152}});
            do {
                rewardPlayer();
                c.set(18, c.r(18) + 1);
                c.set(16, c.r(16) + 4);
                c.compare(0, Int(c.r(18)), 50);
            } while (Int(c.r(18)) < 50);
            clubRecord();
            media(17, 27, 28, 0x103822ac, false);
        }
        finish<16>(0x170, c.r(3));
    }
};
inline void winLeague(State& s, Port* p) { Champions(s, 0x10381b70, p).run(); }
} // namespace cm::aot::staff_records
