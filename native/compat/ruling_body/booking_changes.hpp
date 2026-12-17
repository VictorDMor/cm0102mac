#pragma once
#include "call.hpp"

namespace cm::aot::ruling_body {
inline void clear_cards(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bd480, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const rules::CardReset<Word> reset{c.r(4)};
    c.set(9, 0);
    const auto people = c.toc(slot::people);
    c.set({{8, people}, {5, 0}, {10, 0}});
    // Even the row count and base can change underneath this operation.
    for (Word n = 0;; ++n) {
        const auto size = c.i32(book.count());
        c.set(0, Word(size));
        c.compare(0, std::int32_t(n), size);
        if (std::int32_t(n) >= size) break;
        s.step(0x105bd498);
        c.set(0, c.u32(book.rows()));
        const Booking row{c.r(0) + n * Booking::bytes};
        c.set(11, row.address);
        const rules::PersonId id{c.i32(row.person())};
        c.set(0, Word(id.value));
        c.compare(0, id.value, -1);
        if (!id.vacant()) c.compare_logical(0, reset.club, 0);
        if (reset.applies(id, [&](rules::PersonId person) {
                c.set(6, Word(person.value) * Person::bytes);
                c.set(7, c.u32(people));
                c.set(0, c.r(6) + Person::club);
                const auto club = c.u32(c.r(7) + c.r(0));
                c.set(0, club);
                c.compare_logical(0, club, reset.club);
                return club;
            }))
            c.put8(row.cards(), 0);
        c.set({{9, (n + 1) * Booking::bytes}, {10, n + 1}});
    }
    c.finish();
}

inline void remove_reports(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bd4f0, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const auto person = c.r(4);
    call.save<32>();
    call.spill(31);
    c.set(31, person);
    call.spill(30);
    c.set(30, book.address);
    call.push(0x40);
    const record_list::List reports{c.u32(book.reports())};
    c.set(3, reports.address);
    if (call.present(reports.address)) {
        c.set(0, c.u32(reports.first()));
        c.put32(reports.current(), c.r(0));
        for (;;) {
            s.step(0x105bd53c);
            c.set(3, c.u32(book.reports()));
            call.list(0x10738e00, 0x105bd544);
            const Report report{c.r(3)};
            c.set(4, report.address);
            call.record(report.address);
            if (!report.address) break;
            c.set(0, c.u32(report.person()));
            if (call.equal(c.r(0), person)) {
                c.set(3, c.u32(book.reports()));
                call.list(0x10738e60, 0x105bd53c);
            }
        }
    }
    call.restore<30>(0x40);
}

inline void clear_ban(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bc5c0, services);
    auto& c = call.cpu;
    call.save<32>();
    c.set(5, 0);
    call.push(0x40);
    call.book(0x105bc2b0, 0x105bc5d4);
    const Booking row{c.r(3)};
    if (call.present(row.address)) {
        c.set(0, ~Word{});
        c.put16(row.ban(), 0xffff);
    }
    call.restore<32>(0x40);
}

// The old and new indices can refer to the same ban. Read the destination
// duration only once the rulebook has chosen which counter it carries.
inline void transfer_duration(Call& call, Word bans, std::int16_t old, std::int16_t next) {
    auto& c = call.cpu;
    const Ban from{bans + Word(old) * Ban::bytes}, to{bans + Word(next) * Ban::bytes};
    c.set(4, from.address);
    const auto days = c.i16(from.days());
    c.set({{6, Word(days)}, {3, Word(next) * Ban::bytes}, {0, Word(days)}});
    call.record(c.r(0));
    c.set(3, to.address);
    const auto carry = rules::Carry::previous(days, [&] {
        c.set(4, c.u8(from.matches()));
        call.byte(c.r(4));
        return std::int8_t(c.r(4));
    });
    switch (carry.kind) {
    case rules::Carry::Kind::days:
        c.set(0, Word(c.i16(to.days()) + carry.amount));
        c.put16(to.days(), c.r(0));
        break;
    case rules::Carry::Kind::matches:
        c.set(0, c.u8(to.matches()) + carry.amount);
        c.put8(to.matches(), c.r(0));
        break;
    case rules::Carry::Kind::none:
        break;
    }
}
inline void assign_ban(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bc4f0, services);
    auto& c = call.cpu;
    const auto person = c.r(4), next = c.r(5);
    call.save<32>();
    call.spill(31);
    c.set({{31, next}, {5, 1}});
    call.spill(30);
    c.set(30, person);
    call.spill(29);
    call.spill(28);
    c.set(28, c.toc(slot::manager));
    call.push(0x50);
    call.book(0x105bc2b0, 0x105bc520);
    const Booking row{c.r(3)};
    c.set(29, row.address);
    call.record(row.address);
    if (row.address) {
        const auto old = c.i16(row.ban());
        c.set(3, Word(old));
        if (!call.equal(old, -1)) {
            c.set(4, c.u32(c.r(28)));
            c.set({{0, Word(std::int16_t(next))}, {3, Word(old) * Ban::bytes}});
            c.set(5, c.u32(c.r(4) + Discipline::bans));
            transfer_duration(call, c.r(5), old, std::int16_t(next));
            c.set(3, c.u32(c.r(28)));
            c.set(4, person);
            c.set(5, Word(c.i16(row.ban())));
            call.discipline(0x100e0090, 0x105bc594);
        }
        c.put16(row.ban(), next);
    }
    call.restore<28>(0x50);
}
} // namespace cm::aot::ruling_body
