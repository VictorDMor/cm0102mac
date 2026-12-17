#pragma once
#include "storage.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "utility_object_adapter.hpp"
namespace cm::aot::ruling_body {
namespace lifetime {
template <Word Entry> inline void object(Call& call, Word back) {
    auto& s = call.cpu.s;
    call.service<Entry, try_modern_cpp_object_storage, cpp_object_storage_entries>(
        back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original, s.cpp_object_storage_original_resume,
        s.cpp_object_storage_observer);
}
inline void list(Call& call, Word target, Word back) {
    const auto& d = utility_object_diagnostics(static_cast<const State&>(call.cpu.s));
    call.member<try_modern_utility_object>(target, back, d.original_body == target, d.observer);
}
} // namespace lifetime
inline void construct(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bb3e0, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const Word archive = c.r(4);
    call.save<27>();
    c.set(30, c.toc(slot::message));
    c.set(28, book.address);
    c.set(31, c.toc(slot::text));
    c.set(29, archive);
    call.save_link();
    c.set(0, c.toc(slot::table));
    call.allocate_frame(0x80);
    c.put32(book.address, c.r(0));
    c.set(3, 16);
    lifetime::object<0x10773520>(call, 0x105bb410);
    const Word list = c.r(3);
    c.set(27, list);
    call.record(list);
    if (list) lifetime::list(call, 0x10738c00, 0x105bb41c);
    c.put32(book.reports(), list);
    c.set(0, 0);
    const bool load = call.present(archive);
    c.put32(book.rows(), 0);
    c.put32(book.capacity(), 0);
    c.put32(book.count(), 0);
    if (load) {
        c.set({{3, book.address}, {4, archive}});
        call.book(0x105bb540, 0x105bb444);
        if (!call.byte(c.r(3))) {
            call.alert(c.r(31), c.r(30), {0x36, 0x40, 0x38, 0x105bb464});
            call.stop_game();
        }
    }
    call.finish<27>(0x80, book.address);
}

inline void release(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bb4c0, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const auto ownership = std::int16_t(c.r(4));
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(4));
    call.spill(30);
    c.set(30, book.address);
    call.record(book.address);
    call.push(0x40);
    if (book.address) {
        c.set(0, c.toc(slot::table));
        c.put32(book.address, c.r(0));
        c.set(3, c.u32(book.reports()));
        if (call.present(c.r(3))) {
            c.set(4, 1);
            lifetime::list(call, 0x10738c20, 0x105bb4fc);
        }
        c.set(3, c.u32(book.rows()));
        if (call.present(c.r(3))) storage<0x10775170>(call, 0x105bb50c);
        c.set(0, Word(ownership));
        call.record(c.r(0));
        if (ownership > 0) {
            c.set(3, book.address);
            lifetime::object<0x107735a0>(call, 0x105bb51c);
        }
    }
    call.restore<30>(0x40, book.address);
}
} // namespace cm::aot::ruling_body
