#pragma once
#include "daily.hpp"

namespace cm::aot::player_search {
// The news item is a sequence of numbered fields. Its cursor belongs
// to the caller and is shared with the variable-length identity fields.
struct Bulletin {
    Daily& f;
    Word item;
    guest::Cpu& c = f.c;
    Word cursor() const { return f.at(56); }
    void begin(Word back, Word id, bool header = false) {
        f.invoke<0x102bdf90>(back, {item, id, 0});
        c.set(0, 0);
        if (header) c.set(3, item);
        c.put8(cursor(), 0);
    }
    void next() {
        const Word index = f.keep(4, c.u8(cursor()));
        c.set(3, item);
        c.put8(cursor(), f.keep(0, index + 1));
    }
    void number(Word back, Word value) {
        next();
        c.set(5, value);
        f.invoke<0x102cb4b0>(back);
    }
    void word(Word back, Word field) {
        next();
        c.set(5, c.u32(field));
        f.invoke<0x102cb4b0>(back);
    }
    void byte(Word back, Word field) {
        next();
        c.set(5, c.i8(field));
        f.invoke<0x102cb4b0>(back);
    }
    void mask(Word back, Word field) {
        const Word index = f.keep(4, c.u8(cursor()));
        c.set(3, item);
        c.set(5, c.i16(field));
        c.put8(cursor(), f.keep(0, index + 1));
        f.invoke<0x102cb4b0>(back);
    }
    void identity(Word back, Word address) {
        f.invoke<0x1030e110>(back, {address, item, cursor()});
    }
    void scout(Word back) {
        byte(back, f.list().slot());
        identity(back + 16, f.list().identity());
    }
    void destination(Word back, bool extra) {
        const auto a = f.list();
        word(back, a.nation());
        byte(back + 28, a.region());
        word(back + 52, a.competition());
        byte(back + 80, a.regional());
        if (extra) {
            byte(back + 108, a.special());
            word(back + 132, f.opponent());
        }
    }
    void send(Word back) {
        const Word id = f.keep(0, c.u32(f.list().scout()));
        c.set(4, item);
        const Word cell = f.load(3, -0x7be0);
        c.set(6, 0);
        const Word offset = f.keep(0, id * 112);
        const Word table = f.keep(5, c.u32(cell));
        const Word manager = f.load(3, -0x7bf0);
        c.set(5, table + offset);
        f.invoke<0x102cbc10>(back, {c.u32(manager)});
    }
};

struct Visits : Daily {
    using Daily::Daily;

    void introduction() {
        Bulletin article{*this, at(0x450)};
        article.begin(0x102f3028, 0x1389, true);
        article.scout(0x102f304c);
        article.destination(0x102f3074, false);
        article.send(0x102f30ec);
    }
    void progress(Bulletin& article, bool final) {
        const Word shift = final ? 0 : 0xde0;
        article.begin(0x102f4080 + shift, 0x138a, true);
        article.scout(0x102f40a4 + shift);
        article.number(0x102f40cc + shift, c.r(16));
        article.number(0x102f40e4 + shift, final);
        article.destination(0x102f40fc + shift, true);
    }

    template<bool teammate> void story(Result row, Word person, Word club, Word status, Word allowed) {
        constexpr Word shift = teammate ? 0x520 : 0;
        Bulletin article{*this, at(teammate ? 0x288 : 0x36c)};
        article.begin(0x102f37e8 + shift, 0x138b);
        const Word years = keep(0, c.i16(person + 92));
        c.set(3, c.u32(person + 20));
        const Word age = keep(teammate ? 18 : 23, std::int8_t(years));
        const Word value = keep(teammate ? 14 : 22, invoke<0x10117490>(0x102f3800 + shift));
        invoke<0x1030d6e0>(0x102f3810 + shift, {person, at(0xa8)});
        const Word employer = keep(teammate ? 17 : 13, present(club) ? c.u32(club) : Word(-1));

        article.scout(0x102f3840 + shift);
        article.number(0x102f3868 + shift, age);
        article.number(0x102f3880 + shift, std::int16_t(value));
        article.identity(0x102f3890 + shift, at(0xa8));
        article.number(0x102f38a8 + shift, employer);
        article.byte(0x102f38c4 + shift, row.base + 44);
        article.byte(0x102f38e0 + shift, row.base + 45);
        article.destination(0x102f38f8 + shift, false);
        for (Word i = 0; i < 3; ++i) article.number(0x102f3960 + shift + i * 24, 0);
        if (flag(status)) {
            article.number(0x102f39b0 + shift, 1);
            article.number(0x102f39c8 + shift, allowed);
        } else if (dual(person, scout())) {
            article.number(0x102f3a20 + shift, 2);
            article.number(0x102f3a38 + shift, 0);
        } else {
            article.number(0x102f3a54 + shift, 0);
            article.number(0x102f3a6c + shift, 0);
        }
        invoke<0x102fede0>(0x102f3a80 + shift, {person, scout(), at(60), at(58)});
        article.mask(0x102f3a98 + shift, at(60));
        article.mask(0x102f3ab0 + shift, at(58));
        article.number(0x102f3acc + shift, 0x420e9);
        const Word amount = invoke<0x100d71a0>(0x102f3ad8 + shift, {person, club});
        article.number(0x102f3af0 + shift, amount);
        article.send(0x102f3b18 + shift);
    }
    bool publish(Result row, Word allowed) {
        if (flag(c.r(0))) return false;
        if (!flag(allowed) && !below(keep(0, c.i8(row.base + 44)), 5)) return true;
        const Word raw = keep(0, c.u8(row.base + 45));
        const Int future = keep(3, std::int8_t(raw));
        return !below(future, 5) || !below(keep(0, c.i8(row.base + 44)), 4) || !below(future, 4);
    }
    template<bool teammate> void visit(Result row, Word person, Word club) {
        constexpr Word shift = teammate ? 0x520 : 0;
        const Word date = keep(3, c.u32(year()));
        c.set({{4, person}, {6, 1}, {21, c.r(21) - 1}});
        const Word y = keep(0, c.u16(date));
        c.set(16, c.r(16) + 1);
        const Word today = load(3, -0x7b80);
        c.put16(row.checked() + 2, y);
        const Word day = keep(0, c.i16(today));
        const Word live = keep(3, c.u32(leap()));
        c.put16(row.checked(), day);
        const Word bit = keep(0, c.u8(live));
        const Word transfers = load(3, -0x7b40);
        c.put8(row.checked() + 4, bit);
        c.put8(row.flags(), keep(0, c.u8(row.flags()) & ~1u));
        c.set(3, c.u32(transfers));
        c.set(5, c.u32(scout() + 36));
        const Word status = keep(teammate ? 31 : 14, invoke<0x103ecef0>(0x102f3748 + shift));
        constexpr unsigned cleared = teammate ? 14 : 13;
        c.set(cleared, 0);
        if (flag(status)) {
            const Word team = keep(5, c.u32(scout() + 36));
            c.set(4, person);
            const Word cell = load(3, -0x7b40);
            c.set(6, 0);
            c.set(5, c.u32(team + 44));
            c.set(7, 0);
            c.set(3, c.u32(cell));
            c.set(8, 1);
            if (flag(invoke<0x103ed520>(0x102f377c + shift))) c.set(cleared, 1);
        } else c.set(cleared, 1);
        c.set(0, c.u8(list().special()));
        const Word allowed = keep(teammate ? 19 : 20, c.r(cleared));
        if (publish(row, allowed)) story<teammate>(row, person, club, status, allowed);
        else c.set(0, 0);
        if constexpr (teammate) c.put8(list().base + 684, keep(0, 0));
    }

    Word teamOf(Result row, Word back, unsigned reg) {
        const Word id = keep(0, c.u32(row.person()));
        const Word table = keep(4, c.u32(c.r(3)));
        const Word step = keep(0, id * 112);
        c.set(3, c.u32(c.r(27)));
        c.set(4, table + step);
        return contractTeam(back, reg);
    }
    void teammates(Word team) {
        const auto a = list();
        c.set({{23, 0}, {24, 0}});
        // One visit also observes every pending teammate. This can
        // consume more than the daily quota before the next draw.
        while (below(c.r(23), keep(0, c.i32(a.count())))) {
            const Word base = keep(0, c.u32(a.results()));
            load(3, -0x7be0);
            const Result row{keep(22, base + c.r(24))};
            const Word employer = teamOf(row, 0x102f3b9c, 0);
            c.compare_logical(0, employer, team);
            if (employer == team) {
                const Word id = keep(0, c.u32(row.person()));
                const Word staff = load(3, -0x7be0);
                const Word offset = keep(0, id * 112);
                const Word table = keep(4, c.u32(staff));
                c.set(3, c.u32(c.r(27)));
                const Word person = keep(20, table + offset);
                c.set(4, person);
                const Word current = contractTeam(0x102f3be8, 25);
                if (pending(row)) visit<true>(row, person, current);
            }
            c.set({{24, c.r(24) + Result::size}, {23, c.r(23) + 1}});
        }
    }
    void observe() {
        const auto a = list();
        quota();
        while (above(c.r(21), 0)) {
            pick();
            const Word step = keep(0, c.r(14) * Result::size);
            const Word base = keep(5, c.u32(a.results()));
            const Word staff = load(3, -0x7be0);
            const Result row{keep(18, base + step)};
            const Word table = keep(4, c.u32(staff));
            const Word id = keep(0, c.u32(row.person()));
            c.set(3, c.u32(c.r(27)));
            const Word person = keep(19, table + keep(0, id * 112));
            c.set(4, person);
            const Word employer = contractTeam(0x102f36c8, 17);
            if (!pending(row)) continue;
            visit<false>(row, person, employer);
            c.set(0, 0);
            load(3, -0x7be0);
            c.put8(a.base + 684, 0);
            const Word team = teamOf(row, 0x102f3b3c, 13);
            const bool joined = present(team);
            c.put32(lastTeam(), team);
            if (joined) teammates(team);
        }
    }
};
} // namespace cm::aot::player_search
