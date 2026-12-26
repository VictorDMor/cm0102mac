#pragma once
#include "compat/runtime/native_call.hpp"
#include "localization_format_adapter.hpp"

namespace cm::aot::compat {
// The native lookup consumes a length-prefixed name. Each attempt starts
// with two fresh local copies and interleaves until the first strand ends.
// In particular the terminator and the loop test are not length checks.
template <unsigned Partner, unsigned Found = 28> bool required_file(NativeCall& call, std::uint32_t back) {
    using Word = std::uint32_t;
    auto& c = call.cpu;
    const auto local = c.sp(), name = local + 0xa4;
    c.set(10, c.u32(c.r(31)));
    c.set(11, name + 1);
    c.set(9, c.u32(c.r(31) + 4));
    c.set(12, local + 0x49);
    c.set(8, c.u32(c.r(31) + 8));
    c.set(Partner, local + 0x39);
    c.set(7, c.u32(c.r(31) + 12));
    c.set(Found, 0);
    c.set(6, c.u8(c.r(31) + 16));
    constexpr unsigned second[]{5, 4, 3, 0};
    for (unsigned i = 0; i < 4; ++i) c.set(second[i], c.u32(c.r(30) + 4 * i));
    for (unsigned i = 0; i < 4; ++i) c.put32(local + 0x48 + 4 * i, c.r(10 - i));
    c.put8(local + 0x58, c.r(6));
    for (unsigned i = 0; i < 4; ++i) c.put32(local + 0x38 + 4 * i, c.r(second[i]));

    for (Word i = 0;; ++i) {
        const auto value = c.i8(c.r(12));
        c.set(0, Word(value));
        call.record(c.r(0));
        if (!value) break;
        if ((i & 0xffff) == 0xffff) [[unlikely]] {
            c.s.charge(0xffff);
            c.s.step(back - 0x4c);
        }
        c.set(3, c.u8(c.r(12)));
        c.set(12, c.r(12) + 1);
        c.set(0, c.u8(c.r(Partner)));
        c.set(Partner, c.r(Partner) + 1);
        c.put8(c.r(11), c.r(3));
        c.put8(c.r(11) + 1, c.r(0));
        c.set(11, c.r(11) + 2);
    }
    c.set(7, c.u8(local + 0x48));
    c.set(5, name);
    c.set(0, c.u8(local + 0x38));
    c.set({{6, local + 0x5c}, {3, 0}, {4, 0}, {0, c.r(7) + c.r(0)}});
    c.put8(name, c.r(0));
    call.external(0x1077fee0, back);
    c.set(2, c.u32(c.sp() + 0x14));
    c.set(0, Word(std::int16_t(c.r(3))));
    call.record(c.r(0));
    // A failed lookup leaves the live flag alone. A returning
    // dialog handler can update it before the final retry test.
    if (!c.r(0)) c.set(Found, 1);
    c.compare(0, std::int32_t(c.r(Found)), 0);
    if (!c.r(Found)) {
        c.set({{4, c.r(29)}, {3, c.sp() + 0x26c}});
        call.owned<try_modern_localization_format>(0x10727890, back + 0x24);
        c.set({{3, c.sp() + 0x1a4}, {4, c.r(29) + 0xa}});
        call.owned<try_modern_localization_format>(0x10727890, back + 0x30);
        c.set({{3, c.sp() + 0x26c}, {4, c.sp() + 0x1a4}, {5, 1}});
        call.external(0x10769b60, back + 0x40);
    }
    c.compare(0, std::int32_t(c.r(Found)), 0);
    return c.r(Found) != 0;
}
} // namespace cm::aot::compat
