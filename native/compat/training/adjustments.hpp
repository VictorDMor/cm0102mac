#pragma once
#include "call.hpp"
#include "database_adapter.hpp"
#include "engine/training/adjustments.hpp"

namespace cm::aot::training {

struct Adjustments {
    Word row;
    static constexpr Word saved = 0x37fa;

    // Remember reads the two nibbles independently. The next read must
    // see a write through an aliased TOC cell or an observer.
    void remember(Call& call) const {
        auto& c = call.cpu;
        for (Word i = 0; i < rules::adjustment_count; ++i) {
            const auto packed = c.u8(row + 4 + i / 2);
            const bool first = i % 2 == 0;
            const auto delta = rules::change(packed, first);
            call.carry((Word(packed) << (first ? 24 : 28)) & 0xf8000000u, 28);
            c.set(0, Word(delta));
            c.put8(c.r(2) - saved - i, c.r(0));
        }
    }

    static void recall(guest::Cpu& c, Word buffer) {
        constexpr unsigned values[]{8, 7, 6, 5, 0};
        for (Word i = 0; i < rules::adjustment_count; ++i) c.set(values[i], c.u8(c.r(2) - saved - i));
        for (Word i = 0; i < rules::adjustment_count; ++i) c.put8(buffer + i, c.r(values[i]));
    }

    // The inverse uses a fresh read per pair. Attribute queries keep
    // the row in a nonvolatile register and publish the output earlier.
    void inverse(Call& call, Word buffer, bool query = false) const {
        auto& c = call.cpu;
        for (Word i = 0; i < 2; ++i) {
            const auto packed = c.u8(row + 4 + i);
            if (query && !i) {
                c.set(31, c.r(3));
                c.set({{3, c.r(27)}, {4, c.r(28)}, {5, buffer}});
            }
            const auto first = Word(-rules::change(packed, true));
            const auto second = Word(-rules::change(packed, false));
            c.s.wr<1>(guest::reg::xer_ca, 0);
            c.set({{6, first}, {0, second}});
            c.put8(buffer + i * 2, first);
            c.put8(buffer + i * 2 + 1, second);
        }
        const auto packed = c.u8(row + 6);
        call.carry(Word(packed) << 24 & 0xf8000000u, 28);
        c.set(0, Word(-rules::change(packed, true)));
        c.put8(buffer + 4, c.r(0));
    }
};

inline void exchange_adjustments(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d3f70, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Person person{c.r(4)};
    const auto restore = std::int8_t(c.r(5));
    call.save<32>();
    call.spill(31);
    c.compare_logical(0, person.address, 0);
    c.set(31, c.toc(slot::literals));
    call.spill(30);
    c.set(30, c.toc(slot::messages));
    call.push(0x70);
    if (person.address) {
        c.set(6, person.player(c));
        c.compare_logical(0, c.r(6), 0);
    }
    if (!person.address || !c.r(6)) {
        call.report(c.r(31), c.r(30), {0x61f, 0x48, 0x38, 0x103d3fb8});
        call.stop();
        return call.restore<30>(0x70, c.r(3));
    }
    c.set(6, c.u32(c.r(6)));
    c.set(0, Word(restore));
    call.record(c.r(0));
    const auto base = training.assignment_table(c);
    const auto offset = c.r(6) * Manager::assignment_size;
    const Adjustments changes{base + offset};
    c.set({{5, changes.row}, {0, offset}});
    const auto buffer = c.sp() + 0x40;
    if (restore) {
        Adjustments::recall(c, buffer);
    } else {
        changes.remember(call);
        changes.inverse(call, buffer);
    }
    c.set(5, buffer);
    call.manager(0x103d30d0, 0x103d40f0);
    call.restore<30>(0x70, c.r(3));
}

// The screen queries the real attribute twice, temporarily undoing the
// training changes. Re-apply the bytes left by the second query.
inline void attribute_change(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d4110, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Person person{c.r(4)};
    const Word attribute = c.r(5);
    call.save<27>();
    c.set(28, person.address);
    call.record(person.address);
    c.set(31, c.toc(slot::messages));
    c.set(30, c.toc(slot::literals));
    c.set({{27, training.address}, {29, attribute}});
    call.push(0x80);
    if (person.address) {
        c.set(3, person.player(c));
        c.compare_logical(0, c.r(3), 0);
    }
    if (!person.address || !c.r(3)) {
        call.report(c.r(30), c.r(31), {0x655, 0x48, 0x38, 0x103d415c});
        c.set(4, c.toc(slot::running));
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(4), 0);
        return call.finish<27>(0x80, 0);
    }
    c.set(0, c.u32(c.r(3)));
    c.set(3, person.address);
    const auto base = training.assignment_table(c);
    const auto offset = c.r(0) * Manager::assignment_size;
    const Adjustments changes{base + offset};
    c.set({{5, base}, {4, attribute}, {0, offset}, {30, changes.row}});
    call.owned<try_modern_database>(0x100d1cb0, 0x103d41bc);
    const auto current = c.r(3);
    const auto buffer = c.sp() + 0x40;
    changes.inverse(call, buffer, true);
    call.manager(0x103d30d0, 0x103d422c);
    c.set({{3, person.address}, {4, attribute}});
    call.owned<try_modern_database>(0x100d1cb0, 0x103d4238);
    const auto untrained = c.r(3);
    c.set(0, c.u8(buffer));
    c.set(29, untrained);
    c.set(8, c.u8(buffer + 1));
    c.set({{3, training.address}, {9, 0u - c.r(0)}});
    c.set(7, c.u8(buffer + 2));
    c.set(6, c.u8(buffer + 3));
    c.set(4, person.address);
    c.set(0, c.u8(buffer + 4));
    c.set(5, buffer);
    constexpr unsigned values[]{9, 8, 7, 6, 0};
    for (Word i = 0; i < rules::adjustment_count; ++i) {
        if (i + 1 < rules::adjustment_count) c.set(values[i + 1], 0u - c.r(values[i + 1]));
        c.put8(buffer + i, c.r(values[i]));
    }
    call.manager(0x103d30d0, 0x103d4288);
    c.set(0, current - untrained);
    call.finish<27>(0x80, Word(rules::attribute_difference(current, untrained)));
}
} // namespace cm::aot::training
