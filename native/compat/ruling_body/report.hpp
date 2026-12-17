#pragma once
#include "call.hpp"
#include "engine/ruling_body/sanction.hpp"

namespace cm::aot::ruling_body {
namespace hearing {
inline void decline(guest::Cpu& c) {
    c.set(3, 0);
    c.finish();
}

inline void issue(guest::Cpu& c, Report report, Word event) {
    c.put8(report.address, c.r(0));
    c.set({{6, 0}, {0, 3}, {3, 1}});
    c.put8(report.address + 1, 0);
    c.put16(report.address + 2, c.r(8));
    c.set(6, c.u16(c.r(7) + 2));
    c.put16(report.address + 6, c.r(6));
    c.set(6, Word(c.i16(c.r(7))));
    c.put16(report.address + 4, c.r(6));
    c.set(6, c.u8(c.r(7) + 4));
    c.put8(report.address + 8, c.r(6));
    c.put8(report.address + 0x10, 3);
    c.set(0, c.u32(event));
    c.put32(report.person(), c.r(0));
    c.set(0, c.u8(event + 0x48) == 0);
    c.put8(report.address + 0x74, c.r(0));
}
} // namespace hearing

inline void make_report(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bd010, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const Report report{c.r(4)};
    const Word event = c.r(5);
    const rules::Dismissal event_type{c.u8(event + 0x2c)};
    c.set({{9, event_type.cautions}, {0, ~Word{}}});
    c.set(7, c.toc(slot::today));
    c.set(8, ~Word{});
    c.compare_logical(0, event_type.cautions, event_type.cautions ? 1 : 0);
    if (!event_type.has_reason()) return hearing::decline(c);
    const rules::Sanction sanction{c.i8(event + 0x2e + event_type.cautions)};
    c.set(9, Word(sanction.reason));
    const auto matches = std::int8_t(c.r(6));
    c.set(6, Word(matches));
    call.record(c.r(6));
    c.set(matches ? 0 : 6, c.r(9));
    c.compare(0, sanction.reason, sanction.reason < 11 ? 9 : sanction.reason == 11 ? 11 : 13);
    if (!sanction.supported()) return hearing::decline(c);

    const auto severity = c.i8(book.severity());
    const auto term = sanction.assess(severity);
    const auto amount = term.amount(matches ? rules::Unit::matches : rules::Unit::days);
    if (sanction.proportional()) {
        // The division leaves the multiply-high shift carry visible.
        const auto scaled = severity * sanction.weight();
        call.carry(Call::high(0x66666667, Word(scaled)), 3);
        c.set(3, Word(matches ? term.units - sanction.base() : amount));
        if (!matches) c.set(6, scaled < 0);
    } else {
        c.set(matches ? 0 : 3, Word(severity));
        c.compare(0, severity, term.boundary);
        if (!term.issued) return hearing::decline(c);
    }
    c.set(matches ? 0 : 8, Word(matches ? int(std::int8_t(amount)) : int(std::int16_t(amount))));
    hearing::issue(c, report, event);
    c.finish();
}
} // namespace cm::aot::ruling_body
