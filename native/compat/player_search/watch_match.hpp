#pragma once
#include "observations.hpp"

namespace cm::aot::player_search {
struct WatchMatch : Setup {
    using Setup::Setup;
    Assignment list() const { return {c.r(15)}; }
    Word match() const { return c.r(16); }
    Word stats() const { return c.r(17); }
    Word scout() const { return c.r(26); }
    Word staff() const { return c.r(30); }
    Word at(Word offset) const { return c.sp() + offset; }
    Word queue() const { return at(96); }
    Word output() const { return at(252); }
    static constexpr Word sideSize = 1636;

    void enter() {
        save<13>();
        load(27, -0x7978);
        c.set(15, c.r(3));
        load(28, -0x797c);
        c.set(16, c.r(4));
        load(29, -0x7b1c);
        c.set(17, c.r(5));
        load(14, -0x7b7c);
        c.set(18, c.r(6));
        load(13, -0x7b78);
        load(25, -0x7b80);
        load(30, -0x7be0);
        load(20, -0x7ba8);
        load(19, -0x5078);
        push(0x1c0);
        Word back = 0x102f50cc;
        for (Word offset : {252, 304, 328, 220, 228, 160, 168}) {
            invoke<0x10715880>(back, {at(offset)});
            back += 8;
        }
        c.set({{3, queue()}, {23, 1}});
        invoke<0x10738c00>(0x102f5108);
    }
    void close(Word back, Word result) {
        invoke<0x10738c20>(back, {queue(), Word(-1)});
        finish<13>(0x1c0, result);
    }
    void location() {
        const Word id = keep(0, c.u32(list().scout()));
        const Word ground = keep(3, c.u32(match() + 24));
        const Word offset = keep(0, id * 112);
        const Word base = keep(8, c.u32(staff()));
        const bool presentGround = present(ground);
        c.set(19, base + offset);
        if (presentGround && present(keep(3, c.u32(ground + 16))) && present(keep(0, c.u32(c.r(3) + 24))))
            c.set(20, c.r(0));
        else {
            const Word home = keep(3, c.u32(match() + 28));
            c.set(20, c.u32(home + 44));
        }
    }
    Word resolveScout() {
        const auto a = list();
        const Int id = keep(0, c.i32(a.person()));
        c.compare(0, id, -1);
        if (id < 0) return keep(26, 0);
        const Word offset = keep(0, Word(id) * 112);
        c.set(4, c.u32(a.identity()));
        c.set(5, c.u32(a.identity() + 4));
        c.set(7, a.birth());
        c.set(6, c.u32(a.identity() + 8));
        if (!flag(invoke<0x100cbde0>(0x102f520c, {c.r(8) + offset}))) return keep(26, 0);
        const Word live = keep(0, c.u32(a.person()));
        const Word table = keep(3, c.u32(staff()));
        return keep(26, table + keep(0, live * 112));
    }
    void history() {
        const Int club = keep(4, c.i32(list().club()));
        c.compare(0, club, -1);
        if (club < 0 || !present(keep(3, c.u32(list().history()))) || flag(c.r(5))) return;
        const auto matches = [&](Word offset) {
            const Int id = keep(0, c.i32(match() + offset));
            c.compare(0, id, club);
            return id == club;
        };
        if (matches(12) || matches(16)) invoke<0x102fe530>(0x102f52ac, {c.r(3), match(), stats()});
    }

    bool before(Word field, bool first) {
        const Word source = first ? c.r(25) : at(56);
        const Word saved = first ? at(72) : at(64);
        const Word date = keep(3, c.u32(source));
        const Word tail = keep(0, c.u32(source + 4));
        c.put32(saved, date);
        const Word year = keep(first ? 4 : 3, c.u16(field + 2));
        const Word today = keep(first ? 5 : 4, c.u16(saved + 2));
        if (first) c.put32(at(56), date);
        c.compare_logical(0, today, year);
        if (first) c.put32(at(60), tail);
        c.put32(saved + 4, tail);
        if (today != year) return flag(today < year);
        const Int now = keep(0, c.i16(saved));
        const Int day = keep(4, c.i16(field));
        const Word diff = Word(now) ^ Word(day);
        c.set(3, Int(diff) >> 1);
        carry(diff, 1);
        return flag(now < day);
    }
    bool involved(Word game) {
        const Word away = keep(0, c.u32(game + 36));
        const Word a = keep(4, c.u32(match() + 28));
        c.compare_logical(0, away, a);
        if (away == a) return true;
        const Word b = keep(5, c.u32(match() + 32));
        c.compare_logical(0, away, b);
        if (away == b) return true;
        const Word home = keep(0, c.u32(game + 32));
        c.compare_logical(0, home, a);
        if (home == a) return true;
        c.compare_logical(0, home, b);
        return home == b;
    }
    void wanted() {
        c.set({{22, 0}, {21, 0}});
        for (;;) {
            const Int side = keep(0, std::int8_t(c.r(22)));
            c.compare(0, side, 2);
            if (side >= 2 || !flag(c.r(23))) return;
            c.set({{24, 0}, {20, 0}});
            for (;;) {
                const Word offset = keep(3, c.r(21) + c.r(20));
                const Word field = keep(0, offset + 404);
                const Word id = keep(0, c.u32(stats() + field));
                c.compare(0, Int(id), -1);
                if (id != Word(-1)) {
                    const Word step = keep(0, id * 112);
                    const Word base = keep(4, c.u32(staff()));
                    c.set(3, c.u32(c.r(29)));
                    c.set(6, 1);
                    c.set(5, c.u32(scout() + 36));
                    c.set(4, base + step);
                    if (flag(invoke<0x10311a10>(0x102f5464))) c.set(23, 0);
                }
                c.set({{20, c.r(20) + Appearance::stride}, {24, c.r(24) + 1}});
                c.compare(0, Int(c.r(24)), 20);
                if (Int(c.r(24)) >= 20 || !flag(c.r(23))) break;
            }
            c.set({{21, c.r(21) + sideSize}, {22, c.r(22) + 1}});
        }
    }
    void consider() {
        const auto a = list();
        if (before(a.base + 424, true)) return;
        if (before(a.base + 432, false)) {
            const Int comp = keep(0, c.i32(a.competition()));
            c.compare(0, comp, -1);
            if (comp == -1) return;
        }
        const Int competition = keep(3, c.i32(a.competition()));
        c.compare(0, competition, -1);
        if (competition >= 0) {
            const Int id = keep(0, c.i32(match()));
            c.compare(0, id, competition);
            if (id == competition) {
                c.set(23, 0);
                return;
            }
        }
        if (!flag(invoke<0x102f7330>(0x102f53a4, {a.base, c.r(20)}))) return;
        c.set(3, c.u32(c.r(29)));
        c.set(5, queue());
        c.set(4, c.u32(scout() + 36));
        invoke<0x103124d0>(0x102f53bc);
        const Int n = keep(0, c.i16(queue()));
        c.compare(0, n, 0);
        if (!n) return;
        const Word start = keep(0, c.u32(queue() + 4));
        c.set(24, 0);
        c.put32(queue() + 12, start);
        // The original also uses this counter for the inner lineup.
        for (;;) {
            const Int bound = keep(0, c.i16(queue()));
            c.compare(0, Int(c.r(24)), bound);
            if (Int(c.r(24)) >= bound) return;
            const Word game = invoke<0x10738e00>(0x102f53e0, {queue()});
            if (present(game) && involved(game)) wanted();
            c.set(24, c.r(24) + 1);
        }
    }

    bool assignedCompetition() {
        const Int selected = keep(4, c.i32(list().competition()));
        c.compare(0, selected, -1);
        if (selected < 0) return false;
        const Int game = keep(3, c.i32(match()));
        c.compare(0, selected, game);
        return selected == game;
    }
    bool eligible(Appearance row, Int index) {
        if (index > 10) {
            const Int entered = keep(0, c.i8(row.entered()));
            c.compare(0, entered, -1);
            if (entered == -1) return false;
        }
        const Word id = keep(0, c.u32(row.id()));
        c.compare(0, Int(id), -1);
        if (id == Word(-1)) return false;
        const Word offset = keep(0, id * 112);
        const Word person = keep(23, keep(3, c.u32(staff())) + offset);
        record(person);
        if (person) {
            const Word count = load(3, -0x7be4);
            const Int stored = keep(4, c.i32(person));
            const Int max = keep(0, c.i32(count));
            c.compare(0, stored, max);
            if (stored >= max) return false;
        }
        const Word contract = invoke<0x10082f20>(0x102f5570, {c.u32(c.r(14)), person});
        const bool employed = present(contract);
        c.put32(c.r(13), contract);
        if (employed) {
            const Word team = keep(0, c.u32(contract + 4));
            const Word clubs = load(3, -0x7be8);
            const Word position = keep(0, team * 584);
            c.set(3, c.u32(clubs) + position);
        } else c.set(3, 0);
        const Word club = keep(0, c.u32(scout() + 36));
        c.compare_logical(0, c.r(3), club);
        if (c.r(3) == club || !present(keep(0, c.u32(person + 20)))) return false;
        if (flag(c.u8(c.r(28)))) {
            const Word record = invoke<0x106fdb00>(0x102f55c8, {c.u32(c.r(27)), c.r(19)});
            if (present(record)) invoke<0x106fec70>(0x102f55dc, {record, person, scout()});
        }
        c.set(3, c.u32(c.r(29)));
        c.set(4, person);
        c.set(5, c.u32(scout() + 36));
        c.set(6, 0);
        if (flag(keep(31, invoke<0x10311a10>(0x102f55f0)))) return true;
        const Int comp = keep(3, c.i32(list().competition()));
        c.compare(0, comp, -1);
        if (comp != -1) {
            const Int id = keep(0, c.i32(match()));
            c.compare(0, id, comp);
            if (id == comp) return true;
        }
        const Int known = keep(0, std::int16_t(invoke<0x100cdef0>(0x102f5624, {person, scout(), 0})));
        c.compare(0, known, 4000);
        return known < 4000;
    }

    Word minutes(Appearance row, Int index) {
        if (flag(c.u8(stats() + 76))) {
            c.compare(0, index, 11);
            if (index < 11) return keep(6, 90);
        }
        c.compare(0, index, 11);
        if (index < 11) {
            for (Word field : {row.departed(), row.dismissal()}) {
                const Int end = keep(0, c.i8(field));
                c.compare(0, end, -1);
                if (end >= 0) return keep(6, end);
            }
            return keep(6, std::int8_t(keep(0, c.i16(stats() + 78))));
        }
        const Word start = keep(3, c.u8(row.entered()));
        const Int entered = keep(0, std::int8_t(start));
        c.compare(0, entered, -1);
        if (entered == -1) return keep(6, 0);
        for (Word field : {row.departed(), row.dismissal()}) {
            const Word raw = keep(4, c.u8(field));
            const Int end = keep(0, std::int8_t(raw));
            c.compare(0, end, -1);
            if (end >= 0) return keep(6, std::int8_t(keep(0, raw - start)));
        }
        const Word duration = keep(0, c.i16(stats() + 78));
        return keep(6, std::int8_t(keep(0, duration - start)));
    }
    void review(Appearance row, Int index) {
        if (!eligible(row, index)) return;
        const Int played = keep(0, std::int8_t(minutes(row, index)));
        c.compare(0, played, 15);
        if (played < 15) return;
        const bool competition = assignedCompetition();
        const Word mode = competition ? 0 : flag(c.r(31)) ? 1 : 2;
        const Word grade = keep(competition ? 5 : 0, c.u8(row.base + 53));
        if (mode == 2) {
            c.compare_logical(0, grade, 8);
            if (grade < 8) return;
        }
        // Half the match time weighted by (40 * rating - 260).
        const Word product = Word(played) * (grade * 40 - 260);
        const Word rounded = keep(0, product + (product >> 31));
        carry(rounded, 1);
        const Word back = 0x102f574c + mode * 108;
        invoke<0x102f5890>(back, {list().base, c.r(23), output(), Word(Int(rounded) >> 1), mode,
                                  match(), stats(), c.r(22)});
        const Int status = keep(0, c.i8(output() + 102));
        c.compare(0, status, -1);
        if (status >= 0) invoke<0x10738d10>(back + 32, {c.r(18), output(), 104});
    }
    void lineups() {
        invoke<0x10717890>(0x102f54e0, {at(80), c.r(25), 1});
        const Word date = list().base + 424;
        const Word year = keep(0, c.u16(at(82)));
        c.set({{22, 0}, {24, 0}});
        c.put16(date + 2, year);
        c.put16(date, keep(0, c.i16(at(80))));
        c.put8(date + 4, keep(0, c.u8(at(84))));
        for (;;) {
            const Int side = keep(0, std::int8_t(c.r(22)));
            c.compare(0, side, 2);
            if (side >= 2) return;
            c.set({{20, 0}, {25, 0}});
            do {
                const Word offset = keep(3, c.r(24) + c.r(25));
                c.compare(0, Int(c.r(20)), 10);
                const Appearance row{keep(21, stats() + offset + 404)};
                review(row, c.r(20));
                c.set({{20, c.r(20) + 1}, {25, c.r(25) + Appearance::stride}});
                c.compare(0, Int(c.r(20)), 20);
            } while (Int(c.r(20)) < 20);
            c.set({{24, c.r(24) + sideSize}, {22, c.r(22) + 1}});
        }
    }
    void run() {
        enter();
        if (!present(match()) || !present(stats())) {
            alert(0xec7, 0x102f5130, 112, 88, 19, 20);
            const Word running = load(5, -0x7bac);
            c.set({{0, 0}, {3, queue()}, {4, Word(-1)}});
            c.put8(running, 0);
            return close(0x102f5178, 0);
        }
        location();
        const Word kind = keep(0, c.u8(list().scope()));
        c.compare(0, kind, 4);
        if (kind != 4) return close(0x102f51dc, 0);
        if (!present(resolveScout())) return close(0x102f5240, 0);
        if (flag(keep(5, c.u8(stats() + 76)))) return close(0x102f5260, 0);
        history();
        consider();
        if (flag(c.r(23))) return close(0x102f54c8, 0);
        lineups();
        close(0x102f5874, 1);
    }
};

inline void watchMatch(State& s, Port* port) {
    WatchMatch(s, 0x102f5080, port).run();
}
} // namespace cm::aot::player_search
