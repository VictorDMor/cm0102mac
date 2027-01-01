#pragma once
#include "month_ratings_adapter.hpp"
#include "compat/runtime/source_alert.hpp"
#include "allocator_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"

namespace cm::aot::month_ratings {
using Word = std::uint32_t;
using Int = std::int32_t;
using Cpu = guest::Cpu;
using Port = SemanticDependencyDispatch;

// The month and year follow the live array's pointer, count and capacity.
// The archive writes these separately, skipping the byte at offset 13.
struct History {
    Cpu& c;
    Word base;
    static constexpr Word stride = 12;
    Word rows() const { return c.u32(base); }
    Word count() const { return c.u32(base + 4); }
    Word capacity() const { return c.u32(base + 8); }
    void rows(Word address) { c.put32(base, address); }
    void count(Word n) { c.put32(base + 4, n); }
    void capacity(Word n) { c.put32(base + 8, n); }
    Word next() const {
        const auto index = count();
        return rows() + index * stride;
    }
};

struct Call : compat::NativeCall {
    using NativeCall::NativeCall;
    Cpu& c = cpu;
    History history{c, c.r(3)};
    template<Word entry> Word heap(Word back) {
        auto& s = c.s;
        service<entry, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
        return c.r(3);
    }
    bool releaseRows(Word back) {
        const auto rows = history.rows();
        c.set(3, rows);
        c.compare_logical(0, rows, 0);
        if (rows) heap<0x10775170>(back);
        return rows != 0;
    }
};

inline void construct(State& s, Port* port) {
    Call f(s, 0x10443850, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const auto stream = c.r(4);
    c.compare_logical(0, stream, 0);
    c.set(31, f.history.base);
    f.save_link();
    c.set(0, Word(-1));
    f.allocate_frame(0x40);
    c.put8(f.history.base + 12, 0xff);
    c.set(0, 0);
    c.put16(f.history.base + 14, 0);
    f.history.rows(0);
    f.history.count(0);
    f.history.capacity(0);
    if (stream) f.owned<try_modern_month_ratings>(0x10443910, 0x1044388c);
    f.restore<31>(0x40, f.history.base);
}

inline void destroy(State& s, Port* port) {
    Call f(s, 0x104438b0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const auto deletion = std::int16_t(c.r(4));
    c.set(31, c.r(4));
    f.spill(30);
    c.set(30, f.history.base);
    f.record(f.history.base);
    f.push(0x40);
    if (f.history.base) {
        f.releaseRows(0x104438e0);
        c.set(0, Word(deletion));
        f.record(Word(deletion));
        if (deletion > 0) {
            c.set(3, f.history.base);
            f.service<0x107735a0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                0x104438f0, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        }
    }
    f.restore<30>(0x40, f.history.base);
}

inline void startMonth(State& s, Port* port) {
    Call f(s, 0x10443f00, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    c.set(31, c.r(5));
    f.spill(30);
    c.set(30, c.r(4));
    f.spill(29);
    c.set(29, f.history.base);
    f.push(0x50);
    if (f.releaseRows(0x10443f34)) f.history.rows(0);
    c.set(0, 0);
    f.history.capacity(0);
    f.history.count(0);
    c.put8(f.history.base + 12, c.r(30));
    c.put16(f.history.base + 14, c.r(31));
    f.restore<29>(0x50);
}
} // namespace cm::aot::month_ratings
