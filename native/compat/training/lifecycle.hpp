#pragma once
#include "call.hpp"
#include "allocator_adapter.hpp"
#include "object_storage.hpp"
#include "compat/runtime/required_file.hpp"

namespace cm::aot::training {
inline void construct(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cfe50, services);
    auto& c = call.cpu;
    call.save<26>();
    c.set(27, c.r(4));
    c.set(29, c.toc(slot::literals));
    c.set(30, c.toc(slot::even_name));
    c.set(6, Manager::schedule_size);
    c.set(31, c.toc(slot::odd_name));
    c.set(7, rules::schedule_count);
    c.set(4, c.toc(slot::construct_schedule));
    c.set(5, c.toc(slot::destroy_schedule));
    call.push(0x350);

    const auto self = [&] { return c.u32(c.sp() + 0x368); };
    c.put32(c.sp() + 0x368, c.r(3));
    const auto reload = [&] { c.set(3, self()); };
    reload();
    detail::storage<0x10773320>(call, 0x103cfe8c);
    while (!compat::required_file<26>(call, 0x103cff38)) s.step(0x103cfe8c);
    reload();
    c.set(0, 0);
    c.compare_logical(0, c.r(27), 0);
    c.put32(c.r(3) + Manager::positions, 0);
    reload();
    c.put32(c.r(3) + Manager::used, 0);
    reload();
    c.put32(c.r(3) + Manager::capacity, 0);
    if (!(c.cr(0) & 2)) {
        reload();
        c.set(4, c.r(27));
        call.manager(0x103d0090, 0x103cffb0);
        c.set(0, Word(std::int8_t(c.r(3))));
        call.record(c.r(0));
        if (c.r(0)) return call.finish<26>(0x350, self());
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
    call.finish<26>(0x350, self());
}

inline void destroy(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d0000, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(4));
    call.spill(30);
    c.set(30, c.r(3));
    call.record(c.r(30));
    call.push(0x40);
    if (!(c.cr(0) & 2)) {
        const auto release = [&](Word offset, Word back) {
            c.set(3, c.u32(c.r(30) + offset));
            c.compare_logical(0, c.r(3), 0);
            if (!c.r(3)) return;
            call.service<0x10775170, try_modern_allocator, allocator_entries>(
                back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume,
                s.allocator_observer);
            c.set(0, 0);
            c.put32(c.r(30) + offset, 0);
        };
        release(Manager::assignments, 0x103d0030);
        release(Manager::positions, 0x103d0048);
        c.set(4, c.toc(slot::destroy_schedule));
        c.set({{3, c.r(30)}, {5, Manager::schedule_size}, {6, rules::schedule_count}});
        detail::storage<0x10773420>(call, 0x103d0064);
        const auto deletion = std::int16_t(c.r(31));
        c.set(0, Word(deletion));
        call.record(c.r(0));
        if (deletion > 0) {
            c.set(3, c.r(30));
            detail::storage<0x107735a0>(call, 0x103d0074);
        }
    }
    call.restore<30>(0x40, c.r(30));
}

} // namespace cm::aot::training
