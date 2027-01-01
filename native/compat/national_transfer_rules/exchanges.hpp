#pragma once
#include "compat/national_transfer_rules/offers.hpp"

namespace cm::aot::national_transfer_rules {
// A swap is evaluated twice, once for each club. The proposed destination
// and the rule's current subject are not interchangeable.
template<Region r> struct Exchange : Proposal {
    static constexpr bool jp = r == japan, pt = r == portugal;
    static constexpr unsigned first = jp ? 21 : pt ? 18 : 19;
    static constexpr unsigned deltaReg = jp ? 26 : pt ? 19 : 25;
    static constexpr unsigned rowReg = jp ? 26 : pt ? 18 : 19;
    static constexpr Word frame = jp ? 0x70 : 0x80;
    using Proposal::Proposal;
    Word people{}, teams{}, count{}, top{}, next{}, delta{};
    Club target{};

    void participants() {
        constexpr unsigned args = jp ? 21 : pt ? 27 : 20;
        save<first>();
        c.set(args, rules.base);
        people = load(jp ? 30 : pt ? 23 : 28, -0x7be0);
        c.set(args + 1, offer.base);
        const Word manager = load(3, -0x7b7c);
        if constexpr (r == spain) {
            next = load(29, -0x680c);
            c.set(22, destination.base);
            key = load(19, -0x7b78);
            c.set(23, date);
            teams = load(30, -0x7be8);
            c.set(24, error);
            top = load(31, -0x6808);
        } else {
            key = load(rowReg, -0x7b78);
            c.set(args + 2, destination.base);
            teams = load(jp ? 29 : 22, -0x7be8);
            c.set(args + 3, date);
            count = load(jp ? 31 : 24, -0x7be4);
            c.set(args + 4, error);
            if constexpr (pt) {
                next = load(25, -0x67f4);
                top = load(26, -0x67f0);
            }
        }
        push(frame);
        const Word id = keep(0, c.u32(offer.player()));
        const Word table = keep(4, c.u32(people));
        const Word offset = keep(0, id * 112);
        c.set(3, c.u32(manager));
        person = keep(jp ? 27 : pt ? 20 : 26, table + offset);
        c.set(4, person);
        owned<try_modern_contract_manager>(0x10082f20, jp ? 0x105c2034 : pt ? 0x105c2dec : 0x105c3e08);
        const Word contract = c.r(3);
        const bool found = present(contract);
        c.put32(key, contract);
        Word employer = 0;
        if (found) {
            const Word club = keep(0, c.u32(contract + 4));
            const Word records = keep(3, c.u32(teams));
            employer = records + keep(0, club * Counters::clubBytes);
        }
        source = {keep(jp ? 28 : pt ? 21 : 27, employer)};
    }

    bool exchangeCounts(Word row) {
        const Word player = keep(0, c.u32(row));
        c.set(5, 1);
        const Word table = keep(3, c.u32(people));
        const Word offset = keep(0, player * 112);
        const Word nation = c.u32(jp ? rules.nation() : destination.nation());
        if (!restricted(table + offset, nation, jp ? 0x105c20a0 : pt ? 0x105c2e58 : 0x105c3e74)) return false;
        if constexpr (jp) return true;
        // Exemptions look the row up again after the nationality query.
        const Word current = keep(0, c.u32(row));
        c.set(4, 0);
        const Word records = keep(3, c.u32(people));
        const Word address = records + keep(0, current * 112);
        return !exempt(address, 0, pt ? 0x105c2e78 : 0x105c3e94);
    }
    void countExchanges() {
        const Word id = keep(0, c.u32(offer.destination()));
        c.set(deltaReg, 0);
        const Word list = keep(4, c.u32(offer.exchanges()));
        const Word offset = keep(0, id * Counters::clubBytes);
        const Word table = keep(3, c.u32(teams));
        const bool exchanges = present(list);
        target = {keep(jp ? 29 : pt ? 22 : 30, table + offset)};
        if (!exchanges) return;
        c.put32(list + 12, keep(0, c.u32(list + 4)));
        for (;;) {
            c.set(3, c.u32(offer.exchanges()));
            owned<try_modern_record_list>(0x10738e00, jp ? 0x105c20b4 : pt ? 0x105c2e8c : 0x105c3ea8);
            const Word row = c.r(3);
            if constexpr (jp) present(row);
            else record(keep(rowReg, row));
            if (!row) return;
            if (exchangeCounts(row)) c.set(deltaReg, ++delta);
        }
    }

    Word portugueseLimit() {
        // Even on the outgoing side, the destination sets the maximum.
        const Word division = keep(4, c.u32(target.division()));
        if (present(division) && level(division, top)) return 6;
        if (present(division) && level(division, next)) return 5;
        return 4;
    }
    bool spanishDivision() {
        const Word division = keep(3, c.u32(target.division()));
        if (!present(division)) return true;
        const Word id = keep(3, c.u32(division));
        return same(id, keep(0, c.u32(top))) || same(id, keep(0, c.u32(next)));
    }

    template<bool incoming> bool overQuota(Word used, Word maximum) {
        constexpr unsigned position = jp ? 27 : incoming ? 19 : 25;
        constexpr unsigned offset = jp ? 26 : incoming ? 18 : 22;
        constexpr unsigned usedReg = jp ? (incoming ? 28 : 29) : incoming ? 21 : 19;
        const Club team = incoming ? target : source;
        c.set({{position, 0}, {offset, 0}});
        for (Word i = 0; ; ++i) {
            const Word field = keep(0, 152 + i * 4);
            const Word member = keep(pt && incoming ? 23 : 3, c.u32(team.base + field));
            if (present(member)) {
                const Word id = keep(jp ? 4 : 3, c.u32(member));
                const Word size = keep(0, c.u32(count));
                c.compare(0, Int(id), Int(size));
                if (Int(id) < Int(size)) {
                    // Portugal's outgoing loop validates each squad ID but
                    // repeats both eligibility tests on the offered player.
                    const Word subject = pt && !incoming ? person : member;
                    const Word nation = c.u32(jp ? rules.nation() : team.nation());
                    constexpr Word test = jp ? (incoming ? 0x105c2144 : 0x105c2254)
                                             : (incoming ? 0x105c2f80 : 0x105c3100);
                    if (restricted(subject, nation, test) && (jp || !exempt(subject, 0, incoming ? 0x105c2f94 : 0x105c3114))) {
                        c.set(usedReg, ++used);
                        const Int total = std::int8_t(used);
                        if constexpr (jp) c.set(0, total);
                        else c.set({{0, maximum}, {3, total}});
                        c.compare(0, total, maximum);
                        if (total > Int(maximum)) return true;
                    }
                }
            }
            c.set({{offset, (i + 1) * 4}, {position, i + 1}, {0, i + 1}});
            c.compare(0, i + 1, 50);
            if (i + 1 == 50) return false;
        }
    }

    bool positive(Word amount, unsigned reg) {
        c.set(3, amount);
        flag(amount);
        const Int value = std::int8_t(amount);
        c.set(reg, value);
        return value > 0;
    }

    Word arriving() {
        constexpr Word resume = jp ? 0x105c21a4 : pt ? 0x105c2ff8 : 0x105c3f54;
        if (!locate(jp ? 0x105c20d4 : pt ? 0x105c2eac : 0x105c3ec8)) return reject(error, 9);
        const Word nation = c.u32(jp ? rules.nation() : destination.nation());
        if (!restricted(person, nation, jp ? 0x105c20ec : pt ? 0x105c2ec4 : 0x105c3ee0) ||
            (!jp && exempt(person, 0, pt ? 0x105c2ed8 : 0x105c3ef4))) return common(resume);
        if constexpr (r == spain) {
            if (!spanishDivision()) return reject(error, 21);
        } else {
            const Word limit = jp ? 5 : keep(20, portugueseLimit());
            const Word outgoing = Word(std::int8_t(delta));
            c.s.wr<1>(guest::reg::xer_ca, outgoing <= 1);
            if (positive(1 - outgoing, jp ? 28 : 21) && overQuota<true>(c.r(0), limit))
                return reject(error, jp ? 17 : 21);
        }
        return common(resume);
    }

    Word departing() {
        if (!exchange()) return common(jp ? 0x105c22e8 : pt ? 0x105c31ac : 0x105c4064);
        if (!locate(jp ? 0x105c21dc : pt ? 0x105c3030 : 0x105c3f8c)) return reject(error, 9);
        const Word nation = c.u32(jp ? rules.nation() : source.nation());
        const bool restrictedPlayer = restricted(person, nation, jp ? 0x105c21f4 : pt ? 0x105c3048 : 0x105c3fa4);
        if constexpr (jp) {
            // The outgoing rule subtracts one when the test returns zero.
            const Word added = Word(std::int8_t(delta)) - !restrictedPlayer;
            if (positive(added, 29) && overQuota<false>(c.r(0), 5)) return reject(error, 17);
        } else {
            if (restrictedPlayer && !exempt(person, 0, pt ? 0x105c305c : 0x105c3fb8)) {
                delta = Word(std::int8_t(delta - 1));
                if constexpr (pt) c.set(19, delta);
            }
            flag(delta);
            if (std::int8_t(delta) > 0) {
                if constexpr (pt) {
                    const Word limit = keep(23, portugueseLimit());
                    if (overQuota<false>(delta, limit)) return reject(error, 21);
                } else if (!spanishDivision()) return reject(error, 21);
            }
        }
        return common(jp ? 0x105c22b4 : pt ? 0x105c3178 : 0x105c4030);
    }
};

template<Region r> void exchangeProposal(State& s, Port* port) {
    Exchange<r> f(s, s.pc, port);
    f.read();
    f.participants();
    f.countExchanges();
    const Word result = f.receivingFrom(f.target.base) ? f.arriving() : f.departing();
    f.template finish<Exchange<r>::first>(Exchange<r>::frame, result);
}
} // namespace cm::aot::national_transfer_rules
