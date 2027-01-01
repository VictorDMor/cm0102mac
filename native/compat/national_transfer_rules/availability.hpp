#pragma once
#include "compat/national_transfer_rules/regions.hpp"
#include "compat/transfer_rule_base/availability.hpp"
#include "compat/transfer_rule_base/windows.hpp"
#include "comp_stats_adapter.hpp"
#include "comp_util_adapter.hpp"

namespace cm::aot::national_transfer_rules {
struct Selection : transfer_rule_base::Calendar {
    using Calendar::Calendar;
    Word entry{}, rules{}, person{};
    transfer_rule_base::Fixture fixture{};

    Word common(Word back) {
        c.set({{3, rules}, {4, person}, {5, fixture.base}});
        owned<try_modern_transfer_rule_base>(0x105c47d0, back);
        return c.r(3);
    }
    bool equals(Word id, Word other) {
        c.compare(0, Int(id), Int(other));
        return id == other;
    }
    bool matches(Word id, Int slot) {
        const Word key = load(3, slot);
        return equals(id, keep(0, c.u32(key)));
    }
    bool validStaff() {
        const Word cell = load(3, -0x7be4);
        const Word index = keep(4, c.u32(person));
        const Word count = keep(0, c.u32(cell));
        c.compare(0, Int(index), Int(count));
        return Int(index) < Int(count);
    }

    // A prior appearance for another club matters only in the listed
    // competitions. Scotland also compares the fixture and player rounds.
    template<Region r> bool eligibleCompetition(Word competition, Word& id) {
        constexpr Int slot = r == england ? -0x6918 : r == scotland ? -0x6928 : r == ireland ? -0x69e0 : -0x6a5c;
        const Word key = load(3, slot);
        id = keep(5, c.u32(competition));
        if (equals(id, keep(0, c.u32(key)))) return true;
        if constexpr (r == northernIreland) return matches(id, -0x6a64) || matches(id, -0x6a60);
        if constexpr (r == ireland) return matches(id, -0x69e4) || matches(id, -0x69e8);
        return matches(id, slot - 4);
    }
    bool changedClub(Word back, bool scottish) {
        owned<try_modern_comp_stats>(0x10459cb0, back);
        const Word stats = c.r(3);
        if (!present(stats)) return false;
        const Word employer = keep(scottish ? 5 : 4, c.u32(person + 36));
        if (!present(employer)) return false;
        const Word former = keep(scottish ? 4 : 3, c.u32(stats + 8));
        if (equals(former, keep(0, c.u32(employer)))) return false;
        if (!scottish) return true;
        const Word raw = keep(0, c.u8(stats + 28));
        const Int round = c.i16(fixture.base + 52);
        c.set(4, round);
        const Int played = std::int8_t(raw);
        c.set({{3, played}, {0, played + 2}});
        c.compare(0, round, played + 2);
        return round < played + 2;
    }
    template<Region r> Word cupTied(Word competition) {
        constexpr Word afterStats = r == england || r == scotland ? 0x78 : 0x88;
        constexpr Word afterBase = r == england ? 0xb4 : r == scotland ? 0xcc : 0xc4;
        Word id{};
        if (present(competition) && eligibleCompetition<r>(competition, id) && present(keep(4, c.u32(person + 20)))) {
            const Word cell = load(3, -0x7b5c);
            const Word offset = keep(0, id * 4);
            const Word index = keep(3, c.u32(cell));
            const Word tournament = keep(3, c.u32(index + offset));
            c.set(3, c.u32(tournament + 8));
            if (changedClub(entry + afterStats, r == scotland)) return 1;
        }
        return common(entry + afterBase);
    }

    bool friendly(Word competition, Word back) {
        const Word cell = load(3, -0x7aa8);
        const Word id = keep(4, c.u32(competition));
        if (equals(id, keep(0, c.u32(cell)))) return true;
        const Word filter = load(3, -0x7b54);
        c.set(4, competition);
        c.set(3, c.u32(filter));
        owned<try_modern_fixture_filter>(0x10494d20, back);
        return flag(c.r(3));
    }
    Word brazilian(Word competition) {
        if (!present(competition) || !present(keep(0, c.u32(person + 20))) || friendly(competition, 0x105be8b0))
            return 0;
        const Word league = keep(3, c.u32(fixture.competition()));
        const Word cell = load(4, -0x7b5c);
        const Word id = keep(0, c.u32(league));
        const Word index = keep(3, c.u32(cell));
        c.set(0, id * 4);
        c.set(4, c.u32(person + 20));
        const Word tournament = keep(3, c.u32(index + id * 4));
        c.set(3, c.u32(tournament + 8));
        return changedClub(0x105be8e4, false) ? 4 : common(0x105be920);
    }

    bool roundMatches(Int expected, Word back) {
        c.set(3, c.i16(fixture.base + 48));
        owned<try_modern_comp_util>(0x104648c0, back);
        const Int code = std::int16_t(c.r(3));
        c.set(0, code);
        return equals(code, expected);
    }
    Word continental() {
        // The null branch still reads the age halfword. Do not turn
        // this into a general null check for callers with a bad row.
        if (person && !validStaff()) return common(0x105bf3cc);
        const Int age = std::int8_t(c.u16(person + 92));
        c.set(0, age);
        c.compare(0, age, 20);
        if (age < 20) return common(0x105bf3cc);
        const Word competition = keep(4, c.u32(fixture.competition()));
        const Word excluded = load(3, -0x68c4);
        const Word id = keep(5, c.u32(competition));
        if (equals(id, keep(0, c.u32(excluded)))) return common(0x105bf3f8);
        const Word cell = load(3, -0x7a2c);
        const Word first = keep(6, c.u32(cell));
        if (!equals(id, first) && !matches(id, -0x7a4c) && !matches(id, -0x7a30) && !matches(id, -0x68c0))
            return common(0x105bf44c);
        const Word table = load(4, -0x7b5c);
        const Word offset = keep(0, id * 4);
        const Word season = load(3, -0x7a98);
        const Word index = keep(4, c.u32(table));
        const Word year = keep(3, c.u32(season));
        const Word tournament = keep(4, c.u32(index + offset));
        const Word current = keep(0, c.u16(year));
        if (!equals(keep(3, c.i16(tournament + 64)), current)) return common(0x105bf488);
        if (equals(id, first)) {
            if (!roundMatches(150, 0x105bf49c)) return common(0x105bf4b8);
        } else if (roundMatches(230, 0x105bf4e8) || roundMatches(160, 0x105bf4fc)) return 0;

        const Word status = Word(c.i8(person + 109));
        c.set({{4, status - 2}, {0, 8}});
        // The final arithmetic shift sets carry only for an exact match.
        c.s.wr<1>(guest::reg::xer_ca, status == 2);
        return status == 2 ? 0 : 8;
    }

    bool afterDeadline() {
        const Word dates = keep(5, c.u32(rules + 4));
        const transfer_rule_base::Window window{dates};
        const Word end = c.sp() + 0x50, temp = c.sp() + 0x58, copy = c.sp() + 0x40;
        c.set(3, end);
        c.set(6, c.u16(fixture.base + 44));
        const Word day = keep(4, c.u8(window.endDay()));
        const Word month = keep(0, c.u8(window.endMonth()));
        const Word weekday = keep(7, c.u8(window.endWeekday()));
        c.set({{4, std::int8_t(day)}, {5, std::int8_t(month)}, {7, std::int8_t(weekday)}});
        owned<try_modern_date>(0x107156f0, 0x105c251c);
        const Word close = keep(3, c.i16(end));
        const Word year = keep(0, c.u16(end + 2));
        c.put16(temp, close);
        const Word leap = keep(3, c.u8(end + 4));
        c.put16(temp + 2, year);
        const Word joined = keep(4, c.u16(person + 78));
        const Word first = keep(0, c.u32(temp));
        c.put8(temp + 4, leap);
        c.put32(copy, first);
        const Word last = keep(0, c.u32(temp + 4));
        const Word copiedYear = keep(3, c.u16(copy + 2));
        c.put32(copy + 4, last);
        c.compare_logical(0, copiedYear, joined);
        if (copiedYear != joined) return flag(copiedYear < joined);
        const Word deadline = keep(0, c.i16(copy));
        const Word joinedDay = keep(4, c.i16(person + 76));
        const Word difference = deadline ^ joinedDay;
        carry(difference, 1);
        c.set(3, Word(Int(difference) >> 1));
        return flag(Int(deadline) < Int(joinedDay));
    }
    Word norwegian() {
        if (afterDeadline()) return 5;
        if (!present(person) || validStaff()) {
            const Word cell = load(3, -0x7b7c);
            c.set(4, person);
            c.set(3, c.u32(cell));
            owned<try_modern_contract_manager>(0x10083110, 0x105c25c4);
            if (!present(c.r(3))) {
                const Word today = load(7, -0x7b80);
                const Word now = c.sp() + 0x38, limit = c.sp() + 0x48;
                c.set({{3, limit}, {4, person + 76}, {5, 3}});
                const Word first = keep(6, c.u32(today));
                const Word last = keep(0, c.u32(today + 4));
                c.put32(now, first);
                c.put32(now + 4, last);
                owned<try_modern_date>(0x10717890, 0x105c25f0);
                if (compareDates(now, limit, true)) return 2;
            }
        }
        return common(0x105c2654);
    }

    template<Region r> Word check() {
        if constexpr (r == europe) return continental();
        const Word competition = keep(5, c.u32(fixture.competition()));
        if constexpr (r == brazil) return brazilian(competition);
        else if constexpr (r == norway || r == spain || r == usa) {
            if (!present(competition) || friendly(competition, entry + 0x54)) return 0;
            if constexpr (r == norway) return norwegian();
            else return common(entry + 0x74);
        } else return cupTied<r>(competition);
    }
};

inline void baseSelection(State& s, Port* port) {
    const Word entry = s.pc;
    Call f(s, entry, port);
    f.save<32>();
    f.push(0x40);
    f.owned<try_modern_transfer_rule_base>(0x105c47d0, entry + 16);
    f.restore<32>(0x40);
}

template<Region r> void availability(State& s, Port* port) {
    constexpr Word frame = r == norway ? 0x70 : 0x50;
    Selection f(s, s.pc, port);
    f.entry = s.pc;
    f.save<32>();
    f.spill(31);
    f.fixture = {f.keep(31, f.c.r(5))};
    f.spill(30);
    f.person = f.keep(30, f.c.r(4));
    if constexpr (r == europe) f.record(f.person);
    f.spill(29);
    f.rules = f.keep(29, f.c.r(3));
    f.push(frame);
    f.restore<29>(frame, f.check<r>());
}
} // namespace cm::aot::national_transfer_rules
