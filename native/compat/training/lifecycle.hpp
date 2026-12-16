#pragma once
#include "call.hpp"
#include "allocator_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "localization_format_adapter.hpp"

namespace cm::aot::training {
namespace detail {

template <Word Target> void storage(Call& call, Word back) {
    auto& s = call.cpu.s;
    call.service<Target, try_modern_cpp_object_storage, cpp_object_storage_entries>(
        back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original, s.cpp_object_storage_original_resume,
        s.cpp_object_storage_observer);
}

// The native lookup consumes a length-prefixed name. Each attempt starts
// with two fresh local copies and interleaves until the first strand ends.
// In particular the terminator and the loop test are not length checks.
inline bool lookup(Call& call) {
    auto& c = call.cpu;
    const auto local = c.sp(), name = local + 0xa4;
    c.set(10, c.u32(c.r(31)));
    c.set(11, name + 1);
    c.set(9, c.u32(c.r(31) + 4));
    c.set(12, local + 0x49);
    c.set(8, c.u32(c.r(31) + 8));
    c.set(26, local + 0x39);
    c.set(7, c.u32(c.r(31) + 12));
    c.set(28, 0);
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
            c.s.step(0x103cfeec);
        }
        c.set(3, c.u8(c.r(12)));
        c.set(12, c.r(12) + 1);
        c.set(0, c.u8(c.r(26)));
        c.set(26, c.r(26) + 1);
        c.put8(c.r(11), c.r(3));
        c.put8(c.r(11) + 1, c.r(0));
        c.set(11, c.r(11) + 2);
    }
    c.set(7, c.u8(local + 0x48));
    c.set(5, name);
    c.set(0, c.u8(local + 0x38));
    c.set({{6, local + 0x5c}, {3, 0}, {4, 0}, {0, c.r(7) + c.r(0)}});
    c.put8(name, c.r(0));
    call.external(0x1077fee0, 0x103cff38);
    c.set(2, c.u32(local + 0x14));
    c.set(0, Word(std::int16_t(c.r(3))));
    call.record(c.r(0));
    const bool found = !c.r(0);
    c.set(28, found);
    c.compare(0, found, 0);
    if (!found) {
        const auto title = local + 0x26c, message = local + 0x1a4;
        c.set({{4, c.r(29)}, {3, title}});
        call.owned<try_modern_localization_format>(0x10727890, 0x103cff5c);
        c.set({{3, message}, {4, c.r(29) + 0xa}});
        call.owned<try_modern_localization_format>(0x10727890, 0x103cff68);
        c.set({{3, title}, {4, message}, {5, 1}});
        call.owned<try_modern_graph_carbon>(0x10769b60, 0x103cff78);
        c.compare(0, 0, 0);
    }
    return found;
}
} // namespace detail

inline void construct(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cfe50, services);
    auto& c = call.cpu;
    const auto stream = c.r(4);
    call.save<26>();
    c.set(27, stream);
    c.set(29, c.toc(slot::literals));
    c.set(30, c.toc(slot::even_name));
    c.set(6, Manager::schedule_size);
    c.set(31, c.toc(slot::odd_name));
    c.set(7, rules::schedule_count);
    c.set(4, c.toc(slot::construct_schedule));
    c.set(5, c.toc(slot::destroy_schedule));
    call.push(0x350);

    const auto self = c.sp() + 0x368;
    c.put32(self, c.r(3));
    const auto reload = [&] { c.set(3, c.u32(self)); };
    reload();
    detail::storage<0x10773320>(call, 0x103cfe8c);
    while (!detail::lookup(call)) s.step(0x103cfe8c);
    reload();
    c.set(0, 0);
    c.compare_logical(0, stream, 0);
    c.put32(c.r(3) + Manager::positions, 0);
    reload();
    c.put32(c.r(3) + Manager::used, 0);
    reload();
    c.put32(c.r(3) + Manager::capacity, 0);
    if (stream) {
        reload();
        c.set(4, stream);
        call.manager(0x103d0090, 0x103cffb0);
        c.set(0, Word(std::int8_t(c.r(3))));
        call.record(c.r(0));
        if (c.r(0)) return call.finish<26>(0x350, c.u32(self));
    }
    reload();
    call.manager(0x103d4660, 0x103cffc8);
    reload();
    call.manager(0x103d47a0, 0x103cffd0);
    reload();
    call.manager(0x103d4820, 0x103cffd8);
    reload();
    c.set(0, 0);
    c.put16(c.r(3) + Manager::week, 0);
    call.finish<26>(0x350, c.u32(self));
}

inline void destroy(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d0000, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const auto deletion = std::int16_t(c.r(4));
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(4));
    call.spill(30);
    c.set(30, training.address);
    call.record(training.address);
    call.push(0x40);
    if (training.address) {
        const auto release = [&](Word offset, Word back) {
            const auto cell = training.address + offset;
            c.set(3, c.u32(cell));
            c.compare_logical(0, c.r(3), 0);
            if (!c.r(3)) return;
            call.service<0x10775170, try_modern_allocator, allocator_entries>(
                back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume,
                s.allocator_observer);
            c.set(0, 0);
            c.put32(cell, 0);
        };
        release(Manager::assignments, 0x103d0030);
        release(Manager::positions, 0x103d0048);
        c.set(4, c.toc(slot::destroy_schedule));
        c.set({{3, training.address}, {5, Manager::schedule_size}, {6, rules::schedule_count}});
        detail::storage<0x10773420>(call, 0x103d0064);
        c.set(0, Word(deletion));
        call.record(c.r(0));
        if (deletion > 0) {
            c.set(3, training.address);
            detail::storage<0x107735a0>(call, 0x103d0074);
        }
    }
    call.restore<30>(0x40, training.address);
}

} // namespace cm::aot::training
