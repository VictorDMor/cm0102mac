#pragma once
#include "rules.hpp"
#include "database_adapter.hpp"
#include "record_list_adapter.hpp"
#include "transfer_rule_base_adapter.hpp"

namespace cm::aot::transfer_rule_base {
struct Club {
    Word base;
    Word nation() const { return base + 44; }
    Word division() const { return base + 48; }
    Word squad() const { return base + 152; }
};

struct Offer {
    Word base;
    Word exchanges() const { return base + 4; }
    Word destination() const { return base + 8; }
    Word player() const { return base + 12; }
};

struct Registration : Call {
    using Call::Call;
    bool same(Word a, Word b) {
        c.compare(0, Int(a), Int(b));
        return a == b;
    }
    bool restricted(Word person, Word nation, Word back) {
        c.set({{3, person}, {4, nation}, {5, 1}});
        owned<try_modern_database>(0x100cab10, back);
        return flag(c.r(3));
    }
    bool exempt(Word person, Word nation, Word back) {
        c.set({{3, person}, {4, nation}});
        owned<try_modern_database>(0x100ca6a0, back);
        return flag(c.r(3));
    }
    Word reject(Word error, Word reason) {
        if (present(error)) c.put16(error, keep(0, reason));
        return 0;
    }
    Word window(Rules rules, Word date, Word error, Word back) {
        c.set({{3, rules.base}, {4, date}, {5, 0}});
        owned<try_modern_transfer_rule_base>(0x105c4d10, back);
        return flag(c.r(3)) ? 1 : reject(error, 9);
    }

    // The Turkish limit is zero outside the designated division.
    bool outsideDivision(Club club, unsigned reg) {
        const Word division = keep(reg, c.u32(club.division()));
        if (!present(division)) return true;
        const Word cell = load(3, -0x6a74);
        const Word id = keep(reg, c.u32(division));
        return !same(id, keep(0, c.u32(cell)));
    }
    Word spanishLimit(Club club) {
        const Word division = keep(6, c.u32(club.division()));
        const auto matches = [&](int slot) {
            if (!present(division)) return false;
            const Word cell = load(3, slot);
            const Word id = keep(5, c.u32(division));
            return same(id, keep(0, c.u32(cell)));
        };
        if (matches(-0x6808)) return 4;
        return matches(-0x680c) ? 3 : 0;
    }
    bool european(Rules rules) {
        const Word nation = keep(3, c.u32(rules.nation()));
        if (!present(nation)) return false;
        const Word continent = keep(4, c.u32(nation + 116));
        if (!present(continent)) return false;
        const Word cell = load(3, -0x7a70);
        const Word id = keep(4, c.u32(continent + 8));
        return same(id, keep(0, c.u32(cell)));
    }

    // Each pass keeps its iterator and two counters across the database
    // calls. The second pass applies the extra exemption test.
    enum class Test { squad, second, exchange };
    struct Quota {
        Test test;
        unsigned pointer, index, used, other;
        Word back;
    };
    static constexpr Quota squad{Test::squad, 19, 23, 24, 22, 0x105c4370};
    static constexpr Quota secondQuota{Test::second, 23, 24, 20, 21, 0x105c4484};
    static constexpr Quota exchange{Test::exchange, 21, 22, 30, 23, 0x105c4708};

    bool counts(const Quota& quota, Club club, Word slot, Word staffCount) {
        const Word member = keep(3, c.u32(slot));
        if (!present(member)) return false;
        if (quota.test != Test::exchange) {
            const Word id = keep(4, c.u32(member));
            const Word size = keep(0, c.u32(staffCount));
            c.compare(0, Int(id), Int(size));
            if (Int(id) >= Int(size)) return false;
        }
        if (!restricted(member, c.u32(club.nation()), quota.back)) return false;
        if (quota.test == Test::second)
            return !exempt(c.u32(slot), 0, 0x105c4498);
        return true;
    }

    // Registration tests equality before adding the candidate. An offer
    // already includes the net change and fails only *above* the limit.
    // Each scan can stop once too few slots remain to reach that bound.
    bool full(const Quota& quota, Club club, Word rawLimit, Word staffCount, Word delta = 0) {
        const bool offer = quota.test == Test::exchange;
        const Int limit = std::int8_t(rawLimit);
        Word total = delta, other = std::int8_t(-delta);
        Word slot = club.squad();
        if (offer) {
            c.set({{0, -delta}, {quota.pointer, slot}, {quota.other, other}, {31, Word(limit)}});
        } else {
            c.set(26, limit);
            if (same(limit, Word(-1))) return false;
            c.set(quota.pointer, slot);
        }
        c.set(quota.index, 0);
        const auto reached = [&](Int count) {
            c.compare(0, count, limit);
            return offer ? count > limit : count == limit;
        };
        for (Word i = 0;; ++i) {
            c.set(0, i);
            c.compare(0, i, 50);
            if (i == 50) break;
            if (counts(quota, club, slot, staffCount)) c.set(quota.used, ++total);
            else c.set(quota.other, ++other);
            if (reached(Int(keep(0, std::int8_t(total))))) break;
            const Int available = std::int8_t(other);
            c.set({{3, Word(available)}, {0, Word(50 - limit)}});
            c.s.wr<1>(guest::reg::xer_ca, Word(limit) <= 50);
            c.compare(0, available, 50 - limit);
            if (available > 50 - limit) break;
            slot += 4;
            c.set({{quota.index, i + 1}, {quota.pointer, slot}});
        }
        c.set({{3, Word(std::int8_t(total))}, {0, Word(limit)}});
        return reached(std::int8_t(total));
    }

    Word eligibility(Rules rules, Club club, Word person, Word date, Word error, Word turkey, Word staffCount) {
        const Word nation = keep(4, c.u32(club.nation()));
        const Word restrictedId = keep(0, c.u32(turkey));
        const Word country = keep(6, c.u32(nation + 104));
        Word limit = keep(18, c.u8(rules.squadLimit()));
        const bool turkish = same(country, restrictedId);
        Word second = keep(31, c.u8(rules.secondLimit()));
        if (turkish && outsideDivision(club, 5)) limit = keep(18, 0);
        else {
            const Word spain = load(3, -0x7a18);
            if (same(country, keep(0, c.u32(spain)))) second = keep(31, spanishLimit(club));
        }
        if (present(person) && restricted(person, nation, 0x105c4324) &&
            full(squad, club, limit, staffCount)) return reject(error, 20);
        if (european(rules) && present(person) && restricted(person, c.u32(club.nation()), 0x105c4420) &&
            !exempt(person, c.u32(club.nation()), 0x105c4434) &&
            full(secondQuota, club, second, staffCount)) return reject(error, 21);
        return window(rules, date, error, 0x105c4514);
    }

    bool receiving(Club club, Offer offer) {
        const Word id = keep(3, c.u32(club.base));
        return same(id, keep(0, c.u32(offer.destination())));
    }

    Word netChange(Club club, Offer offer, Word people, Word nation) {
        const bool incoming = receiving(club, offer);
        const auto included = [&](Word playerId, Word back, bool first = false) {
            const Word id = keep(0, c.u32(playerId));
            if (first) c.set(4, nation);
            else c.set(5, 1);
            const Word table = keep(3, c.u32(people));
            const Word offset = keep(0, id * 112);
            return restricted(table + offset, first ? nation : c.u32(club.nation()), back);
        };
        Word delta = 0;
        if (incoming && included(offer.player(), 0x105c45e8, true)) delta = keep(30, 1);
        const Word list = keep(3, c.u32(offer.exchanges()));
        if (!present(list)) return delta;
        c.put32(list + 12, keep(0, c.u32(list + 4)));
        for (;;) {
            c.set(3, c.u32(offer.exchanges()));
            owned<try_modern_record_list>(0x10738e00, incoming ? 0x105c4640 : 0x105c4694);
            const Word row = c.r(3);
            if (!present(row)) break;
            if (!included(row, incoming ? 0x105c4628 : 0x105c4680)) continue;
            if (incoming) return keep(30, 0);
            c.set(30, ++delta);
        }
        if (!incoming && flag(delta) && included(offer.player(), 0x105c46c0)) c.set(30, --delta);
        return delta;
    }
};

inline void registration(State& s, Port* port) {
    Registration f(s, 0x105c4230, port);
    auto& c = f.c;
    f.save<17>();
    const Rules rules{f.keep(27, c.r(3))};
    const Club club{f.keep(28, c.r(4))};
    const Word turkey = f.load(3, -0x75b0);
    const Word person = f.keep(17, c.r(5));
    const Word staffCount = f.load(25, -0x7be4);
    const Word date = f.keep(29, c.r(7)), error = f.keep(30, c.r(8));
    c.set({{24, 0}, {22, 0}, {21, 0}, {20, 0}});
    f.push(0x80);
    f.finish<17>(0x80, f.eligibility(rules, club, person, date, error, turkey, staffCount));
}

inline void offer(State& s, Port* port) {
    Registration f(s, 0x105c4550, port);
    auto& c = f.c;
    f.save<21>();
    const Club club{f.keep(26, c.r(5))};
    const Word turkey = f.load(5, -0x75b0);
    const Rules rules{f.keep(24, c.r(3))};
    const Word people = f.load(31, -0x7be0);
    const Offer proposal{f.keep(25, c.r(4))};
    const Word date = f.keep(27, c.r(6)), error = f.keep(28, c.r(7));
    c.set(30, 0);
    f.push(0x70);
    const Word nation = f.keep(8, c.u32(club.nation()));
    const Word restrictedId = f.keep(0, c.u32(turkey));
    const Word country = f.keep(3, c.u32(nation + 104));
    Word limit = f.keep(29, c.u8(rules.squadLimit()));
    if (f.same(country, restrictedId) && f.outsideDivision(club, 4)) limit = f.keep(29, 0);
    const Word delta = f.netChange(club, proposal, people, nation);
    f.flag(delta);
    if (std::int8_t(delta) > 0 && f.full(Registration::exchange, club, limit, 0, delta))
        return f.finish<21>(0x70, f.reject(error, 20));
    const Word result = f.receiving(club, proposal) ? f.window(rules, date, error, 0x105c4794) : 1;
    f.finish<21>(0x70, result);
}
} // namespace cm::aot::transfer_rule_base
