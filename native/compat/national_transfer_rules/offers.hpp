#pragma once
#include "compat/national_transfer_rules/registration.hpp"

namespace cm::aot::national_transfer_rules {
struct Proposal : Decision {
    using Decision::Decision;
    Offer offer{};
    Word entry{};
    void read() {
        rules = {c.r(3)};
        offer = {c.r(4)};
        destination = {c.r(5)};
        date = c.r(6);
        error = c.r(7);
    }
    void saveArguments(unsigned reg) {
        c.set({{reg, rules.base}, {reg + 1, offer.base}, {reg + 2, destination.base}, {reg + 3, date}, {reg + 4, error}});
    }
    Word common(Word back) {
        saveArguments(3);
        owned<try_modern_transfer_rule_base>(0x105c4550, back);
        return c.r(3);
    }
    bool locate(Word back) {
        c.set({{3, rules.base}, {4, date}, {5, selected()}});
        owned<try_modern_transfer_rule_base>(0x105c4d10, back);
        return flag(c.r(3));
    }
    bool receivingFrom(Word club) {
        c.compare_logical(0, destination.base, club);
        return destination.base == club;
    }
    bool exchange() { return present(keep(0, c.u32(offer.exchanges()))); }
    Word totals(Word club, bool french) {
        const Word manager = load(3, -0x7b40);
        receivingFrom(club);
        const Word id = keep(0, c.u32(destination.base));
        const Word transfers = keep(3, c.u32(manager));
        const Word offset = keep(0, id * Counters::stride);
        const Word records = keep(3, c.u32(transfers + Counters::table));
        return french ? keep(4, records + offset) : records + offset;
    }

    Word argentine() {
        save<26>();
        const Word staff = load(8, -0x7be0);
        c.set(28, offer.base);
        const Word manager = load(9, -0x7b7c);
        c.set(27, rules.base);
        const Word cache = load(26, -0x7b78);
        c.set({{29, destination.base}, {30, date}, {31, error}});
        save_link();
        c.set(0, 0);
        allocate_frame(0x60);
        c.put32(selected(), 0);
        c.set(3, c.u32(manager));
        const Word id = keep(0, c.u32(offer.player()));
        const Word table = keep(4, c.u32(staff));
        c.set(4, table + keep(0, id * 112));
        owned<try_modern_contract_manager>(0x10082f20, 0x105bd9b0);
        const Word contract = c.r(3);
        const bool found = present(contract);
        c.put32(cache, contract);
        Word employer = 0;
        if (found) {
            const Word team = keep(0, c.u32(contract + 4));
            const Word clubs = load(3, -0x7be8);
            const Word offset = keep(0, team * Counters::clubBytes);
            employer = keep(3, c.u32(clubs)) + offset;
        }
        c.set(26, employer);
        const bool outgoing = receivingFrom(employer);
        if (outgoing && !exchange()) return common(0x105bda04);
        if (!locate(0x105bda18)) return reject(error, 9);
        if (secondWindow()) {
            const Word counter = totals(employer, false);
            const Int used = std::int8_t(keep(0, c.u8(counter)));
            c.set(4, used);
            Int added = 1;
            if (outgoing) {
                const Word list = keep(3, c.u32(offer.exchanges()));
                added = std::int8_t(c.u16(list));
            }
            c.set(0, used + added);
            c.compare(0, used + added, 2);
            if (used + added > 2) return reject(error, 14);
        }
        return common(0x105bdaa8);
    }

    Word french() {
        save<26>();
        const Word clubs = load(8, -0x7be8);
        saveArguments(27);
        save_link();
        c.set(0, 0);
        allocate_frame(0x60);
        c.put32(selected(), 0);
        const Word table = keep(8, c.u32(clubs));
        const Word id = keep(0, c.u32(offer.destination()));
        const Word team = keep(26, table + keep(0, id * Counters::clubBytes));
        const bool incoming = receivingFrom(team);
        if (!incoming && !exchange()) return common(0x105bfa68);
        if (!locate(0x105bfa7c)) return reject(error, 9);
        if (secondWindow()) {
            const Word counter = totals(team, true);
            Word reason = 16;
            Int sum;
            if (incoming) {
                const bool second = flag(c.u8(offer.base + 55));
                if (second) reason = 15;
                const Int used = c.i8(counter + second);
                c.set(3, used);
                sum = used + 1;
            } else {
                const Word list = keep(3, c.u32(offer.exchanges()));
                const Word used = keep(4, c.u8(counter));
                const Int added = std::int8_t(c.u16(list));
                c.set(3, std::int8_t(used));
                sum = std::int8_t(used) + added;
            }
            c.set(0, sum);
            c.compare(0, sum, 1);
            if (sum > 1) return reject(error, reason);
        }
        return common(0x105bfb68);
    }

    Word italian() {
        save<27>();
        const Word clubs = load(8, -0x7be8);
        saveArguments(27);
        push(0x60);
        const Word id = keep(0, c.u32(offer.destination()));
        const Word table = keep(8, c.u32(clubs));
        const bool incoming = receivingFrom(keep(0, table + id * Counters::clubBytes));
        if (!incoming && !exchange()) return common(0x105c15d4);
        // Unlike the two counter-based rules, the first search receives
        // the pre-existing stack word. The third period treats an exchange
        // from the other club differently from a new arrival.
        if (!locate(incoming ? 0x105c142c : 0x105c1510)) return reject(error, 9);
        if (open(0, incoming ? 0x105c1444 : 0x105c1528) || open(1, incoming ? 0x105c1460 : 0x105c1544))
            return common(incoming ? 0x105c1480 : 0x105c1564);
        if (open(2, incoming ? 0x105c1498 : 0x105c157c)) {
            if (incoming && flag(c.u8(offer.base + 55))) return common(0x105c14c4);
        } else if (!incoming) return common(0x105c15b4);
        return reject(error, 9);
    }

    Word throughRegistration() {
        save<23>();
        c.set({{26, offer.base}, {25, rules.base}});
        const Word staff = load(4, -0x7be0);
        c.set(27, destination.base);
        const Word manager = load(3, -0x7b7c);
        c.set(28, date);
        const Word cache = load(23, -0x7b78);
        c.set(29, error);
        const Word clubs = load(31, -0x7be8);
        c.set(24, 0);
        push(0x60);
        const Word id = keep(0, c.u32(offer.player()));
        const Word table = keep(4, c.u32(staff));
        const Word offset = keep(0, id * 112);
        c.set(3, c.u32(manager));
        person = keep(30, table + offset);
        c.set(4, person);
        owned<try_modern_contract_manager>(0x10082f20, entry + 0x54);
        const Word contract = c.r(3);
        const bool found = present(contract);
        c.put32(cache, contract);
        bool employed = false;
        if (found) {
            const Word packed = Word(c.u8(contract + 56) & 0xfe) << 24;
            carry(packed, 26);
            const Int kind = Int(packed) >> 26;
            c.set(0, kind);
            employed = !same(kind, 5);
            if (employed) c.set(24, 1);
        }
        c.compare(0, employed, 0);
        Word employer = 0;
        if (employed) {
            const Word saved = keep(3, c.u32(cache));
            const Word list = keep(4, c.u32(clubs));
            const Word index = keep(0, c.u32(saved + 4));
            employer = list + keep(0, index * Counters::clubBytes);
        }
        c.set(6, employer);
        const Word target = keep(0, c.u32(offer.destination()));
        const Word list = keep(3, c.u32(clubs));
        const Word team = keep(7, list + keep(0, target * Counters::clubBytes));
        const bool incoming = receivingFrom(team);
        if (!incoming && !exchange()) return common(entry + 0x130);

        // The descriptor is writable. Both directions call the dynamic
        // registration method, then restore the caller's TOC.
        if (!incoming) c.set({{3, rules.base}, {4, employer}});
        const Word vtable = keep(12, c.u32(rules.base));
        c.set({{3, rules.base}, {4, incoming ? team : employer}, {5, person}, {6, incoming ? employer : team}});
        if (!incoming) c.set(7, date);
        c.set(12, c.u32(vtable + 20));
        c.set({{7, date}, {8, error}});
        external(0x10781320, entry + (incoming ? 0xd8 : 0x110));
        c.set(2, c.u32(c.sp() + 20));
        return c.r(3);
    }
};

template<Region r> void proposal(State& s, Port* port) {
    const Word entry = s.pc;
    Proposal f(s, entry, port);
    f.entry = entry;
    f.read();
    if constexpr (r == argentina) f.finish<26>(0x60, f.argentine());
    else if constexpr (r == france) f.finish<26>(0x60, f.french());
    else if constexpr (r == italy) f.finish<27>(0x60, f.italian());
    else f.finish<23>(0x60, f.throughRegistration());
}
} // namespace cm::aot::national_transfer_rules
