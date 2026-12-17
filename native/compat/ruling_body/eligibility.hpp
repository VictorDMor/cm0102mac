#pragma once
#include "projection.hpp"

namespace cm::aot::ruling_body {
namespace eligibility {
inline bool pending(Call& call, Ban ban) {
    auto& c = call.cpu;
    c.set(4, c.toc(slot::today));
    const auto year = c.u16(ban.year());
    c.set(5, year);
    c.set(3, c.u32(c.r(4)));
    c.set(0, c.u32(c.r(4) + 4));
    c.put32(c.sp() + 0x48, c.r(3));
    const auto current = c.u16(c.sp() + 0x4a);
    c.set(3, current);
    c.put32(c.sp() + 0x4c, c.r(0));
    return pending_date(call, {c.sp() + 0x48, current}, {ban.start(), year});
}
inline bool active(Call& call, Ban ban, Fixture match, std::int16_t position) {
    auto& c = call.cpu;
    c.set(0, Word(c.i16(ban.days())));
    if (!call.equal(c.r(0), -1)) {
        if (!call.present(match.address)) return true;
        date(call, match, c.sp() + 0x50, 0x105bc98c);
        c.set(4, c.u32(ban.start()));
        c.set(5, c.u32(ban.start() + 4));
        call.owned<try_modern_date>(0x10718130, 0x105bc998);
        const auto days = c.i16(ban.days());
        c.set(4, Word(days));
        const auto elapsed = std::int32_t(c.r(3));
        call.carry(Word(days) ^ c.r(3), 1);
        return rules::Suspension::covers_date(days, elapsed);
    }
    c.set(4, c.u8(ban.served()));
    c.set(3, Word(position));
    const auto limit = c.i8(ban.matches()), served = std::int8_t(c.r(4));
    c.set({{5, Word(served + position)}, {4, Word(limit >> 31)}});
    c.s.wr<1>(guest::reg::xer_ca, limit < 0);
    return rules::Suspension::covers_match(limit, served, position);
}
inline bool check(Call& call, Book book, Word person, Fixture match) {
    auto& c = call.cpu;
    c.set(3, c.u32(c.r(24)));
    c.set(4, c.u32(person));
    c.set(5, c.u8(book.type()));
    c.set(6, c.u8(book.index()));
    call.discipline(0x100e7040, 0x105bc648);
    const rules::RowIndex index{std::int32_t(c.r(3))};
    c.set(30, Word(index.value));
    if (call.equal(index.value, -1)) return false;
    c.set(0, c.u32(book.rows()));
    if (!call.present(c.r(0))) {
        call.alert(c.r(26), c.r(25), {0x330, 0x78, 0x60, 0x105bc680});
        c.set(4, c.toc(slot::running));
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(4), 0);
        return false;
    }
    c.set(3, c.u32(c.r(24)));
    c.set(6, 0);
    c.set(4, c.u32(person));
    c.set(5, c.u8(book.index()));
    call.discipline(0x100e0250, 0x105bc6d8);
    // Serving can retire a ban. Use the current row base and the
    // original directory index after that operation.
    c.set(3, c.u32(book.rows()));
    c.set(0, Word(index.value) * Booking::bytes);
    const Booking row{c.r(3) + c.r(0)};
    c.set(3, row.address);
    const auto id = c.i16(row.ban());
    c.set(0, Word(id));
    if (call.equal(id, -1)) return false;
    c.set(4, c.u32(c.r(24)));
    c.set(3, Word(id) * Ban::bytes);
    const rules::Suspension query{call.byte(c.r(23))};
    c.set(0, c.u32(c.r(4) + Discipline::bans));
    const Ban ban{c.r(0) + c.r(3)};
    c.set(30, ban.address);
    if (query.general) {
        const bool applies = query.applies(c.u8(ban.flags()));
        c.set(0, applies);
        call.record(c.r(0));
        if (!applies) return false;
    }
    if (pending(call, ban)) return projected(call, person, ban, match);
    return active(call, ban, match, std::int16_t(c.r(28)));
}
} // namespace eligibility

inline void suspended(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bc600, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const Word person = c.r(4);
    const eligibility::Fixture match{c.r(7)};
    call.save<22>();
    c.set(24, c.toc(slot::manager));
    c.set({{22, book.address}, {27, person}, {23, c.r(5)}, {28, c.r(6)}});
    c.set(31, c.toc(-0x7b5c));
    c.set(25, c.toc(slot::message));
    c.set(29, match.address);
    c.set(26, c.toc(slot::text));
    call.push(0xc0);
    const auto answer = eligibility::check(call, book, person, match);
    call.finish<22>(0xc0, answer);
}
} // namespace cm::aot::ruling_body
