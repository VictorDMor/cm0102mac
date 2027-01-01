#pragma once
#include "rules.hpp"
#include "contract_manager_adapter.hpp"
#include "database_adapter.hpp"
#include "fixture_filter_adapter.hpp"

namespace cm::aot::transfer_rule_base {
struct Fixture {
    Word base;
    Word competition() const { return base + 20; }
    Word home() const { return base + 28; }
    Word away() const { return base + 32; }
};

struct Availability : Call {
    using Call::Call;
    Word cache{}, person{}, clubs{}, contracts{}, friendlies{}, statistics{};
    Fixture fixture{};

    Word contract(Word target, Word back) {
        c.set({{3, c.u32(contracts)}, {4, person}});
        owned<try_modern_contract_manager>(target, back);
        return c.r(3);
    }

    bool specialCompetition(Word back) {
        c.set(3, c.u32(statistics));
        c.set(4, c.u32(fixture.competition()));
        owned<try_modern_fixture_filter>(0x104abf40, back);
        return flag(c.r(3));
    }
    bool friendly(Word competition, Word back) {
        c.set(4, competition);
        owned<try_modern_fixture_filter>(0x10494d20, back);
        return flag(c.r(3));
    }

    bool primaryRestriction() {
        if (specialCompetition(0x105c4814)) return false;
        c.set(3, c.u32(friendlies));
        if (friendly(c.u32(fixture.competition()), 0x105c4828)) return false;
        if (!present(contract(0x10082f20, 0x105c483c))) return false;
        const Word primary = contract(0x10082f20, 0x105c4850);
        const Word packed = Word(c.u8(primary + 56) & 0xfe) << 24;
        carry(packed, 26);
        const Int type = Int(packed) >> 26;
        c.set(0, type);
        c.compare(0, type, 5);
        return type == 5;
    }

    bool matches(Word club, Word field) {
        const Word other = keep(0, c.u32(field));
        c.compare_logical(0, club, other);
        return club == other;
    }

    bool outsideLeague(Word club) {
        const Word competition = keep(4, c.u32(fixture.competition()));
        if (matches(competition, club + 48) || matches(competition, club + 52)) return false;
        c.set(3, c.u32(friendlies));
        return !friendly(competition, 0x105c48e0) && !specialCompetition(0x105c48f4);
    }

    // Both lookups update the manager's last primary contract. The away
    // check must see any changes made by the home lookup.
    bool againstParent(Word team, Word back) {
        const Word primary = contract(0x10082f20, back);
        const bool found = present(primary);
        c.put32(cache, primary);
        Word club = 0;
        if (found) {
            const Word id = keep(0, c.u32(primary + 4));
            const Word table = keep(3, c.u32(clubs));
            club = table + keep(0, id * 584);
        }
        c.set(3, club);
        const Word opponent = keep(0, c.u32(team));
        c.compare_logical(0, opponent, club);
        return opponent == club;
    }

    Word check(Rules rules) {
        if (!flag(c.u8(rules.flags())) && primaryRestriction()) return 3;
        const Word loan = keep(24, contract(0x10083110, 0x105c487c));
        record(loan);
        if (!loan) return 0;
        c.set(3, c.u32(fixture.home()));
        owned<try_modern_database>(0x100c7d00, 0x105c488c);
        if (flag(c.r(3))) return 0;
        const Word club = keep(3, c.u32(person + 36));
        if (!matches(club, fixture.home()) && !matches(club, fixture.away())) return 0;
        if (!flag(c.u8(loan + 28)) && outsideLeague(club)) return 10;
        if (!flag(c.u8(loan + 29)) &&
            (againstParent(fixture.home(), 0x105c491c) || againstParent(fixture.away(), 0x105c4958))) return 11;
        return 0;
    }
};

inline void availability(State& s, Port* port) {
    Availability f(s, 0x105c47d0, port);
    const Rules rules{f.c.r(3)};
    f.save<24>();
    f.cache = f.load(27, -0x7b78);
    f.person = f.keep(25, f.c.r(4));
    f.clubs = f.load(28, -0x7be8);
    f.fixture = {f.keep(26, f.c.r(5))};
    f.contracts = f.load(29, -0x7b7c);
    f.friendlies = f.load(30, -0x7b54);
    f.statistics = f.load(31, -0x7b34);
    f.push(0x60);
    f.finish<24>(0x60, f.check(rules));
}
} // namespace cm::aot::transfer_rule_base
