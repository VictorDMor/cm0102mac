#pragma once
#include "call.hpp"
namespace cm::aot::ruling_body::rows {
// If the directory already points to this body, only its row changes.
// Otherwise the manager must rebuild the association for this person.
// Both compaction and expiry run this after their own lookup.
inline void update_index(Call& call, Book book, Booking source, Word manager, rules::RowIndex index, Word back) {
    auto& c = call.cpu;
    const IndexEntry existing{c.r(3)};
    if (call.present(existing.address)) {
        c.set(4, c.u8(existing.body()));
        c.set(0, c.u8(book.index()));
        c.set({{4, Word(std::int8_t(c.r(4)))}, {0, Word(std::int8_t(c.r(0)))}});
        if (call.equal(c.r(4), c.r(0))) {
            if (index.value == -1) c.set(0, ~Word{});
            c.put32(existing.row(), Word(index.value));
            return;
        }
    }
    c.set(3, c.u32(manager));
    c.set(7, Word(index.value));
    c.set(4, c.u32(source.person()));
    c.set(5, c.u8(book.type()));
    c.set(6, c.u8(book.index()));
    call.discipline(0x100e7080, back);
}
} // namespace cm::aot::ruling_body::rows
