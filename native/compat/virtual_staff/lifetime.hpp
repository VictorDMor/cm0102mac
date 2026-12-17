#pragma once
#include "call.hpp"
#include "compat/runtime/required_file.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "engine/virtual_staff/pool.hpp"

namespace cm::aot::virtual_staff {
inline void construct(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x1042fe10, services);
    auto& c = call.cpu;
    call.save<27>();
    c.set(29, c.toc(slot::texts));
    c.set(30, c.toc(slot::even_name));
    c.set(31, c.toc(slot::odd_name));
    call.push(0x350);
    const auto self = [&] { return c.u32(c.sp() + 0x368); };
    c.put32(c.sp() + 0x368, c.r(3));
    c.set(3, self() + Manager::matches);
    call.lifetime(0x10738c00, 0x1042fe3c);
    while (!compat::required_file<27>(call, 0x1042fee8)) s.step(0x1042fe3c);

    // The caller-owned pointer can change between consecutive stores.
    c.set(3, self());
    c.set({{0, 4}, {9, 8}, {8, 6}});
    c.put8(c.r(3), rules::defaults[0]);
    c.set({{7, 12}, {6, 2}, {4, 0}});
    for (Word i = 1; i < rules::defaults.size(); ++i) {
        c.set(3, self());
        if (i == 1) c.set(5, Manager::matches - Manager::reservations);
        c.put8(c.r(3) + i, rules::defaults[i]);
    }
    c.set(3, self() + Manager::reservations);
    call.clear(0x10430018);
    call.finish<27>(0x350, self());
}

inline void destroy(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10430030, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(4));
    call.spill(30);
    c.set(30, c.r(3));
    call.record(c.r(30));
    call.push(0x40);
    if (!(c.cr(0) & 2)) {
        c.set({{3, c.r(30) + Manager::matches}, {4, Word(-1)}});
        call.lifetime(0x10738c20, 0x1043005c);
        call.half(31);
        if (std::int16_t(c.r(31)) > 0) {
            c.set(3, c.r(30));
            call.service<0x107735a0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                0x1043006c, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        }
    }
    call.restore<30>(0x40, c.r(30));
}
} // namespace cm::aot::virtual_staff
