#pragma once
#include "compat/national_transfer_rules/regions.hpp"
#include "memory_primitives_adapter.hpp"

namespace cm::aot::national_transfer_rules {
// The transfer manager can consume this record whole, reduce it to one
// category or select a single cap. Unspecified fields must stay at -1.
struct Quotas : Call {
    using Call::Call;
    Word contest{}, out{}, domestic{}, division{};

    void reset(Word back) {
        auto& s = c.s;
        service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
            back, s.memory_primitives_original, s.memory_primitives_entry_original,
            s.memory_primitives_original_resume, s.memory_primitives_observer);
    }
    void cap(unsigned field, Word value) { c.put8(out + field, keep(0, value)); }
    void ageLimit(Word value) {
        c.set({{3, 21}, {0, value}});
        c.put8(out + 6, 21);
        c.put8(out + 8, value);
    }
    void keyed(Word key, Word value) {
        c.set({{3, 21}, {0, value}});
        c.put8(out + 22, 21);
        c.put8(out + 23, value);
        c.put32(out + 40, keep(0, c.u32(key)));
    }

    bool equal(Word id, Word key) {
        c.compare(0, Int(id), Int(key));
        return id == key;
    }
    bool matches(Int slot, bool byCompetition = false) {
        const Word source = byCompetition ? keep(4, c.u32(contest + 20)) : contest;
        const Word key = load(3, slot);
        const Word id = keep(4, c.u32(source));
        return equal(id, keep(0, c.u32(key)));
    }
    bool sameId(Int slot) {
        const Word key = load(3, slot);
        return equal(c.r(4), keep(0, c.u32(key)));
    }

    void spanish() {
        const bool top = matches(-0x6808) || sameId(-0x690c);
        const Word year = keep(0, c.u16(contest + 44));
        c.compare_logical(0, year, 2000);
        if (year == 2000) return cap(5, 4);
        if (!top) {
            c.compare_logical(0, year, 2001);
            if (year != 2001) {
                c.compare_logical(0, year, 2002);
                if (year != 2002) return cap(5, 2);
            }
        }
        cap(5, 3);
    }
    void turkish() {
        if (matches(-0x6a74) || sameId(-0x6a94)) return cap(2, 6);
        if (sameId(-0x6a6c)) return cap(2, 0);
        const Word competition = keep(3, c.u32(contest + 20));
        const Word id = keep(0, c.u32(domestic));
        if (equal(keep(3, c.u32(competition)), id)) keyed(domestic, 0);
    }
    void scottish() {
        const Word competition = keep(3, c.u32(contest + 20));
        const Word id = keep(0, c.u32(domestic));
        const Word league = keep(4, c.u32(competition));
        if (equal(league, id)) {
            const Word home = keep(3, c.u32(contest + 28));
            const Word tier = keep(3, c.u32(home + 48));
            if (present(tier)) {
                const Word code = keep(3, c.u32(tier));
                if (equal(code, keep(0, c.u32(division)))) return keyed(domestic, 3);
            }
        }
        if (equal(league, keep(0, c.u32(division)))) {
            ageLimit(2);
            c.put32(out + 40, keep(0, c.u32(division)));
        }
    }
};

template<Region r> void squadQuotas(State& s, Port* port) {
    constexpr bool unrestricted = r == finland || r == holland || r == ireland || r == northernIreland || r == wales;
    constexpr bool fixed = r == argentina || r == australia || r == belgium || r == croatia || r == denmark ||
                           r == england || r == japan || r == norway || r == poland || r == sweden;
    const Word entry = s.pc;
    Quotas f(s, entry, port);
    auto& c = f.c;
    f.save<32>();
    f.out = c.r(5);
    f.contest = c.r(4);
    if constexpr (unrestricted) {
        c.set(3, f.out);
        f.save_link();
        c.set({{4, Word(-1)}, {5, 44}});
        f.allocate_frame(0x40);
        f.reset(entry + 28);
        f.restore<32>(0x40);
    } else if constexpr (fixed) {
        f.spill(31);
        c.set({{31, f.out}, {4, Word(-1)}});
        f.save_link();
        c.set({{3, f.out}, {5, 44}});
        f.allocate_frame(0x40);
        f.reset(entry + 36);
        if constexpr (r == belgium) f.ageLimit(2);
        if constexpr (r == croatia) f.cap(0, 4);
        if constexpr (r == argentina) f.cap(2, 4);
        if constexpr (r == australia || r == japan) f.cap(2, 3);
        if constexpr (r == poland) f.cap(2, 5);
        if constexpr (r == denmark || r == england || r == sweden) f.cap(5, 3);
        if constexpr (r == norway) f.cap(5, 2);
        f.restore<31>(0x40);
    } else if constexpr (r == scotland || r == turkey) {
        constexpr unsigned first = r == scotland ? 28 : 29;
        f.spill(31);
        f.domestic = f.load(31, -0x7aa8);
        if constexpr (r == scotland) {
            f.spill(30);
            f.division = f.load(30, -0x67c0);
        }
        f.spill(first + 1);
        c.set({{first + 1, f.out}, {3, f.out}, {5, 44}});
        f.spill(first);
        c.set({{first, f.contest}, {4, Word(-1)}});
        f.push(0x50);
        f.reset(entry + (r == scotland ? 60 : 52));
        if constexpr (r == scotland) f.scottish();
        else f.turkish();
        f.restore<first>(0x50);
    } else {
        f.spill(31);
        c.set({{31, f.out}, {5, 44}});
        f.spill(30);
        c.set({{30, f.contest}, {3, f.out}, {4, Word(-1)}});
        f.push(0x40);
        f.reset(entry + 44);
        if constexpr (r == brazil || r == usa) {
            if (f.present(f.contest) && !f.matches(r == brazil ? -0x7aa8 : -0x6868)) f.cap(2, r == brazil ? 2 : 4);
        } else if constexpr (r == russia) {
            if (f.present(f.contest) && f.matches(-0x6ac8)) f.cap(2, 3);
        } else if constexpr (r == france) f.cap(5, f.matches(-0x67b0) ? 5 : 3);
        else if constexpr (r == germany) f.cap(5, f.present(f.contest) && f.matches(-0x68e0) ? 3 : 5);
        else if constexpr (r == greece) f.cap(5, f.present(f.contest) && f.matches(-0x6a0c) ? 5 : 4);
        else if constexpr (r == portugal) f.cap(3, f.present(f.contest) && f.matches(-0x6964, true) ? 3 : 4);
        else if constexpr (r == italy) f.ageLimit(f.matches(-0x675c, true) || f.sameId(-0x7488) ? 4 : 5);
        else if constexpr (r == spain) f.spanish();
        f.restore<30>(0x40);
    }
}
} // namespace cm::aot::national_transfer_rules
