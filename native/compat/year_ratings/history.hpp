#pragma once
#include "year_ratings_adapter.hpp"
#include "compat/runtime/source_alert.hpp"
#include "allocator_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"

namespace cm::aot::year_ratings {
using Word = std::uint32_t;
using Int = std::int32_t;
using Cpu = guest::Cpu;
using Port = SemanticDependencyDispatch;

// Only the count and the live 24-byte rows travel in a save. The award
// manager supplies the reset day separately for each of the two tables.
struct History {
    Cpu& c;
    Word base;
    static constexpr Word stride = 24;
    Word rows() const { return c.u32(base); }
    Word count() const { return c.u32(base + 4); }
    Word capacity() const { return c.u32(base + 8); }
    Word day() const { return c.u16(base + 12); }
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
    void warn(compat::AlertSite site) {
        compat::source_alert(*this, c.r(31), c.r(30), site, {0, 0x11, 0x1e});
    }
};

inline void construct(State& s, Port* port) {
    Call f(s, 0x1044e220, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word stream = c.r(5);
    c.compare_logical(0, stream, 0);
    c.set(31, f.history.base);
    f.save_link();
    c.set(0, 0);
    f.allocate_frame(0x40);
    f.history.rows(0);
    f.history.count(0);
    f.history.capacity(0);
    c.put16(f.history.base + 12, c.r(4));
    if (stream) {
        c.set(4, stream);
        f.owned<try_modern_year_ratings>(0x1044e2d0, 0x1044e258);
    }
    f.restore<31>(0x40, f.history.base);
}

inline void destroy(State& s, Port* port) {
    Call f(s, 0x1044e270, port);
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
        f.releaseRows(0x1044e2a0);
        c.set(0, Word(deletion));
        f.record(Word(deletion));
        if (deletion > 0) {
            c.set(3, f.history.base);
            f.service<0x107735a0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                0x1044e2b0, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        }
    }
    f.restore<30>(0x40, f.history.base);
}

inline void advanceDate(State& s, Port* port) {
    Call f(s, 0x1044ec10, port);
    auto& c = f.c;
    f.save<32>();
    f.push(0x40);
    const auto day = f.history.day();
    c.set(5, day);
    const auto today = c.i16(c.r(4));
    c.set(0, Word(today));
    c.compare(0, Int(day), today);
    if (Int(day) == today) f.owned<try_modern_year_ratings>(0x1044ec40, 0x1044ec30);
    f.restore<32>(0x40);
}

inline void clear(State& s, Port* port) {
    Call f(s, 0x1044ec40, port);
    f.save<32>();
    f.spill(31);
    f.c.set(31, f.history.base);
    f.push(0x40);
    if (f.releaseRows(0x1044ec64)) f.history.rows(0);
    f.history.count(0);
    f.history.capacity(0);
    f.restore<31>(0x40);
}
} // namespace cm::aot::year_ratings
