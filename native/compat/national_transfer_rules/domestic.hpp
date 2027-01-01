#pragma once
#include "compat/national_transfer_rules/registration.hpp"
#include "localization_format_adapter.hpp"

namespace cm::aot::national_transfer_rules {
// Transfer manager method +0x2c. The player may still belong to the
// supplied club. That distinction selects the wording of a refusal.
struct Domestic : Decision {
    using Decision::Decision;
    Word output{}, pool{};
    bool current() {
        const Word team = keep(0, c.u32(person + 36));
        c.compare_logical(0, destination.base, team);
        return destination.base == team;
    }
    void explain(Word local, Word other, Word back) {
        const bool ours = current();
        c.set({{3, output}, {4, pool + (ours ? local : other)}, {5, 100}, {6, 100}, {7, c.sp() + 0x38}});
        owned<try_modern_localization_format>(0x10727890, back + (ours ? 0 : 28));
    }
    void country(Int slot, Word back) {
        const Word nation = load(3, slot);
        c.set(4, c.sp() + 0x38);
        const Word countries = load(7, -0x7b98);
        c.set(5, 100);
        const Word id = keep(0, c.u32(nation));
        c.set(6, 10);
        const Word table = keep(3, c.u32(countries));
        c.set(3, table + keep(0, id * 296));
        external(0x10168a00, back);
    }
    bool german(Word nation) {
        if (std::int8_t(c.r(8))) return true;
        const Word employer = keep(3, c.u32(person + 36));
        if (present(employer)) {
            const Word country = keep(3, c.u32(employer + 44));
            if (present(country)) {
                const Word id = keep(3, c.u32(country + 104));
                if (!same(id, keep(0, c.u32(nation)))) return true;
            }
        }
        if (present(output)) {
            const Word id = keep(0, c.u32(nation));
            c.set(4, c.sp() + 0x38);
            const Word cell = load(3, -0x7b98);
            c.set(5, 100);
            const Word offset = keep(0, id * 296);
            c.set(6, 2);
            c.set(3, c.u32(cell) + offset);
            external(0x10168a00, 0x105c08e4);
            explain(0x25, 0x98, 0x105c0908);
        }
        return false;
    }
    bool italian() {
        if (flag(c.r(8))) {
            c.set(3, date);
            owned<try_modern_date>(0x10718360, 0x105c1840);
            if (same(keep(0, std::int8_t(c.r(3))), 5)) return true;
        }
        if (open(0, 0x105c1864) || open(1, 0x105c1880)) return true;
        if (present(output)) {
            country(-0x7a14, 0x105c18b8);
            explain(0xd2, 0x140, 0x105c18dc);
        }
        return false;
    }
    bool insideFinnishPeriod(bool opening) {
        const Word result = c.sp() + (opening ? 0x50 : 0x48);
        const Word copy = c.sp() + (opening ? 0x40 : 0x38);
        if (opening) c.set(6, c.u16(date + 2));
        else c.set({{4, 15}, {5, 10}});
        c.set({{3, result}, {7, Word(-1)}});
        owned<try_modern_date>(0x107156f0, opening ? 0x106bd46c : 0x106bd4dc);
        const Word at = c.r(3);
        const Word first = keep(4, c.u32(at));
        const Word last = keep(0, c.u32(at + 4));
        c.put32(copy, first);
        const Word currentYear = keep(opening ? 6 : 3, c.u16(date + 2));
        const Word year = keep(opening ? 3 : 4, c.u16(copy + 2));
        c.put32(copy + 4, last);
        c.compare_logical(0, year, currentYear);
        if (year != currentYear) return flag(opening ? year < currentYear : year > currentYear);
        const Word bound = keep(opening ? 0 : 4, c.i16(copy));
        const Word day = keep(opening ? 4 : 0, c.i16(date));
        const Word difference = bound ^ day;
        carry(difference, 1);
        c.set(3, Word(Int(difference) >> 1));
        return flag(opening ? Int(bound) < Int(day) : Int(bound) > Int(day));
    }
    bool finnish() {
        if (!insideFinnishPeriod(true) || !insideFinnishPeriod(false)) return true;
        if (present(output)) {
            const bool ours = current();
            c.set({{3, output}, {4, pool + (ours ? 0x75 : 0xa9)}});
            owned<try_modern_localization_format>(0x10727890, ours ? 0x106bd558 : 0x106bd568);
        }
        return false;
    }
};

template<Region r> void domesticTransfer(State& s, Port* port) {
    const Word entry = s.pc;
    Domestic f(s, entry, port);
    auto& c = f.c;
    f.rules = {c.r(3)};
    f.destination = {c.r(4)};
    f.person = c.r(5);
    f.output = c.r(6);
    f.date = c.r(7);
    if constexpr (r == finland) {
        f.save<27>();
        c.set({{27, f.destination.base}, {28, f.person}, {29, f.output}});
        f.pool = f.load(31, -0x4140);
        c.set({{30, f.date}, {4, 18}, {5, 7}});
        f.push(0x70);
        f.finish<27>(0x70, f.finnish());
    } else if constexpr (r == italy) {
        f.save<26>();
        f.record(f.keep(30, f.date));
        f.pool = f.load(31, -0x434c);
        c.set({{26, f.rules.base}, {27, f.destination.base}, {28, f.person}, {29, f.output}});
        f.push(0xc0);
        if (!f.date) f.date = f.load(30, -0x7b80);
        f.finish<26>(0xc0, f.italian());
    } else {
        constexpr bool de = r == germany;
        Word nation{};
        f.save<32>();
        f.spill(31);
        if constexpr (de) nation = f.load(7, -0x7af4);
        else {
            f.present(f.date);
            f.pool = f.load(31, calendar(r).source);
        }
        f.spill(30);
        c.set(30, f.output);
        if constexpr (de) f.pool = f.load(31, -0x4354);
        f.spill(29);
        c.set(29, f.person);
        f.spill(28);
        c.set(28, f.destination.base);
        f.push(0xb0, de ? 8 : 0);
        if constexpr (de) f.restore<28>(0xb0, f.german(nation));
        else {
            if (!f.date) f.date = f.load(7, -0x7b80);
            c.set({{4, f.date}, {5, 0}});
            f.owned<try_modern_transfer_rule_base>(0x105c4d10, entry + 0x44);
            const bool allowed = f.flag(c.r(3));
            if (!allowed && f.present(f.output)) {
                f.country(r == france ? -0x7a00 : -0x7574, entry + 0x7c);
                if constexpr (r == france) f.explain(0x347, 0x3b5, entry + 0xa0);
                else f.explain(0xe0, 0x14e, entry + 0xa0);
            }
            f.restore<28>(0xb0, allowed);
        }
    }
}
} // namespace cm::aot::national_transfer_rules
