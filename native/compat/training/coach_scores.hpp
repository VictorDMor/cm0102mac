#pragma once
#include "coaching.hpp"
#include "database_adapter.hpp"
#include "engine/training/effects.hpp"

namespace cm::aot::training::detail {

class CoachScores {
    Call& call;
    guest::Cpu& c;
    CoachRow row;
    Word attributes;

    Word measure(Word field, Word back) {
        c.set(4, c.u8(attributes + field));
        c.set(3, attributes);
        call.owned<try_modern_database>(0x100d2f50, back);
        return c.r(3);
    }
    Word score(rules::Area area) {
        using enum rules::Area;
        switch (area) {
        case fitness:
        case skill: {
            const bool reverse = area == fitness;
            const auto primary = std::int8_t(measure(0x30, reverse ? 0x103d2fe0 : 0x103d2fb0));
            const auto secondary = c.i8(attributes + 0x32);
            const auto sum = Word(primary + (reverse ? 21 - secondary : secondary));
            call.carry(sum + (sum >> 31), 1);
            return Word(rules::paired_score(primary, secondary, reverse));
        }
        case tactics: {
            const auto first = std::int8_t(measure(0x41, 0x103d2f64));
            c.set(4, c.u8(attributes + 0x30));
            c.set({{20, Word(first)}, {3, attributes}});
            call.owned<try_modern_database>(0x100d2f50, 0x103d2f74);
            const auto second = std::int8_t(c.r(3));
            const auto third = c.i8(attributes + 0x32);
            c.set(4, Word(third));
            return Word(rules::combined_score(first, second, third));
        }
        case shooting: {
            const auto primary = std::int8_t(measure(0x30, 0x103d2f20));
            const auto secondary = c.i8(attributes + 0x2e);
            c.set({{0, Word(secondary)}, {4, 0x55550000}});
            c.set(5, c.u8(attributes + 0x32));
            c.set({{6, Word(primary)}, {4, 0x55555556}});
            return Word(rules::combined_score(primary, secondary, std::int8_t(c.r(5))));
        }
        case goalkeeping:
            return measure(0x31, 0x103d3014);
        }
    }

    // Each individual score is reduced by the workload measured before
    // this pass. The table and the integer conversion both live on stack.
    void assign(rules::Area area, unsigned workload) {
        const auto raw = score(area);
        c.set({{20, raw}, {0, Word(std::int8_t(raw)) ^ 0x80000000}, {3, 0x43300000}});
        c.set(5, c.toc(slot::coefficients));
        c.put32(c.sp() + 0x94, c.r(0));
        c.set({{0, workload}, {4, 4 * workload}});
        c.set_f(2, c.f64(c.r(5) + 8));
        c.put32(c.sp() + 0x90, c.r(3));
        c.set({{3, c.sp() + 0x74}, {0, 4 * workload - 4}});
        c.set_f(1, c.f64(c.sp() + 0x90));
        c.set_f(0, c.f32(c.r(3) + c.r(0)));
        guest::Fpu fp(c);
        c.set_f(1, fp.fsubs(c.f(1), c.f(2)));
        c.put64(c.sp() + 0x88, fp.fctiwz(0, fp.fdivs(c.f(1), c.f(0))));
        const auto divided = std::int8_t(c.u32(c.sp() + 0x8c));
        const auto result = rules::assigned_score(divided);
        c.set({{3, Word(divided)}, {0, result}, {20, result}});
        c.compare(0, divided, divided < 1 ? 1 : 20);
        c.put8(row.area(std::int8_t(area)), result);
    }

    bool enabled(unsigned i) {
        const auto value = c.i8(row.area(std::int8_t(i)));
        c.set(0, Word(value));
        call.record(c.r(0));
        return value != 0;
    }

public:
    CoachScores(Call& call, CoachRow row, Word attributes)
        : call(call), c(call.cpu), row(row), attributes(attributes) {}

    void refresh() {
        unsigned workload = 0;
        c.set({{4, 0}, {21, 0}});
        for (unsigned i = 0; i < rules::coaching_areas; ++i) {
            c.compare(0, i, rules::coaching_areas);
            c.set({{3, i}, {0, i + 4}});
            if (enabled(i)) {
                ++workload;
                c.set(21, workload);
            }
            c.set(4, i + 1);
        }
        c.set(22, 0);
        for (unsigned i = 0;; ++i) {
            c.set(0, i);
            c.compare(0, i, rules::coaching_areas);
            if (i == rules::coaching_areas) break;
            c.set({{3, i}, {24, i + 4}});
            if (enabled(i)) {
                c.compare(0, i, i == 2 ? 2 : i < 2 ? 0 : 4);
                assign(rules::Area(i), workload);
            }
            c.set(22, i + 1);
        }
    }
};

} // namespace cm::aot::training::detail
