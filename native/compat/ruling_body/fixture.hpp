#pragma once
#include "call.hpp"
#include "database_adapter.hpp"
#include "contract_manager_adapter.hpp"
#include "fixture_filter_adapter.hpp"
#include "engine/ruling_body/fixture.hpp"

namespace cm::aot::ruling_body {
namespace match {
using rules::Participation;
using rules::Side;
struct Fixture {
    Word address;
    Word side(Side which) const { return address + (which == Side::home ? 0x1c : 0x20); }
    Word marker(Side which) const { return address + (which == Side::home ? 0x40 : 0x41); }
};
struct Record {
    Word address;
    static constexpr Word offset = 0x194, bytes = 0x4c, team_bytes = 0x664;
};
struct HearingEvent {
    Call& call;
    Fixture fixture;
    Record record;
    bool designated() {
        auto& c = call.cpu;
        c.set(3, c.u32(fixture.address));
        c.set(0, c.u32(c.r(22)));
        return call.equal(c.r(3), c.r(0));
    }
    Word field(Word offset, Word threshold) {
        auto& c = call.cpu;
        c.set(0, c.u8(record.address + offset));
        c.compare_logical(0, c.r(0), threshold);
        return c.r(0);
    }
    Word dismissals() { return field(0x2d, 0); }
    Word cautions() { return field(0x2c, 2); }
    Word reason(Word n) { return field(0x2e + n, 10); }
};

inline bool registered(guest::Cpu& c, Word person) {
    if (!person) return true;
    c.set(3, c.u32(person));
    c.set(0, c.u32(c.r(21)));
    auto id = std::int32_t(c.r(3)), count = std::int32_t(c.r(0));
    c.compare(0, id, count);
    return Participation::registered(id, count);
}
inline bool excluded(Call& call, Word person, Word back) {
    auto& c = call.cpu;
    c.set(3, c.u32(c.r(20)));
    c.set(4, person);
    call.owned<try_modern_contract_manager>(0x10082f20, back);
    if (!call.present(c.r(3))) return false;
    const auto status = c.u8(c.r(3) + 0x38);
    call.carry(Word(status & 0xfe) << 24, 26);
    c.set(0, Word(std::int8_t(status) >> 2));
    c.compare(0, std::int32_t(c.r(0)), 5);
    return Participation::excluded(status);
}
inline bool range(Call& call, Word side, Word back) {
    auto& c = call.cpu;
    c.set(3, c.u32(side));
    call.owned<try_modern_database>(0x100c7d00, back);
    return call.byte(c.r(3));
}

inline void serve(Call& call, Book book, Fixture fixture, Side side) {
    auto& c = call.cpu;
    const bool home = side == Side::home;
    if (!call.byte(c.r(home ? 28 : 29)) || !call.byte(c.r(15))) return;
    const auto at = fixture.side(side);
    if (range(call, at, home ? 0x105bbf7c : 0x105bc050)) {
        c.set(3, c.u32(at));
        call.owned<try_modern_database>(0x100ce250, home ? 0x105bbf8c : 0x105bc060);
        if (!call.byte(c.r(3)) && call.byte(c.u8(fixture.marker(side)))) {
            c.set(3, c.u32(c.r(24)));
            c.set(4, c.u32(at));
            call.discipline(0x100e05c0, home ? 0x105bbfac : 0x105bc080);
            return;
        }
    }
    const unsigned cursor = home ? 16 : 17, player = home ? 14 : 16;
    c.set({{cursor, 0}, {19, 0}});
    for (int i = 0;; ++i) {
        c.set(0, Word(i));
        c.compare(0, i, Participation::team_size);
        if (i == Participation::team_size) break;
        c.s.step(home ? 0x105bbfbc : 0x105bc090);
        c.set(3, c.u32(at));
        c.set(0, c.r(19) + 0x98);
        const auto person = c.u32(c.r(3) + c.r(0));
        c.set(player, person);
        if (call.present(person) && registered(c, person) && !excluded(call, person, home ? 0x105bbff0 : 0x105bc0c4)) {
            c.set(3, c.u32(c.r(24)));
            c.set(6, 1);
            c.set(4, c.u32(person));
            c.set(5, c.u8(book.index()));
            call.discipline(0x100e0250, home ? 0x105bc024 : 0x105bc0f8);
        }
        c.set({{19, c.r(19) + 4}, {cursor, Word(i + 1)}});
    }
}

inline void review(Call& call, Book book, Fixture fixture, Record record, int position) {
    auto& c = call.cpu;
    c.set(0, c.u32(record.address));
    if (call.equal(c.r(0), -1)) return;
    c.set(0, c.u32(record.address + 4));
    if (call.equal(c.r(0), -1)) return;
    c.set(0, Word(position));
    c.compare(0, position, Participation::starters - 1);
    if (!Participation::listed(position, [&] {
            auto played = c.i8(record.address + 0x32);
            c.set(0, Word(played));
            c.compare(0, played, -1);
            return played;
        }))
        return;
    c.set(0, c.u32(record.address));
    c.set(3, c.u32(c.r(23)));
    c.set(0, c.r(0) * Person::bytes);
    const auto person = c.r(3) + c.r(0);
    c.set(16, person);
    call.record(person);
    if (!registered(c, person)) return;
    c.set(3, c.u32(c.r(24)));
    c.set({{4, record.address}, {5, fixture.address}, {6, book.address}});
    call.discipline(0x100e8780, 0x105bc1c0);
    if (call.byte(c.r(3))) return;
    if (!call.byte(c.r(30)) && excluded(call, person, 0x105bc1dc)) return;
    HearingEvent event{call, fixture, record};
    if (!rules::Referral{call.byte(c.r(31))}.accepts(event)) return;
    c.set({{3, book.address}, {4, record.address}});
    c.set(12, c.u32(book.address));
    c.set(5, fixture.address);
    c.set(12, c.u32(c.r(12) + 0x10));
    call.method(0x105bc25c);
}

inline void lineup(Call& call, Book book, Fixture fixture, Word sheet, Side side) {
    auto& c = call.cpu;
    if (!call.byte(Word(side)) && !call.byte(c.r(28))) return;
    c.set(0, Word(side));
    if (call.equal(c.r(0), 1) && !call.byte(c.r(29))) return;
    c.set({{15, 0}, {19, 0}});
    for (int i = 0;; ++i) {
        c.set(0, Word(i));
        c.compare(0, i, Participation::lineup);
        if (i == Participation::lineup) break;
        c.s.step(0x105bc148);
        c.set(3, c.r(18) + c.r(19));
        const Record record{sheet + c.r(3) + Record::offset};
        c.set(14, record.address);
        review(call, book, fixture, record, i);
        c.set({{19, c.r(19) + Record::bytes}, {15, Word(i + 1)}});
    }
}
} // namespace match
inline void process_fixture(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bbee0, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const match::Fixture fixture{c.r(4)};
    const Word sheet = c.r(5);
    call.save<14>();
    c.set(9, c.toc(-0x7b54));
    c.set({{26, fixture.address}, {25, book.address}});
    c.set(20, c.toc(-0x7b7c));
    c.set(21, c.toc(-0x7be4));
    c.set(27, sheet);
    c.set(22, c.toc(-0x7aa8));
    c.set(28, c.r(6));
    c.set(23, c.toc(slot::people));
    c.set(29, c.r(7));
    c.set(24, c.toc(slot::manager));
    c.set({{15, c.r(8)}, {31, 0}, {30, 0}});
    call.push(0x80);
    c.set(3, c.u32(c.r(9)));
    c.set(4, c.u32(fixture.address + 0x14));
    const auto& d = fixture_filter_diagnostics(static_cast<const State&>(s));
    call.member<try_modern_fixture_filter>(0x10494d20, 0x105bbf34, d.resume == 0x10494d20, d.observer);
    if (call.byte(c.r(3)) || match::HearingEvent{call, fixture, {}}.designated()) c.set(31, 1);

    // The result for the home club applies to both lineups. Serving
    // previous bans queries each club afresh before the new incidents.
    if (match::range(call, fixture.side(rules::Side::home), 0x105bbf58)) c.set(30, 1);
    for (auto side : {rules::Side::home, rules::Side::away}) match::serve(call, book, fixture, side);
    c.set({{17, 0}, {18, 0}});
    for (auto side : {rules::Side::home, rules::Side::away}) {
        c.set(0, Word(side));
        c.compare(0, int(side), 2);
        match::lineup(call, book, fixture, sheet, side);
        c.set({{18, c.r(18) + match::Record::team_bytes}, {17, Word(side) + 1}});
    }
    c.set(0, 2);
    c.compare(0, 2, 2);
    call.finish<14>(0x80, c.r(3));
}
} // namespace cm::aot::ruling_body
