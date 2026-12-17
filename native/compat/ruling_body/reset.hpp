#pragma once
#include "index.hpp"
#include "engine/ruling_body/review.hpp"

namespace cm::aot::ruling_body {
namespace season {
inline bool expired(guest::Cpu& c, Book book, std::int16_t index) {
    c.set(3, c.u32(c.r(31)));
    c.set(4, Word(index) * Ban::bytes);
    c.set(0, c.u32(book.club_scope()));
    c.set(7, 2);
    c.set(6, c.u32(c.r(3) + Discipline::bans));
    c.compare(0, std::int32_t(c.r(0)), -1);
    const Ban ban{c.r(6) + c.r(4)};
    c.set(4, ban.address);
    const auto limit = rules::Retention::for_book(c.r(0) == ~Word{}, [&] {
        c.set(0, c.u32(book.nation_scope()));
        c.compare(0, std::int32_t(c.r(0)), -1);
        return c.r(0) == ~Word{};
    });
    c.set(7, Word(limit.years));
    const auto start = c.u16(ban.year());
    c.set({{6, start}, {0, c.r(7)}});
    const auto now = c.u16(c.r(30) + 2);
    c.set(4, Word(int(now) - start));
    c.compare(0, int(now) - start, limit.years);
    return limit.expired(start, now);
}

inline void reset(Call& call, Book book, Booking row) {
    auto& c = call.cpu;
    const rules::PersonId person{c.i32(row.person())};
    c.set(4, Word(person.value));
    c.compare(0, person.value, -1);
    if (person.vacant()) return;
    const auto index = c.i16(row.ban());
    c.set(5, Word(index));
    const bool has_ban = !call.equal(index, -1);
    if (has_ban) {
        if (!expired(c, book, index)) {
            // A carried ban keeps the player and the low two flag bits.
            c.set(3, 0);
            c.put8(row.cards(), 0);
            c.put8(row.cards() + 1, 0);
            c.put16(row.address + 8, 0);
            c.set(0, c.u8(row.address + 12) & 3);
            c.put8(row.address + 12, c.r(0));
            return;
        }
        c.set(4, c.u32(row.person()));
        call.discipline(0x100e0090, 0x105bbe2c);
    }
    c.set(3, c.u32(c.r(31)));
    if (has_ban) c.set(4, c.u32(row.person()));
    c.set(5, c.u8(book.type()));
    call.discipline(0x100e70b0, has_ban ? 0x105bbe3c : 0x105bbd8c);
    rows::update_index(call, book, row, c.r(31), {-1}, has_ban ? 0x105bbe80 : 0x105bbdd0);
    c.set(0, ~Word{});
    c.put32(row.person(), ~Word{});
}
} // namespace season

inline void reset_book(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bbd40, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    call.save<27>();
    c.set(30, c.toc(slot::today));
    c.set(27, book.address);
    c.set(31, c.toc(slot::manager));
    c.set(28, 0);
    call.push(0x50);
    c.set(29, c.u32(book.rows()));
    for (Word n = 0;; ++n) {
        const auto count = c.i32(book.count());
        c.set(0, Word(count));
        c.compare(0, std::int32_t(n), count);
        if (std::int32_t(n) >= count) break;
        s.step(0x105bbd68);
        season::reset(call, book, {c.r(29)});
        c.set({{28, n + 1}, {29, c.r(29) + Booking::bytes}});
    }
    c.set(3, book.address);
    call.book(0x105bd320, 0x105bbec4);
    call.finish<27>(0x50, c.r(3));
}
} // namespace cm::aot::ruling_body
