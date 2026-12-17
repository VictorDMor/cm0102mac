#pragma once
#include "support/isolated_oracle.hpp"
#include "compat/ruling_body/call.hpp"
namespace cm::aot {
bool ruling_body_reference(State&, std::uint32_t, bool);
}
namespace cm::checks::rulebooks {
using namespace cm::checks::isolated;
namespace owner = cm::aot::ruling_body;
inline Suite<ruling_body_reference> suite("Rulebook");
inline constexpr Word book = fixture + 0x101, bookings = fixture + 0x200, manager = fixture + 0x551,
                      manager_slot = fixture + 0x600, bans = fixture + 0x820, reports = fixture + 0x1100,
                      pending = fixture + 0x1203, person = fixture + 0x1450, today = fixture + 0x1811,
                      pool = fixture + 0x1921, running = fixture + 0x1c04, message = fixture + 0x1c51,
                      table = fixture + 0x2000, staff = fixture + 0x2600, directory = fixture + 0x2350,
                      people_slot = fixture + 0x2354, people = fixture + 0x2802, club = fixture + 0x3000;
inline constexpr Word invalid = fixture + 0x100000;
inline constexpr Word split = 0x10739890, language = 0x10768810, format = 0x1077b720, dialog = 0x10769b60;

inline auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->pc = entry;
    s->budget = 2000000;
    s->registers.fill(0xa5);
    s->unique.fill(0xb7);
    s->memory.map(fixture, 0x6000);
    s->memory.map(toc - 0x8000, 0x9000);
    s->memory.map(stack - 0x5000, 0x6000);
    guest::Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) {
        c.set(i, 0x868b6f00u + i * 37);
        s->wr<1>(1280 + i, 0);
    }
    c.set({{1, stack}, {2, toc}, {3, book}, {4, person}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x436c, pool);
    c.put32(toc - 0x7b80, today);
    c.put32(toc - 0x7aa4, manager_slot);
    c.put32(manager_slot, manager);
    c.put32(manager + 4, bans);
    c.put32(toc - 0x7be0, people_slot);
    c.put32(people_slot, people);
    c.put32(toc - 0x5ef8, table);
    c.put32(book, table);
    c.put8(book + 4, 0xff);
    c.put8(book + 5, 0x82);
    c.put32(book + 8, reports);
    c.put32(book + 12, bookings);
    c.put32(book + 16, 4);
    c.put32(book + 20, 2);
    c.put32(person, 3);
    c.put16(today, 96);
    c.put16(today + 2, 2001);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 1);
    return s;
}
inline Word alert(State& s, Word entry, Word line, Word name = 0x40, Word extension = 0x38) {
    guest::Cpu c(s);
    switch (entry) {
    case split:
        require(c.r(3) == pool && !c.r(4) && !c.r(5) && c.r(6) == c.sp() + name && c.r(7) == c.sp() + extension,
                "Source split");
        c.put8(c.r(6), 0x51);
        c.put8(c.r(7), 0x17);
        return 0;
    case language:
        return 0x915633;
    case format:
        require(c.r(3) == message && c.r(4) == pool + 0x10 && c.r(5) == 0x915633 && c.r(6) == c.sp() + name &&
                    c.r(7) == c.sp() + extension && c.r(8) == line,
                "Alert text");
        c.put32(message, 0xf0223300 | line);
        return line;
    case dialog:
        require(c.r(3) == pool + 0x1d && c.r(4) == message && !c.r(5), "Alert title");
        return 0x55555555;
    default:
        throw std::runtime_error("Unexpected alert service");
    }
}
inline Change replace_at(Word trigger, Word destination, Word value) {
    return [=](State& s, Effects& e, Word at, unsigned) {
        if (at != trigger || e.mutated) return;
        e.mutated = true;
        guest::Cpu(s).put32(destination, value);
    };
}

// Interrupted children expose the caller's live arguments, stack and
// writes up to that boundary. Reuse the same deterministic reply plan.
inline auto exercise(const State& s, Rewrite rewrite, const Reply& reply, bool interrupt = true) {
    const auto& record = suite.totals[s.pc];
    const auto before = record.calls;
    auto result = suite.compare(s, rewrite, {.reply = reply, .mutation = true, .repeat_unobserved = true});
    if (interrupt) {
        for (unsigned i = 1; i <= record.calls - before; ++i) suite.compare(s, rewrite, {.reply = reply, .stop_at = i});
    }
    return result;
}

void check_defaults();
void check_changes();
void check_bookings();
void check_report();
void check_lifetime();
void check_archive();
void check_review();
void check_reset();
void check_fixture();
void check_eligibility();
void check_description();
} // namespace cm::checks::rulebooks
