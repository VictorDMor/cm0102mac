#pragma once
#include "compat/national_transfer_rules/counters.hpp"
#include "compat/transfer_rule_base/registration.hpp"
#include "contract_manager_adapter.hpp"

namespace cm::aot::national_transfer_rules {
using transfer_rule_base::Club;
using transfer_rule_base::Offer;

struct Decision : transfer_rule_base::Registration {
    using Registration::Registration;
    Rules rules{};
    Club destination{}, source{};
    Word person{}, date{}, error{}, key{};

    Word selected() const { return c.sp() + 0x38; }
    bool find(Word back) {
        c.put32(selected(), 0);
        c.set(5, selected());
        owned<try_modern_transfer_rule_base>(0x105c4d10, back);
        return flag(c.r(3));
    }
    bool open(Word window, Word back) {
        const Word array = keep(5, c.u32(rules.windows()));
        c.set({{3, rules.base}, {4, date}, {5, array + 12 * window}});
        owned<try_modern_transfer_rule_base>(0x105c4a70, back);
        return flag(c.r(3));
    }
    bool secondWindow() {
        const Word window = keep(3, c.u32(selected()));
        return same(keep(0, c.u8(window + 1)), 1);
    }
    bool local() {
        const Word previous = keep(3, c.u32(source.nation()));
        const Word next = keep(0, c.u32(destination.nation()));
        c.compare_logical(0, previous, next);
        return previous == next;
    }
    bool level(Word division, Word cell) {
        const Word id = keep(3, c.u32(division));
        return same(id, keep(0, c.u32(cell)));
    }
    bool designated(Word division, Int first, Int second) {
        const Word cell = load(3, first);
        const Word id = keep(4, c.u32(division));
        if (same(id, keep(0, c.u32(cell)))) return true;
        const Word alternative = load(3, second);
        return same(id, keep(0, c.u32(alternative)));
    }
    Int difference(Word previous, Word next) {
        const Int from = c.i16(previous + 24);
        c.set(3, from);
        const Int to = c.i16(next + 24);
        c.set(0, to);
        c.compare(0, from, to);
        return from - to;
    }
    Word primary(Word player, Word back) {
        c.set(3, c.u32(key));
        c.set(4, player);
        owned<try_modern_contract_manager>(0x10082f20, back);
        return c.r(3);
    }
    Word clubTotals(bool french, Word other) {
        const Word manager = load(3, -0x7b40);
        if (french) present(other);
        const Word id = keep(0, c.u32(destination.base));
        const Word transfers = keep(3, c.u32(manager));
        const Word offset = keep(0, id * Counters::stride);
        const Word records = keep(3, c.u32(transfers + Counters::table));
        return french ? keep(3, records + offset) : records + offset;
    }
    bool full(Word field, Int maximum) {
        const Int used = c.i8(field);
        c.set(0, used);
        c.compare(0, used, maximum);
        return used >= maximum;
    }
    Word portugueseCap(unsigned reg) {
        const Word division = keep(reg, c.u32(destination.division()));
        const auto matches = [&](int slot) {
            if (!present(division)) return false;
            const Word cell = load(3, slot);
            const Word id = keep(4, c.u32(division));
            return same(id, keep(0, c.u32(cell)));
        };
        if (matches(-0x67f0)) return 6;
        return matches(-0x67f4) ? 5 : 4;
    }
};

struct Registration : Decision {
    using Decision::Decision;
    Word common(Word back) {
        c.set({{3, rules.base}, {4, destination.base}, {5, person}, {6, source.base}, {7, date}, {8, error}});
        owned<try_modern_transfer_rule_base>(0x105c4230, back);
        return c.r(3);
    }
    Word argentine() {
        if (secondWindow() && full(clubTotals(false, 0), 2)) return reject(error, 14);
        return common(0x105bd92c);
    }
    Word french() {
        if (!secondWindow()) return common(0x105bf9e0);
        const Word totals = clubTotals(true, source.base);
        if (!source.base) return full(totals + 1, 1) ? reject(error, 15) : common(0x105bf978);
        return full(totals, 1) ? reject(error, 16) : common(0x105bf9c0);
    }
    Word belgian() {
        if (open(0, 0x105bde48)) return common(0x105bde6c);
        if (open(1, 0x105bde84)) {
            if (!present(source.base)) return common(0x105bdecc);
            const Word previous = keep(4, c.u32(source.division()));
            if (present(previous) && level(previous, key)) return common(0x105bdecc);
            if (present(source.base) && local()) {
                const Word next = keep(5, c.u32(destination.division()));
                if (present(next) && (!present(previous) || difference(previous, next) <= 0))
                    return reject(error, 9);
            }
            return common(0x105bdf40);
        }
        if (open(2, 0x105bdf58)) {
            const Word division = keep(3, c.u32(destination.division()));
            if (present(division) && level(division, key) && (!present(source.base) || !local()))
                return common(0x105bdfb0);
        }
        return reject(error, 9);
    }
    Word german() {
        if (open(0, 0x105c04e4)) return common(0x105c0508);
        if (!open(1, 0x105c0520)) return reject(error, 9);
        if (present(destination.base)) {
            const Word nation = keep(3, c.u32(destination.nation()));
            const Word expected = keep(0, c.u32(rules.nation()));
            c.compare_logical(0, nation, expected);
            if (nation == expected) {
                const Word division = keep(4, c.u32(destination.division()));
                if (present(division) && !designated(division, -0x6738, -0x673c)) return reject(error, 9);
            }
        }
        if (present(source.base) && local()) {
            const Word next = keep(4, c.u32(destination.division()));
            if (present(next)) {
                const Word previous = keep(3, c.u32(source.division()));
                if (!present(previous) || difference(previous, next) < 0) return reject(error, 9);
            }
        }
        return common(0x105c05fc);
    }
    Word italian() {
        if (open(0, 0x105c12e8) || open(1, 0x105c1304)) return common(0x105c1328);
        if (open(2, 0x105c1340)) {
            if (!present(source.base) || (present(primary(person, 0x105c135c)) &&
                flag(c.u8(primary(person, 0x105c1370) + 84)))) return common(0x105c1398);
        }
        return reject(error, 9);
    }

    Word spanish() {
        const Word division = keep(4, c.u32(destination.division()));
        const bool strict = !present(division) || designated(division, -0x6808, -0x680c);
        c.set(31, strict);
        if (present(person) && restricted(person, c.u32(destination.nation()), 0x105c3d24) &&
            !exempt(person, 0, 0x105c3d38) && flag(strict)) return reject(error, 21);
        return common(0x105c3d7c);
    }

    template<Region r> Word countSquad() {
        constexpr bool jp = r == japan;
        constexpr unsigned used = jp ? 22 : 29, pos = jp ? 23 : 21, offset = jp ? 24 : 22;
        const Word limit = jp ? 5 : keep(30, portugueseCap(5));
        const auto counts = [&](Word player, bool incoming) {
            const Word country = c.u32(jp ? rules.nation() : destination.nation());
            const Word back = jp ? (incoming ? 0x105c1f00 : 0x105c1f48) : (incoming ? 0x105c2c80 : 0x105c2ce0);
            if (!restricted(player, country, back)) return false;
            return jp || !exempt(player, 0, incoming ? 0x105c2c94 : 0x105c2cf4);
        };
        if (present(person) && counts(person, true)) {
            Word total = keep(used, 1);
            c.set({{pos, 0}, {offset, 0}});
            for (Word i = 0; ; ++i) {
                const Word field = keep(0, 152 + i * 4);
                const Word member = keep(jp ? 3 : 20, c.u32(destination.base + field));
                if (present(member)) {
                    const Word id = keep(jp ? 4 : 3, c.u32(member));
                    const Word size = keep(0, c.u32(key));
                    c.compare(0, Int(id), Int(size));
                    if (Int(id) < Int(size) && counts(member, false)) {
                        c.set(used, ++total);
                        if constexpr (jp) c.set(0, total);
                        else c.set({{0, limit}, {3, total}});
                        c.compare(0, total, limit);
                        if (total > limit) return reject(error, jp ? 17 : 21);
                    }
                }
                c.set({{offset, (i + 1) * 4}, {pos, i + 1}, {0, i + 1}});
                c.compare(0, i + 1, 50);
                if (i + 1 == 50) break;
            }
        }
        return common(jp ? 0x105c1fac : 0x105c2d5c);
    }

    template<Region r> Word check(Word back) {
        if (!find(back)) return reject(error, 9);
        if constexpr (r == argentina) return argentine();
        if constexpr (r == france) return french();
        if constexpr (r == belgium) return belgian();
        if constexpr (r == germany) return german();
        if constexpr (r == italy) return italian();
        if constexpr (r == spain) return spanish();
        if constexpr (r == japan || r == portugal) return countSquad<r>();
    }
};

template<Region r> void registration(State& s, Port* port) {
    constexpr bool standard = r == argentina || r == france || r == germany;
    constexpr unsigned first = standard ? 26 : r == japan ? 22 : r == portugal ? 20 : 25;
    constexpr unsigned base = r == portugal ? 23 : r == italy || r == spain ? 25 : 26;
    constexpr Word frame = r == japan || r == portugal ? 0x70 : 0x60;
    const Word entry = s.pc;
    Registration f(s, entry, port);
    auto& c = f.c;
    f.save<first>();
    f.date = f.keep(base + 4, c.r(7));
    f.destination = {f.keep(base + 1, c.r(4))};
    if constexpr (r == belgium) f.key = f.load(25, -0x6780);
    if constexpr (r == italy) f.key = f.load(31, -0x7b7c);
    if constexpr (r == japan || r == portugal) f.key = f.load(r == japan ? 25 : 31, -0x7be4);
    f.person = f.keep(base + 2, c.r(5));
    f.rules = {f.keep(base, c.r(3))};
    f.source = {f.keep(base + 3, c.r(6))};
    f.error = f.keep(base + 5, c.r(8));
    c.set(4, f.date);
    if constexpr (r == spain) c.set(31, 1);
    f.save_link();
    c.set(0, 0);
    f.allocate_frame(frame);
    f.finish<first>(frame, f.check<r>(entry + (standard ? 0x3c : 0x40)));
}
} // namespace cm::aot::national_transfer_rules
