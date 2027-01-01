#pragma once
#include "ratings.hpp"

namespace cm::aot::player_search {
struct Scan : Ratings<false> {
    using Ratings::Ratings;
    Word person() const { return c.r(25); }
    Word player() const { return c.r(21); }
    Word opponent() const { return c.r(19); }
    Result candidate() const { return {at(248)}; }

    // The next-opponent assignment searches the upcoming eight weeks.
    // Only the first fixture with status -1 is used.
    bool nextOpponent() {
        const Word games = at(136);
        invoke<0x10738c00>(0x102edff8, {games});
        const Word today = load(4, -0x7b80);
        invoke<0x10717890>(0x102ee008, {at(104), today, 1});
        const Word start = keep(17, c.i16(at(104)));
        c.set(3, at(88));
        const Word year = keep(20, c.u16(at(106)));
        c.set(5, 8);
        load(4, -0x7b80);
        invoke<0x10717a10>(0x102ee020);
        const Word lastYear = keep(16, c.u16(at(90)));
        c.set(3, at(96));
        load(4, -0x7b80);
        c.set(5, 8);
        invoke<0x10717a10>(0x102ee034);
        c.set({{3, Word(-2)}, {0, 1}});
        c.put32(at(56), -2);
        c.set(5, year);
        const Word manager = load(3, -0x7a60);
        c.set(7, lastYear);
        c.put32(at(60), 1);
        c.set({{4, start & 65535}, {9, games}, {10, Word(-1)}});
        const Word last = keep(0, c.i16(at(96)));
        c.set(3, c.u32(manager));
        c.set(8, c.u32(club()));
        c.set(6, last & 65535);
        invoke<0x1048b180>(0x102ee070);

        const Int n = keep(0, c.i16(games));
        c.compare(0, n, 0);
        if (n) {
            c.put32(games + 12, keep(0, c.u32(games + 4)));
            while (present(invoke<0x10738e00>(0x102ee0c0, {games}))) {
                const Word game = c.r(3);
                const Int status = keep(0, c.i8(game + 67));
                c.compare(0, status, -1);
                if (status != -1) continue;
                const Word home = keep(0, c.u32(game + 28));
                c.compare_logical(0, home, club());
                c.set(19, home == club() ? c.u32(game + 32) : home);
                break;
            }
        }
        if (!present(opponent())) {
            invoke<0x10738c20>(0x102ee0dc, {games, Word(-1)});
            return false;
        }
        const Word id = keep(0, c.u32(opponent()));
        c.set({{3, games}, {4, Word(-1)}});
        c.put32(list().base + 420, id);
        invoke<0x10738c20>(0x102ee0f8);
        return true;
    }

    bool eligible() {
        const Word table = keep(0, c.u32(load(3, -0x7be0)));
        const Word contracts = load(3, -0x7b7c);
        const Word who = keep(25, table + c.r(27));
        const Word contract = invoke<0x10082f20>(0x102ee120, {c.u32(contracts), who});
        const Word cell = load(4, -0x7b78);
        const bool employed = present(contract);
        c.put32(cell, contract);
        if (employed) {
            const Word id = keep(0, c.u32(contract + 4));
            const Word clubs = load(3, -0x7be8);
            const Word offset = keep(0, id * 584);
            c.set(3, c.u32(clubs) + offset);
        } else c.set(3, 0);
        const Int kind = keep(0, c.i8(who + 98));
        for (Int accepted : {11, 15, 12, 13}) {
            c.compare(0, kind, accepted);
            if (kind == accepted) break;
            if (accepted == 13) return false;
        }
        c.compare_logical(0, c.r(3), club());
        if (c.r(3) == club() || !present(keep(21, c.u32(who + 20)))) return false;
        const Word regens = load(3, -0x7b28);
        c.set(4, who);
        if (flag(invoke<0x102de3c0>(0x102ee198, {c.u32(regens)}))) return false;
        const Word live = keep(0, c.u8(who + 98));
        c.compare(0, live, 16);
        if (live == 16) return false;
        const Word transfers = load(3, -0x7b40);
        c.set({{4, who}, {5, 0}});
        if (flag(invoke<0x103f43b0>(0x102ee1c0, {c.u32(transfers)}))) return false;
        if (!present(opponent())) return true;
        const Word team = keep(0, c.u32(who + 36));
        c.compare_logical(0, team, opponent());
        return team == opponent();
    }

    // The first pair of samples is interleaved with the seven attribute
    // reads. Calls can replace the player pointer between the two checks.
    void attributes() {
        const Word p = keep(3, c.u32(person() + 20));
        const Word cursor = keep(4, c.u32(c.r(31)));
        const Word first = keep(5, c.u8(p + 61));
        const Word second = keep(0, c.u8(p + 60));
        const Word next = keep(4, cursor + 2);
        const Word left = keep(8, c.u8(p + 54));
        const Word right = keep(7, c.u8(p + 27));
        c.set(5, second + first);
        const Word third = keep(6, c.u8(p + 63));
        c.set(8, std::int8_t(left));
        const Word end = keep(0, c.u32(c.r(13)));
        c.set(7, std::int8_t(right));
        const Word pair = keep(8, c.r(8) + c.r(7));
        const Word fourth = keep(7, c.u8(p + 46));
        c.set(5, c.r(5) + third);
        const Word fifth = keep(6, c.u8(p + 68));
        c.set(3, c.r(5) + fourth);
        c.compare_logical(0, next, end);
        const Word total = keep(0, fifth + c.r(3));
        c.put32(c.r(31), next);
        c.set({{17, Word(std::int8_t(pair))}, {16, Word(std::int8_t(total))}});
        if (next > end) rollover(0x102ee240);
    }
    void youth(Int five, Int two) {
        nextSample(0x102ee534);
        positiveNoise(0x102ee58c, 0, 320);
        const Word raw = evaluate(person(), player(), 0x1f00, 22, 0x102ee60c);
        const Word noise = keep(0, c.u32(at(320)));
        const Word regional = keep(4, c.u8(list().regional()));
        c.set(22, keep(0, raw + noise) - potential());
        if (flag(regional)) {
            const Word ability = keep(0, c.i16(player() + 6));
            c.set(3, 0x55550000);
            const Word twice = keep(4, potential() * 2);
            c.compare(0, Int(current()), 5250);
            const Word combined = twice + ability * 200;
            const Word product = keep(3, high(0x55555556, combined));
            c.set(0, product >> 31);
            c.set(22, Int(combined) / 3);
            if (Int(current()) < 5250) scale(22, 56);
            else if (below(current(), 7000) && above(keep(0, std::int8_t(c.i16(person() + 92))), 19)) scale(22, 64);
        }
        weaknesses(22, five, two, true);
        strengths(22, five, two);
    }
    bool acceptable() {
        attributes();
        positiveNoise(0x102ee294, 22);
        const Word raw = evaluate(person(), player(), 0x1e82, 20, 0x102ee314);
        const Int five = c.r(16), two = c.r(17);
        c.set(23, keep(0, raw + potential()) - c.r(20));
        strengths(23, five, two, true);
        weaknesses(23, five, two, false);
        const Word years = keep(0, c.i16(person() + 92));
        const Int age = keep(20, std::int8_t(years));
        if (above(age, 34)) scale(23, 56);
        if (below(age, 25)) youth(five, two);
        else c.set(22, 0);
        if (flag(c.u8(list().regional())) && above(age, 24)) c.set({{23, 0}, {22, 0}});
        if (!present(opponent()) && !passes()) return false;
        return present(opponent()) || interested(person(), 0x102ee934);
    }
    void add() {
        const auto a = list();
        const auto row = candidate();
        invoke<0x1030d6e0>(0x102ee950, {person(), row.base});
        const Word today = load(3, -0x7b80);
        c.put8(row.flags(), keep(0, 1));
        c.set(5, person());
        const Word leap = keep(6, c.u8(today + 4));
        const Word year = keep(4, c.u16(today + 2));
        const Word day = keep(7, c.i16(today));
        c.put16(row.checked() + 2, year);
        const Word cell = load(3, -0x7be0);
        c.put16(row.checked(), day);
        const Word table = keep(4, c.u32(cell));
        const Word manager = load(3, -0x7440);
        c.put8(row.checked() + 4, leap);
        c.set(3, c.u32(manager));
        c.put32(row.base + 36, current());
        c.put32(row.base + 40, potential());
        const Word offset = keep(0, c.u32(a.scout()) * 112);
        c.set(4, table + offset);
        note(row, 0x102ee9a0);
        grade(row);
        if (!reserve(a, 0x102eecd0)) {
            report(0x607, 0x102eecf8, 152, 112);
            failed(load(4, -0x7bac), 0x102eed44);
        }
        append(a, row);
    }
    void collect() {
        c.set({{26, 0}, {27, 0}});
        for (;;) {
            const Int n = keep(0, c.i32(load(3, -0x7be4)));
            if (!below(c.r(26), n)) return;
            if (eligible() && acceptable()) add();
            c.set({{27, c.r(27) + 112}, {26, c.r(26) + 1}});
        }
    }
};
} // namespace cm::aot::player_search
