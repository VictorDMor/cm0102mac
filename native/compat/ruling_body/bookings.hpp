#pragma once
#include "storage.hpp"
#include "index.hpp"

namespace cm::aot::ruling_body {
namespace rows {
// A stale discipline index is invalidated in the manager, not clamped.
// Keep the index signed even though the address ultimately wraps at 32 bits.
inline bool valid(Call& call, Book book, rules::RowIndex index) {
    auto& c = call.cpu;
    auto capacity = c.i32(book.capacity());
    c.set(0, Word(capacity));
    c.compare(0, index.value, capacity);
    if (index.value < capacity) c.compare(0, index.value, 0);
    return index.valid(capacity);
}

inline bool make_room(Call& call, Book book) {
    auto& c = call.cpu;
    c.set(0, c.u32(book.count()));
    c.set(3, c.u32(book.capacity()));
    if (!call.equal(c.r(0), c.r(3))) return true;
    c.set(0, c.r(3) + rules::spare_rows);
    c.put32(book.capacity(), c.r(0));
    c.set(3, c.u32(book.rows()));
    const bool allocated = call.present(c.r(3));
    c.set(0, c.u32(book.capacity()));
    if (allocated) {
        c.set(4, c.r(0) * Booking::bytes);
        storage<0x107751b0>(call, 0x105bc3b8);
    } else {
        c.set(3, c.r(0) * Booking::bytes);
        storage<0x10775130>(call, 0x105bc3cc);
    }
    c.put32(book.rows(), c.r(3));
    c.set(0, c.u32(book.rows()));
    if (call.present(c.r(0))) return true;
    // Even a failed realloc replaces the pointer. Leave the enlarged
    // capacity and the null base as the loader and the caller see them.
    call.alert(c.r(31), c.r(30), {0x2b0, 0x48, 0x38, 0x105bc3f4});
    c.set({{0, 0}, {3, 0}});
    c.put8(c.r(29), 0);
    return false;
}

inline rules::RowIndex append(Call& call, Book book, Word person) {
    auto& c = call.cpu;
    c.set(0, c.u32(book.count()));
    c.set(4, 0);
    c.set(3, c.u32(book.rows()));
    c.set({{5, Booking::bytes}, {0, c.r(0) * Booking::bytes}});
    c.set(3, c.r(3) + c.r(0));
    bytes<0x10778300>(call, 0x105bc450);
    // The count, row base and row itself may alias. Re-read each
    // from the book at the corresponding initialization boundary.
    c.set(0, c.u32(book.count()));
    c.set(5, ~Word{});
    c.set(3, c.u32(book.rows()));
    c.set({{4, person}, {0, c.r(0) * Booking::bytes}});
    c.set(3, c.r(3) + c.r(0));
    c.put16(Booking{c.r(3)}.ban(), 0xffff);
    c.set(0, c.u32(book.count()));
    c.set(3, c.u32(book.rows()));
    c.set(0, c.r(0) * Booking::bytes);
    c.put32(c.r(3) + c.r(0), person);
    const auto index = c.u32(book.count());
    c.set({{7, index}, {0, index + 1}, {25, index}});
    c.put32(book.count(), index + 1);
    c.set(3, c.u32(c.r(28)));
    c.set(5, c.u8(book.type()));
    c.set(6, c.u8(book.index()));
    call.discipline(0x100e7080, 0x105bc49c);
    return {std::int32_t(index)};
}

inline void reindex(Call& call, Book book, Booking source, Word result_index) {
    auto& c = call.cpu;
    c.set(3, c.u32(c.r(28)));
    c.set(4, c.u32(source.person()));
    c.set(5, c.u8(book.type()));
    call.discipline(0x100e70b0, 0x105bd38c);
    update_index(call, book, source, c.r(28), {std::int32_t(result_index)}, 0x105bd3cc);
}
} // namespace rows

inline void find_booking(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bc2b0, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const auto person = c.r(4), create = c.r(5);
    call.save<24>();
    c.set(28, c.toc(slot::manager));
    c.set({{26, book.address}, {24, create}});
    c.set(29, c.toc(slot::running));
    c.set(30, c.toc(slot::message));
    c.set(27, person);
    c.set(31, c.toc(slot::text));
    call.push(0xb0);
    c.set(3, c.u32(c.r(28)));
    c.set(5, c.u8(book.type()));
    c.set(6, c.u8(book.index()));
    call.discipline(0x100e7040, 0x105bc2ec);
    rules::RowIndex index{std::int32_t(c.r(3))};
    c.set(25, c.r(3));
    if (call.equal(index.value, -1)) {
        if (!call.byte(create)) return call.finish<24>(0xb0, 0);
        c.set(3, c.u32(c.r(28)));
        c.set(4, person);
        c.set(5, c.u8(book.type()));
        call.discipline(0x100e70b0, 0x105bc318);
        const IndexEntry existing{c.r(3)};
        if (call.present(existing.address)) {
            c.set(3, c.u8(existing.body()));
            c.set(0, c.u8(book.index()));
            c.set({{3, Word(std::int8_t(c.r(3)))}, {0, Word(std::int8_t(c.r(0)))}});
            if (call.equal(c.r(3), c.r(0))) {
                // A duplicate is reported, but insertion still proceeds.
                call.alert(c.r(31), c.r(30), {0x295, 0x68, 0x40, 0x105bc350});
                c.set(0, 0);
                c.put8(c.r(29), 0);
            }
        }
        if (!rows::make_room(call, book)) return call.finish<24>(0xb0, 0);
        index = rows::append(call, book, person);
    }
    if (!rows::valid(call, book, index)) {
        c.set(3, c.u32(c.r(28)));
        c.set(4, person);
        c.set(5, c.u8(book.type()));
        c.set(7, ~Word{});
        c.set(6, c.u8(book.index()));
        call.discipline(0x100e7080, 0x105bc4c8);
        return call.finish<24>(0xb0, 0);
    }
    c.set(3, c.u32(book.rows()));
    c.set(0, Word(index.value) * Booking::bytes);
    call.finish<24>(0xb0, c.r(3) + c.r(0));
}

inline void compact(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bd320, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    call.save<24>();
    c.set(28, c.toc(slot::manager));
    c.set(31, book.address);
    c.set(29, c.toc(slot::message));
    c.set(26, 0);
    c.set(30, c.toc(slot::text));
    c.set(27, 0);
    call.push(0x80);
    const Word base = c.u32(book.rows());
    c.set({{0, base}, {24, base}, {25, base}});
    Word kept = 0;
    for (Word scanned = 0;; ++scanned) {
        const auto size = c.i32(book.count());
        c.set(0, Word(size));
        c.compare(0, std::int32_t(scanned), size);
        if (std::int32_t(scanned) >= size) break;
        s.step(0x105bd358);
        const Booking source{base + scanned * Booking::bytes};
        const rules::PersonId id{c.i32(source.person())};
        c.set(0, Word(id.value));
        c.compare(0, id.value, -1);
        if (!id.vacant()) {
            const Booking dest{base + kept * Booking::bytes};
            if (!call.same(source.address, dest.address)) {
                c.set({{3, dest.address}, {4, source.address}, {5, Booking::bytes}});
                bytes<0x10739ef0>(call, 0x105bd37c);
                rows::reindex(call, book, source, kept);
            }
            ++kept;
            c.set({{24, base + kept * Booking::bytes}, {26, kept}});
        }
        c.set({{27, scanned + 1}, {25, base + (scanned + 1) * Booking::bytes}});
    }
    c.put32(book.count(), kept);
    c.set(3, c.u32(book.count()));
    c.set(0, c.r(3) + rules::spare_rows);
    c.put32(book.capacity(), c.r(0));
    c.set(0, c.u32(book.capacity()));
    c.set(3, c.u32(book.rows()));
    c.set(4, c.r(0) * Booking::bytes);
    storage<0x107751b0>(call, 0x105bd408);
    c.put32(book.rows(), c.r(3));
    c.set(0, c.u32(book.rows()));
    if (!call.present(c.r(0))) {
        call.alert(c.r(30), c.r(29), {0x594, 0x40, 0x38, 0x105bd430});
        call.stop_game();
    }
    call.finish<24>(0x80, c.r(3));
}
} // namespace cm::aot::ruling_body
