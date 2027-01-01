#pragma once
#include "compat/runtime/native_call.hpp"
#include "cpp_object_storage_adapter.hpp"

namespace cm::aot::award_base {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;
using Call = compat::NativeCall;

// Common prefix of monthly, yearly and team awards. The competition
// index alone has a sentinel. In particular index zero is a real entry.
inline void construct(State& s, Port* port) {
    Call f(s, 0x10435ba0, port);
    auto& c = f.cpu;
    const Word object = c.r(3), competition = c.r(9);
    c.set(11, c.u8(c.sp() + 0x3b));
    c.set(0, c.r(6) * 104);
    c.set(10, c.toc(-0x6208));
    c.compare(0, Int(competition), -1);
    c.set(6, c.toc(-0x753c));
    c.put32(object, c.r(10));
    c.set(6, c.u32(c.r(6)));
    c.set(0, c.r(6) + c.r(0));
    c.put32(object + 8, c.r(0));
    if (competition != Word(-1)) {
        c.set(6, c.toc(-0x7bbc));
        c.set(0, competition * 108);
        c.set(6, c.u32(c.r(6)));
        c.set(0, c.r(6) + c.r(0));
    } else c.set(0, 0);
    c.put32(object + 12, c.r(0));
    c.put32(object + 16, c.r(4));
    c.put32(object + 20, c.r(5));
    c.put16(object + 24, c.r(7));
    c.put16(object + 26, c.r(8));
    c.put8(object + 28, c.r(11));
    c.finish();
}

inline void destroy(State& s, Port* port) {
    Call f(s, 0x10435c00, port);
    auto& c = f.cpu;
    f.save<32>();
    f.spill(31);
    c.set(31, c.r(3));
    f.record(c.r(31));
    f.push(0x40);
    if (c.r(31)) {
        c.set(5, c.toc(-0x6208));
        c.set(0, Word(std::int16_t(c.r(4))));
        f.record(c.r(0));
        c.put32(c.r(31), c.r(5));
        if (Int(c.r(0)) > 0)
            f.service<0x107735a0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                0x10435c2c, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    f.restore<31>(0x40, c.r(31));
}

// The base implementations return with every argument intact.
inline void save(State& s, Port* port) { Call(s, 0x10436050, port).cpu.finish(); }
inline void update(State& s, Port* port) { Call(s, 0x10436060, port).cpu.finish(); }
inline void describe(State& s, Port* port) { Call(s, 0x10436070, port).cpu.finish(); }
} // namespace cm::aot::award_base
