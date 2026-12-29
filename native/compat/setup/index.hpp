#pragma once
#include "allocator_adapter.hpp"
#include "compat/key_nation/calendar.hpp"
#include "compat/runtime/source_alert.hpp"
#include "engine/key_nation/table.hpp"

namespace cm::aot::setup {
using Word = std::uint32_t;
using Port = SemanticDependencyDispatch;
using key_nation::Calendar;

struct Call : compat::NativeCall {
    using NativeCall::NativeCall;
    guest::Cpu& c = cpu;
    Word keep(unsigned reg, Word value) {
        c.set(reg, value);
        return value;
    }
    template <Word Entry> void heap(Word back) {
        auto& s = c.s;
        service<Entry, try_modern_allocator, allocator_entries>(back, s.allocator_original,
                                                                s.allocator_entry_original,
                                                                s.allocator_original_resume, s.allocator_observer);
    }
    void stop() {
        c.set(4, c.toc(-0x7bac));
        c.put8(c.r(4), 0);
    }
};

// A calendar list can contain failed allocations. Only live objects
// contribute to the index. Later calendars can replace an earlier entry.
inline void buildIndex(State& s, Port* port) {
    Call f(s, 0x10354cb0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const auto total = c.toc(-0x7b64);
    c.set(4, 1);
    f.spill(30);
    const auto size = f.keep(5, c.toc(-0x7b60));
    f.spill(29);
    const auto calendars = f.keep(29, c.toc(key_nation::slot::table));
    f.spill(28);
    const auto index = f.keep(28, c.toc(-0x7b5c));
    f.save_link();
    const auto message = f.keep(30, c.toc(-0x7ba8));
    f.allocate_frame(112);
    const auto pool = f.keep(31, c.toc(-0x4e18));
    const Word count = c.u32(total);
    c.put32(size, count);
    c.set(3, 4 * count);
    f.heap<0x10775200>(0x10354cf8);
    c.compare_logical(0, c.r(3), 0);
    c.put32(index, c.r(3));
    if (!c.r(3)) {
        compat::source_alert(f, pool, message, {0x3358, 64, 56, 0x10354d1c}, {13, 23, 36});
        f.stop();
        return f.restore<28>(112, 0);
    }
    c.set(8, 0);
    for (Word i = 0; i < engine::key_nation::count; ++i) {
        const Word row = f.keep(10, calendars + i * Calendar::bytes);
        const Word present = c.u32(row + Calendar::list);
        c.compare_logical(0, present, 0);
        if (!present) continue;
        for (Word k = 0;; ++k) {
            c.set({{9, k}, {5, k * 4}});
            const auto length = c.i32(row + Calendar::competitions);
            c.compare(0, std::int32_t(k), length);
            if (std::int32_t(k) >= length) break;
            const Word list = f.keep(3, c.u32(row + Calendar::list));
            const Word object = f.keep(7, c.u32(list + 4 * k));
            c.compare_logical(0, object, 0);
            if (!object) continue;
            const Word definition = f.keep(3, c.u32(object + 4));
            const Word table = f.keep(4, c.u32(index));
            c.put32(table + 4 * c.u32(definition), object);
        }
    }
    // The original visits pairs of rows and leaves the pair count in r8.
    c.set({{6, Calendar::bytes * engine::key_nation::count},
           {8, engine::key_nation::count / 2},
           {3, c.u32(c.toc(-0x7b54))}});
    f.external(0x10498ef0, 0x10354e34);
    f.restore<28>(112, 1);
}

inline void releaseIndex(State& s, Port* port) {
    Call f(s, 0x10354e60, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word index = f.keep(31, c.toc(-0x7b5c));
    f.push(64);
    const Word table = f.keep(3, c.u32(index));
    c.compare_logical(0, table, 0);
    if (table) {
        f.heap<0x10775170>(0x10354e84);
        c.set(3, c.toc(-0x7b60));
        c.put32(index, 0);
        c.put32(c.r(3), 0);
    }
    f.restore<31>(64);
}
} // namespace cm::aot::setup
