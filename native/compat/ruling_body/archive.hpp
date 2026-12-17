#pragma once
#include "storage.hpp"
#include "date_adapter.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::ruling_body {
namespace archive {
inline void member(Call& call, Word target, Word back) {
    const auto& d = zipdir_diagnostics(static_cast<const State&>(call.cpu.s));
    call.member<try_modern_zipdir>(target, back, d.resume == target, d.observer);
}
inline bool read(Call& call, Word back) {
    member(call, 0x10747a80, back);
    return call.equal(call.cpu.r(3), 1);
}

inline void load_error(Call& call, compat::AlertSite site) {
    auto& c = call.cpu;
    call.alert(c.r(31), c.r(30), site);
    c.set({{0, 0}, {3, 0}});
    c.put8(c.r(29), 0);
    call.finish<23>(0x1b0, 0);
}

inline void save_error(Call& call, compat::AlertSite site) {
    auto& c = call.cpu;
    call.alert(c.r(30), c.r(29), site);
    c.set(0, 0);
    c.put8(c.r(31), 0);
    // Save returns the dialog result. Only the loader normalizes failure.
    call.finish<27>(0x100, c.r(3));
}

// The save contains both IDs and old pointers. Rebuild only the four
// pointer fields, with the original 32-bit wrapping address arithmetic.
inline void relink(guest::Cpu& c, Report item) {
    c.set(0, c.u32(item.competition_id()));
    c.set(4, item.address);
    c.set(6, c.u32(item.venue_id()));
    c.set(5, Report::bytes);
    c.set(3, c.u32(item.home_id()));
    c.set(8, c.r(0) * 0x6c);
    c.set(0, c.u32(item.away_id()));
    c.set(9, c.u32(c.r(28)));
    c.set(6, c.r(6) * 0x50);
    c.set(7, c.u32(c.r(27)));
    c.set(8, c.r(9) + c.r(8));
    c.set(9, c.u32(c.r(26)));
    c.put32(item.competition(), c.r(8));
    c.set({{3, c.r(3) * 0x248}, {6, c.r(7) + c.r(6)}});
    c.put32(item.venue(), c.r(6));
    c.set({{0, c.r(0) * 0x248}, {3, c.r(9) + c.r(3)}});
    c.put32(item.home(), c.r(3));
    c.set(0, c.r(9) + c.r(0));
    c.put32(item.away(), c.r(0));
}
inline void national_rules(Call& call, Book book, Word file, Word offset, Word back) {
    auto& c = call.cpu;
    c.set({{3, book.address}, {4, file}});
    c.set(12, c.u32(book.address));
    c.set(12, c.u32(c.r(12) + offset));
    call.method(back);
}
} // namespace archive

inline void read_book(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bb540, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const Word file = c.r(4);
    call.save<23>();
    c.set({{24, file}, {23, book.address}});
    c.set(26, c.toc(slot::clubs));
    c.set(3, book.count());
    c.set(27, c.toc(slot::venues));
    c.set(4, 4);
    c.set(28, c.toc(slot::competitions));
    c.set(5, 1);
    c.set(29, c.toc(slot::running));
    c.set(30, c.toc(slot::message));
    c.set(31, c.toc(slot::text));
    call.push(0x1b0);
    c.set(6, c.u32(file));
    if (!archive::read(call, 0x105bb584)) return archive::load_error(call, {0x5f, 0xe4, 0x5c, 0x105bb5a4});
    c.set(0, c.u32(book.count()));
    if (!call.equal(c.r(0), 0)) {
        c.put32(book.capacity(), c.r(0));
        c.set(0, c.u32(book.capacity()));
        c.set(3, c.r(0) * Booking::bytes);
        storage<0x10775130>(call, 0x105bb600);
        c.put32(book.rows(), c.r(3));
        c.set(3, c.u32(book.rows()));
        if (!call.present(c.r(3))) return archive::load_error(call, {0x6c, 0xc4, 0x54, 0x105bb628});
        c.set(5, c.u32(book.count()));
        c.set(4, Booking::bytes);
        c.set(6, c.u32(file));
        archive::member(call, 0x10747a80, 0x105bb678);
        c.set(0, c.u32(book.count()));
        if (!call.equal(c.r(0), c.r(3))) return archive::load_error(call, {0x74, 0xa4, 0x4c, 0x105bb69c});
    }

    const Report item{c.sp() + 0x104};
    c.set(3, item.address + 4);
    call.owned<try_modern_date>(0x10715880, 0x105bb6e4);
    c.set(3, item.address + 0x18);
    call.owned<try_modern_date>(0x10715880, 0x105bb6ec);
    const auto count = c.sp() + 0x38;
    c.set(6, c.u32(file));
    c.set({{3, count}, {4, 2}, {5, 1}});
    if (!archive::read(call, 0x105bb700)) return archive::load_error(call, {0x7e, 0x84, 0x44, 0x105bb720});
    c.set(0, Word(c.i16(count)));
    if (!call.equal(c.r(0), 0)) {
        c.set(25, 0);
        for (;;) {
            const auto size = c.i16(count);
            c.set(0, Word(size));
            const auto done = std::int16_t(c.r(25));
            c.set(3, Word(done));
            c.compare(0, done, size);
            if (done >= size) break;
            s.step(0x105bb778);
            c.set(6, c.u32(file));
            c.set({{3, item.address}, {4, Report::bytes}, {5, 1}});
            if (!archive::read(call, 0x105bb78c)) return archive::load_error(call, {0x8b, 0x64, 0x3c, 0x105bb7ac});
            archive::relink(c, item);
            c.set(3, c.u32(book.reports()));
            call.list(0x10738d10, 0x105bb848);
            c.set(25, c.r(25) + 1);
        }
    }
    archive::national_rules(call, book, file, 0x20, 0x105bb870);
    const bool ok = call.byte(c.r(3));
    call.finish<23>(0x1b0, ok);
}

inline void write_book(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bb8a0, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const Word file = c.r(4);
    call.save<27>();
    c.set({{28, file}, {27, book.address}});
    c.set(31, c.toc(slot::running));
    c.set(3, book.count());
    c.set(29, c.toc(slot::message));
    c.set(4, 4);
    c.set(30, c.toc(slot::text));
    c.set(5, 1);
    call.push(0x100);
    c.set(6, c.u32(file));
    archive::member(call, 0x10747cc0, 0x105bb8d8);
    if (!call.equal(c.r(3), 1)) return archive::save_error(call, {0xae, 0xbc, 0x54, 0x105bb8f8});
    c.set(5, c.u32(book.count()));
    if (!call.equal(c.r(5), 0)) {
        c.set(3, c.u32(book.rows()));
        c.set(4, Booking::bytes);
        c.set(6, c.u32(file));
        archive::member(call, 0x10747cc0, 0x105bb950);
        c.set(0, c.u32(book.count()));
        if (!call.equal(c.r(0), c.r(3))) return archive::save_error(call, {0xb8, 0x9c, 0x4c, 0x105bb974});
    }
    const auto count = c.sp() + 0x38;
    c.set(0, 0);
    c.put16(count, 0);
    c.set(3, c.u32(book.reports()));
    if (call.present(c.r(3))) {
        c.set(0, Word(c.i16(record_list::List{c.r(3)}.size_field())));
        c.put16(count, c.r(0));
    }
    c.set(6, c.u32(file));
    c.set({{3, count}, {4, 2}, {5, 1}});
    archive::member(call, 0x10747cc0, 0x105bb9e0);
    if (!call.equal(c.r(3), 1)) return archive::save_error(call, {0xc7, 0x7c, 0x44, 0x105bba00});
    c.set(0, Word(c.i16(count)));
    if (!call.equal(c.r(0), 0)) {
        // The count selects traversal. The list cursor, not that count,
        // controls how many reports are serialized.
        c.set(3, c.u32(book.reports()));
        const record_list::List list{c.r(3)};
        c.set(0, c.u32(list.first()));
        c.put32(list.current(), c.r(0));
        for (;;) {
            s.step(0x105bbac8);
            c.set(3, c.u32(book.reports()));
            call.list(0x10738e00, 0x105bbad0);
            if (!call.present(c.r(3))) break;
            c.set(6, c.u32(file));
            c.set({{4, Report::bytes}, {5, 1}});
            archive::member(call, 0x10747cc0, 0x105bba6c);
            if (!call.equal(c.r(3), 1)) return archive::save_error(call, {0xd5, 0x5c, 0x3c, 0x105bba8c});
        }
    }
    archive::national_rules(call, book, file, 0x24, 0x105bbaec);
    call.finish<27>(0x100, c.r(3));
}
} // namespace cm::aot::ruling_body
