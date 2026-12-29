#pragma once
#include "file_llist_adapter.hpp"
#include "compat/runtime/native_call.hpp"

namespace cm::aot::file_llist {
using Word = std::uint32_t;
using guest::Cpu;
using compat::NativeCall;

struct HistoryFile {
    Word address;
    Word path(Cpu& c) const { return c.u32(address); }
    Word width(Cpu& c) const { return c.u32(address + 4); }
};
constexpr Word absent = ~Word{};

inline void construct(State& s, SemanticDependencyDispatch* port) {
    NativeCall call(s, 0x10748bb0, port);
    auto& c = call.cpu;
    const Word file = c.r(3), path = c.r(4), width = c.r(5);
    call.save<32>();
    call.spill(31);
    const auto source = c.toc(-0x3e2c);
    call.spill(30);
    const auto message = c.toc(-0x7ba8);
    call.spill(29);
    call.spill(28);
    c.set({{28, file}, {29, width}, {30, message}, {31, source}, {3, path}});
    call.push(0x70);
    call.external(0x107395f0, 0x10748be4);
    c.put32(file, c.r(3));
    const Word copy = c.u32(file);
    c.compare_logical(0, copy, 0);
    if (!copy) {
        const Word name = c.sp() + 0x40, extension = c.sp() + 0x38;
        c.set({{3, source}, {4, 0}, {5, 0}, {6, name}, {7, extension}});
        call.external(0x10739890, 0x10748c0c);
        call.external(0x10768810, 0x10748c10);
        c.set({{3, message}, {4, source + 15}, {5, c.r(3)}, {6, name}, {7, extension}, {8, 44}});
        call.external(0x1077b720, 0x10748c2c);
        c.set({{3, source + 28}, {4, message}, {5, 0}});
        call.external(0x10769b60, 0x10748c3c);
        c.set({{3, absent}, {4, c.toc(-0x7bac)}});
        c.put8(c.r(4), 0);
        call.external(0x1076f7d0, 0x10748c50);
    }
    c.put32(file + 4, width);
    call.restore<28>(0x70, file);
}

inline void destroy(State& s, SemanticDependencyDispatch* port) {
    NativeCall call(s, 0x10748c80, port);
    auto& c = call.cpu;
    const Word file = c.r(3), flags = c.r(4);
    call.save<32>();
    call.spill(31);
    call.spill(30);
    c.set({{30, file}, {31, flags}});
    call.record(file);
    call.push(0x40);
    if (file) {
        c.set(3, c.u32(file));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) call.external(0x10775170, 0x10748cb0);
        const auto dispose = std::int16_t(flags);
        call.record(Word(dispose));
        if (dispose > 0) {
            c.set(3, file);
            call.external(0x107735a0, 0x10748cc0);
        }
    }
    call.restore<30>(0x40, file);
}

// The head remains available to reuse its old storage on the next write.
inline void resetTail(State& s, SemanticDependencyDispatch*) {
    Cpu c(s);
    c.put32(c.r(5), absent);
    c.finish();
}
} // namespace cm::aot::file_llist
