#pragma once
#include "call.hpp"
namespace cm::aot::key_nation {
namespace group {
inline constexpr int first[] = {-0x7bc0, -0x7ae8, -0x7ae0, -0x7adc, -0x7aec, -0x7ad8, -0x7ae4};
inline constexpr int second[] = {-0x7a40, -0x6948, -0x7af0, -0x6950, -0x694c,
                                 -0x6940, -0x6944, -0x6a3c, -0x6b00, -0x693c};
template <auto& Slots> void contains(State& s, Word entry, Word line, SemanticDependencyDispatch* services) {
    Call call(s, entry, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.compare_logical(0, c.r(3), 0);
    c.set(31, c.toc(slot::text));
    call.spill(30);
    c.set(30, c.toc(slot::message));
    call.push(0x70);
    if (c.cr(0) & 2) {
        call.alert(c.r(31), c.r(30), {line, 0x40, 0x38, entry + 0x3c});
        call.fail();
        return call.restore<30>(0x70);
    }
    // Fetch the first slot before the ID and look up the remaining cells
    // only until the first match. A table slot may be replaced mid-query.
    c.set(4, c.toc(Slots[0]));
    c.set(5, c.u32(c.r(3)));
    for (unsigned i = 0; i < std::size(Slots); ++i) {
        if (i) c.set(3, c.toc(Slots[i]));
        c.set(0, c.u32(c.r(i ? 3 : 4)));
        c.compare(0, std::int32_t(c.r(5)), std::int32_t(c.r(0)));
        if (c.cr(0) & 2) return call.restore<30>(0x70, 1);
    }
    call.restore<30>(0x70, 0);
}
} // namespace group
inline void first_group(State& s, SemanticDependencyDispatch* services) {
    group::contains<group::first>(s, 0x10192740, 0x3cc, services);
}
inline void second_group(State& s, SemanticDependencyDispatch* services) {
    group::contains<group::second>(s, 0x10192860, 0x3e4, services);
}
} // namespace cm::aot::key_nation
