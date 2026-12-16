#pragma once
#include "call.hpp"
#include "compat/runtime/byte_leaf.hpp"
#include "engine/training/progression.hpp"

namespace cm::aot::training {

inline void advance_week(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d0950, services);
    auto& c = call.cpu;
    c.set(5, 0x92490000);
    const auto day = c.i16(c.r(4));
    const auto remainder = rules::day_remainder(day);
    // The signed reciprocal multiply is needed only for XER[CA].
    call.carry(Call::high(0x92492493, Word(day)) + Word(day), 2);
    c.set({{6, Word(day)}, {4, Word(day < 0)}, {0, Word(remainder)}});
    call.record(Word(remainder));
    if (!remainder) {
        const auto week = c.u16(c.r(3) + Manager::week);
        c.set({{4, week}, {0, week + 1u}});
        c.put16(c.r(3) + Manager::week, rules::following_week(week));
    }
    c.finish();
}

inline void adjustment_limits(State& s, SemanticDependencyDispatch*) {
    guest::Cpu c(s);
    compat::ByteLeafScope scope(s, 0x103d5d10, {c.r(4) + Person::lower, c.r(4) + Person::upper}, {c.r(7), c.r(6)});
    const Person person{c.r(4)};
    const auto low = rules::lower_limit(person.lower_trait(c));
    c.set({{5, 0x55555556}, {3, Word(low + 6)}, {0, Word(low)}});
    c.put8(c.r(7), std::uint8_t(low));
    // The first output may alias the next input. Keep the old order.
    const auto trait = person.upper_trait(c);
    const auto high = rules::upper_limit(trait);
    c.set({{0, Word(high)}, {3, Word(high - (trait < 0))}});
    c.put8(c.r(6), std::uint8_t(high));
    c.finish();
}

inline void compare_keys(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d5f00, services);
    auto& c = call.cpu;
    const auto b = c.u32(c.r(4));
    c.set(4, b);
    const auto a = c.u32(c.r(3));
    c.set({{0, a}, {3, rules::key_difference(a, b)}});
    c.finish();
}

} // namespace cm::aot::training
