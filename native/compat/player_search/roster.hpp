#pragma once
#include "insertion.hpp"

namespace cm::aot::player_search {
struct Roster : Insertion {
    using Insertion::Insertion;

    Word filters(Assignment a, Word mask, unsigned low) {
        c.set(3, mask);
        const Word options = keep(5, c.u32(a.base + 512));
        c.set(0, mask);
        c.set(low, c.u32(a.base + 516));
        c.set({{4, 0}, {3, 0}});
        record(keep(0, options & mask));
        return options;
    }
    bool exclude(Assignment a, Word person) {
        const Word ours = c.r(23), other = c.r(31);
        const bool byFlag = flag(invoke<0x100d12d0>(0x102ef554, {ours}));
        if (!byFlag && !present(other)) return false;
        const Word options = filters(a, 0x10000000, 6);
        const auto flagged = [&](Word bit) {
            const Word value = keep(0, c.u8(person + 106) & bit);
            record(value);
            return value != 0;
        };
        const auto atClub = [&](Word club) {
            const Word team = keep(0, c.u32(person + 36));
            c.compare_logical(0, team, club);
            return team == club;
        };
        if ((options & 0x10000000) && (byFlag ? flagged(2) : atClub(other))) return true;
        record(keep(0, options & 0x20000000));
        return (options & 0x20000000) && (byFlag ? flagged(1) : atClub(ours));
    }

    void add(Assignment a, Result row, Word person) {
        invoke<0x1030d6e0>(0x102ef644, {person, row.base});
        const Word today = c.r(26);
        const Word leap = keep(7, c.u8(today + 4));
        c.set(0, 0);
        const Word year = keep(4, c.u16(today + 2));
        c.set(6, 2);
        const Word day = keep(3, c.i16(today));
        c.set(5, person);
        c.put16(row.checked() + 2, year);
        const Word staff = keep(4, c.u32(c.r(27)));
        c.put16(row.checked(), day);
        c.set(3, c.u32(c.r(25)));
        c.put8(row.checked() + 4, leap);
        c.put8(row.flags(), 2);
        clearScores(row);
        const Word offset = keep(0, c.u32(a.scout()) * 112);
        c.set(4, staff + offset);
        note(row, 0x102ef694);
        if (search(a, row, c.r(24), 0x102ef6d0)) return;
        if (!reserve(a, 0x102ef700)) {
            alert(0x6db, 0x102ef728, 0x40, 0x38, 30, 29);
            failed(c.r(28), 0x102ef768);
        }
        append(a, row, c.r(24), 0x102ef820);
    }
};

inline void addRoster(State& s, Port* port) {
    Roster f(s, 0x102ef470, port);
    auto& c = f.c;
    f.save<19>();
    f.load(24, -0x5080);
    const Assignment a{f.keep(20, c.r(3))};
    f.load(25, -0x7440);
    f.load(26, -0x7b80);
    const Word staff = f.load(27, -0x7be0);
    f.load(28, -0x7bac);
    f.load(29, -0x7ba8);
    f.load(30, -0x5078);
    f.push(0x190);
    const Result row{c.sp() + 0x60};
    f.invoke<0x10715880>(0x102ef4ac, {f.keep(0, row.birth())});
    f.invoke<0x10715880>(0x102ef4b4, {row.checked()});
    if (f.filters(a, 0x4000000, 3) & 0x4000000) return f.finish<19>(0x190, 0);
    const Word id = f.keep(0, c.u32(a.scout()));
    const Word base = f.keep(3, c.u32(staff));
    const Word scout = f.keep(3, base + f.keep(0, id * 112));
    const Word club = f.keep(23, c.u32(scout + 36));
    if (!f.present(club)) return f.finish<19>(0x190, 0);
    const Word squad = c.sp() + 0x90;
    c.set(31, f.invoke<0x100ce320>(0x102ef51c, {club, 0, 1}));
    f.invoke<0x100d06f0>(0x102ef530, {club, squad, 0});
    c.set({{19, squad}, {22, 0}});
    for (Word i = 0; ; ++i) {
        c.compare(0, f.keep(0, i), 50);
        if (i == 50) break;
        const Word person = f.keep(21, c.u32(c.r(19)));
        if (f.present(person) && !f.exclude(a, person)) f.add(a, row, person);
        c.set({{19, c.r(19) + 4}, {22, i + 1}});
    }
    f.finish<19>(0x190, 1);
}
} // namespace cm::aot::player_search
