#pragma once
#include "dates.hpp"
#include "engine/ruling_body/review.hpp"

namespace cm::aot::ruling_body {
namespace hearing {
inline void restart(guest::Cpu& c, record_list::List list) {
    c.set(0, c.u32(list.first()));
    c.put32(list.current(), c.r(0));
}
inline bool pending(Call& call, Word today, Report report) {
    auto& c = call.cpu;
    c.set(3, c.u32(today));
    c.set(0, c.u32(today + 4));
    c.put32(c.sp() + 0x38, c.r(3));
    const auto target = c.u16(report.due() + 2);
    c.set(5, target);
    const auto current = c.u16(c.sp() + 0x3a);
    c.set(3, current);
    c.put32(c.sp() + 0x3c, c.r(0));
    return pending_date(call, {c.sp() + 0x38, current}, {report.due(), target});
}
inline void extend(Call& call, Booking row, Report report) {
    auto& c = call.cpu;
    c.set(0, c.u8(report.flags()));
    c.set({{3, 1}, {0, c.r(0) | 0x80}});
    c.put8(report.flags(), c.r(0));
    c.set(0, Word(c.i16(row.ban())));
    c.set(5, c.u8(report.address));
    const rules::Hearing incoming{std::int8_t(c.r(5))};
    c.set(4, c.u32(c.r(31)));
    c.set({{3, c.r(0) * Ban::bytes}, {0, Word(incoming.matches)}});
    c.set(4, c.u32(c.r(4) + Discipline::bans));
    c.compare(0, incoming.matches, -1);
    const Ban active{c.r(4) + c.r(3)};
    c.set(4, active.address);
    if (!incoming.by_days()) {
        c.set(3, c.u8(active.matches()));
        const auto held = std::int8_t(c.r(3));
        c.set(0, Word(held));
        if (!call.equal(held, -1)) c.set(0, c.r(3) + c.r(5));
        c.put8(active.matches(), Word(rules::Hearing::merge(held, incoming.matches)));
    } else {
        const auto held = c.i16(active.days());
        c.set(3, Word(held));
        c.compare(0, held, -1);
        const auto days = c.i16(report.address + 2);
        c.set(0, Word(rules::Hearing::merge(held, days)));
        c.put16(active.days(), c.r(0));
    }
    c.set(0, c.u8(active.flags()));
    c.set({{3, 1}, {0, c.r(0) | 0x20}, {5, report.address}});
    c.put8(active.flags(), c.r(0));
    c.set(6, report.competition_id());
    c.set(0, c.u32(report.person()));
    c.set(4, c.u32(c.r(30)));
}
inline void begin(Call& call, Report report) {
    auto& c = call.cpu;
    c.set(3, c.u8(report.flags()));
    c.set({{3, c.r(3) & 0x7f}, {0, 1}});
    c.put8(report.flags(), c.r(3));
    c.set(5, report.address);
    c.put8(report.notice(), 1);
    c.set(3, c.u32(c.r(31)));
    c.set(4, c.u32(report.person()));
    call.discipline(0x100dfb30, 0x105bbc34);
    c.set(0, c.u32(report.person()));
    c.set(5, report.address);
    c.set(4, c.u32(c.r(30)));
    c.set(6, report.competition_id());
}
inline void apply(Call& call, Book book, Report report) {
    auto& c = call.cpu;
    c.put16(report.address + 6, c.r(5));
    c.set({{3, book.address}, {5, 0}});
    c.set(0, Word(c.i16(report.due())));
    c.put16(report.address + 4, c.r(0));
    c.set(0, c.u8(report.due() + 4));
    c.put8(report.address + 8, c.r(0));
    c.set(4, c.u32(report.person()));
    call.book(0x105bc2b0, 0x105bbbc8);
    const Booking row{c.r(3)};
    c.set(26, row.address);
    call.record(row.address);
    if (!row.address) return;
    c.set(3, c.u32(c.r(31)));
    c.set(6, 0);
    c.set(4, c.u32(report.person()));
    c.set(5, c.u8(book.index()));
    call.discipline(0x100e0250, 0x105bbc00);
    // Serving the previous suspension may itself have cleared the ban.
    c.set(0, Word(c.i16(row.ban())));
    const bool fresh = call.equal(c.r(0), -1);
    if (fresh)
        begin(call, report);
    else
        extend(call, row, report);
    c.set(0, c.r(0) * Person::bytes);
    c.set(3, c.u32(c.r(31)));
    c.set(4, c.r(4) + c.r(0));
    call.discipline(0x100e0700, fresh ? 0x105bbc54 : 0x105bbd04);
}
} // namespace hearing

inline void review_reports(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bbb10, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const Word today = c.r(4);
    call.save<26>();
    c.set(27, book.address);
    c.set(30, c.toc(slot::people));
    c.set(31, c.toc(slot::manager));
    c.set(28, today);
    call.push(0x60);
    c.set(3, c.u32(book.reports()));
    if (call.present(c.r(3))) {
        hearing::restart(c, {c.r(3)});
        for (;;) {
            s.step(0x105bbd1c);
            c.set(3, c.u32(book.reports()));
            call.list(0x10738e00, 0x105bbd24);
            const Report report{c.r(3)};
            c.set(29, report.address);
            call.record(report.address);
            if (!report.address || hearing::pending(call, today, report)) break;
            hearing::apply(call, book, report);
            const bool found = c.r(26) != 0;
            c.set(3, c.u32(book.reports()));
            c.set(4, report.address);
            call.list(0x10738e60, found ? 0x105bbd10 : 0x105bbbdc);
            c.set(3, c.u32(book.reports()));
            hearing::restart(c, {c.r(3)});
        }
    }
    call.finish<26>(0x60, c.r(3));
}
} // namespace cm::aot::ruling_body
