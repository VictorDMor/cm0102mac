#pragma once
#include "compat/runtime/native_call.hpp"
#include "allocator_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"

namespace cm::aot::transfer_rule_base {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;

// The manager keeps one such object per transfer region. Its dates
// are twelve-byte pairs of opening and closing specifications.
struct Rules {
    Word base;
    Word windows() const { return base + 4; }
    Word count() const { return base + 8; }
    Word region() const { return base + 9; }
    Word nation() const { return base + 12; }
    Word continent() const { return base + 16; }
    Word scope() const { return base + 20; }
    Word squadLimit() const { return base + 21; }
    Word secondLimit() const { return base + 22; }
    Word flags() const { return base + 23; }
};

struct Call : compat::NativeCall {
    using NativeCall::NativeCall;
    guest::Cpu& c = cpu;
    Word keep(unsigned number, Word value) {
        c.set(number, value);
        return value;
    }
    Word load(unsigned number, int slot) { return keep(number, c.toc(slot)); }
    bool present(Word pointer) {
        c.compare_logical(0, pointer, 0);
        return pointer != 0;
    }
    bool flag(Word result) {
        const Word value = keep(0, std::int8_t(result));
        record(value);
        return value != 0;
    }
};

inline void construct(State& s, Port* port) {
    Call f(s, 0x105c4120, port);
    auto& c = f.c;
    const Rules rules{c.r(3)};
    const Word region = c.r(4), nation = c.r(5), continent = c.r(6);
    const Word table = f.load(0, -0x5eb4);
    c.compare(0, Int(nation), -1);
    c.put32(rules.base, table);
    c.put8(rules.region(), region);
    if (Int(nation) >= 0) {
        const Word cell = f.load(6, -0x7b98);
        const Word offset = f.keep(4, nation * 296);
        c.set(0, 1);
        const Word countries = f.keep(5, c.u32(cell));
        c.put32(rules.nation(), f.keep(4, countries + offset));
        // The country overrides a supplied continent. Read back the
        // pointer from the object before following its continent link.
        const Word country = f.keep(4, c.u32(rules.nation()));
        c.put32(rules.continent(), f.keep(4, c.u32(country + 116)));
        c.put8(rules.scope(), 1);
    } else {
        c.set(0, 0);
        c.compare(0, Int(continent), -1);
        c.put32(rules.nation(), 0);
        if (Int(continent) >= 0) {
            const Word cell = f.load(5, -0x7520);
            const Word offset = f.keep(4, continent * 200);
            c.set(0, 2);
            const Word continents = f.keep(5, c.u32(cell));
            c.put32(rules.continent(), f.keep(4, continents + offset));
            c.put8(rules.scope(), 2);
        } else {
            c.put32(rules.continent(), 0);
            c.put8(rules.scope(), f.keep(0, 4));
        }
    }
    c.set({{5, 0}, {4, 50}});
    c.put32(rules.windows(), 0);
    c.set(0, 30);
    c.put8(rules.flags(), 0);
    c.put8(rules.squadLimit(), 50);
    c.put8(rules.secondLimit(), 30);
    c.finish();
}

inline void destroy(State& s, Port* port) {
    Call f(s, 0x105c41c0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word mode = f.keep(31, c.r(4));
    f.spill(30);
    const Rules rules{f.keep(30, c.r(3))};
    f.record(rules.base);
    f.push(0x40);
    if (rules.base) {
        c.put32(rules.base, f.load(0, -0x5eb4));
        const Word dates = f.keep(3, c.u32(rules.windows()));
        if (f.present(dates))
            f.service<0x10775170, try_modern_allocator, allocator_entries>(
                0x105c41f8, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
        const Word deleting = f.keep(0, std::int16_t(mode));
        f.record(deleting);
        if (Int(deleting) > 0) {
            c.set(3, rules.base);
            f.service<0x107735a0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                0x105c4208, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        }
    }
    f.restore<30>(0x40, rules.base);
}
} // namespace cm::aot::transfer_rule_base
