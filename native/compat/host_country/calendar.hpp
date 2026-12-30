#pragma once
#include "selection.hpp"
#include "storage.hpp"
#include "inter_amer_cup_retirement.hpp"

namespace cm::aot::host_country {
inline void announce(State& s, Dispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    Frame frame(c, 0x1049df70, 0x230, {.first_gpr = 23});
    const Word changes = c.r(4);
    c.set({{25, changes}, {26, c.toc(-0x7bf0)}, {27, c.toc(-0x7bbc)}, {28, c.toc(-0x7b80)},
           {29, c.toc(-0x7a40)}, {30, c.toc(-0x7af4)}, {31, c.toc(-0x7bc0)}});
    c.put32(changes + 12, c.u32(changes + 4));
    for (;;) {
        c.set(3, changes);
        const Word item = call.invoke(0x10738e00, 0x1049e1d4);
        c.set(24, item);
        c.compare(0, Int(item), 0);
        if (!item) break;
        const Edition event{c, c.u32(item)};
        if (inter_amer_cup_skip_host_announcement(s, event.row)) continue;
        const auto slot = event.choice();
        c.set({{4, std::uint8_t(slot)}, {5, event.row}});
        if ((slot > 0 || slot == rule::fixed) && event.year() - rule::bid_lead == c.u16(c.r(28) + 2)) continue;
        const auto competition = event.competition();
        if (competition == c.u32(c.r(29))) continue;
        // The already known 2006 host has no announcement.
        if (competition == c.u32(c.r(31)) && event.year() == 2006 &&
            c.u32(event.pair(0)) == c.u32(c.r(30))) continue;

        const bool bidding = slot == rule::bidding;
        const Word message = c.sp() + (bidding ? 0x11c : 0x38);
        c.set({{3, message}, {4, bidding ? 4u : 5u}, {5, 0}});
        call.invoke(0x102bdf90, bidding ? 0x1049e02c : 0x1049e11c);
        const auto live = [&] { return Edition{c, c.u32(item)}; };
        const Word start = bidding ? 0x1049e040 : 0x1049e144;
        const auto field = [&](Word index, Word value, Word back) {
            c.set({{3, message}, {4, index}, {5, value}});
            call.invoke(0x102cb4b0, back);
        };
        Word selected = 0;
        if (!bidding) {
            const Int choice = live().choice();
            selected = choice == rule::fixed ? 0 : Word(choice);
            c.set(23, std::uint8_t(selected));
        }
        field(0, live().competition(), start);
        field(1, live().year(), start + 20);
        if (!bidding) c.set(23, selected * 8);
        for (Word i = 0; i < (bidding ? 6u : 2u); ++i) {
            const auto value = c.u32(live().pair(selected) + i * 4);
            field(i + 2, value, (bidding ? 0x1049e068 : 0x1049e178) + i * (bidding ? 20 : 24));
        }
        const auto team = c.u32(c.u32(c.r(27)) + live().competition() * 108 + 4);
        c.set({{3, c.u32(c.r(26))}, {4, message}, {5, team}});
        c.compare_logical(0, team, 0);
        if (team) call.invoke(0x102cc730, bidding ? 0x1049e0f8 : 0x1049e1bc);
        else call.invoke(0x102cc8e0, bidding ? 0x1049e108 : 0x1049e1cc);
    }
    call.finish(frame, 0);
}

struct Decisions {
    Call& call;
    Cpu& c;
    Calendar list;
    Word last, key, position, changes;
    Stream& stream;

    void due(Word year, bool bidding) {
        c.put16(key + 4, year);
        c.set({{3, key}, {4, list.rows()}, {5, Word(list.size())}, {6, Calendar::stride}, {7, c.r(27)}});
        const auto found = call.invoke(0x10775600, bidding ? 0x1049d50c : 0x1049d5f0);
        c.put32(position, found);
        if (!found) return;
        // bsearch can return any one of several rows on this date.
        const auto matches = [&](Word row, Word back) {
            c.set({{3, row}, {4, key}});
            return call.invoke(0x1049e4c0, back) == 0;
        };
        while (c.u32(position) > list.rows()) {
            const auto previous = c.u32(position) - Calendar::stride;
            c.put32(position, previous);
            if (!matches(previous, bidding ? 0x1049d534 : 0x1049d614)) {
                c.put32(position, c.u32(position) + Calendar::stride);
                break;
            }
        }
        while (c.u32(position) <= last &&
               matches(c.u32(position), bidding ? 0x1049d5c4 : 0x1049d6ec)) {
            const Edition event{c, c.u32(position)};
            if (bidding && event.choice() == rule::pending) event.select(rule::bidding);
            if (!bidding || event.choice() == rule::bidding) {
                c.set({{3, changes}, {4, position}, {5, 4}});
                call.invoke(0x10738d10, bidding ? 0x1049d5a4 : 0x1049d654);
            }
            if (!bidding) {
                const Edition decision{c, c.u32(position)};
                if (rule::needs_draw(decision.choice())) {
                    const Int sample = stream.next(0x1049d690);
                    c.set({{4, Word((std::int64_t(sample) * 0x55555556) >> 32)}, {5, Word(sample)}});
                    decision.select(sample % 3);
                }
            }
            c.put32(position, c.u32(position) + Calendar::stride);
        }
    }
    void rollover(Word year) {
        c.put16(key + 4, year);
        c.set({{4, 0}, {7, 0}});
        for (Int i = 0; i < list.size(); ++i) {
            const auto offset = Word(i) * Calendar::stride;
            const Edition event{c, list.rows() + offset};
            c.set(5, event.row);
            if (rule::expired(event.year(), year)) {
                c.set(6, offset + 32);
                c.put16(event.row + 4, event.year() + event.cycle());
                if (event.choice() != rule::fixed) event.select(rule::pending);
            }
            c.set({{4, offset + Calendar::stride}, {7, Word(i + 1)}});
        }
        c.compare(0, Int(c.r(7)), list.size());
        c.set(3, list.base);
        call.invoke(0x1049d7c0, 0x1049d788);
    }
};

inline void advance(State& s, Dispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    const Calendar list{c, c.r(3)};
    const auto today = c.r(4);
    Frame frame(c, 0x1049d430, 0xb0, {.first_gpr = 24});
    Stream stream(call, 28);
    const Word sp = c.sp();
    const Word last = list.at(Word(list.size()) - 1);
    Decisions dates{call, c, list, last, sp + 0x5c, sp + 0x38, sp + 0x4c, stream};
    c.set({{3, dates.changes}, {4, list.rows()}, {5, Word(list.size())}, {24, list.base},
           {25, today}, {26, last}, {27, c.toc(-0x6164)}});
    call.invoke(0x10738c00, 0x1049d478);
    const auto year = c.u16(today + 2);
    c.set(6, year);
    if (year != 2001) {
        c.set({{3, sp + 0x44}, {4, 1}, {5, 6}, {7, ~0u}});
        const auto june = call.invoke(0x107156f0, 0x1049d498);
        c.put32(sp + 0x3c, c.u32(june));
        c.set(5, c.u32(june + 4));
        c.put32(sp + 0x40, c.r(5));
        if (c.u16(sp + 0x3e) == c.u16(today + 2) && c.i16(sp + 0x3c) == c.i16(today)) {
            c.set({{3, list.base}, {4, 1}});
            call.invoke(0x1049dba0, 0x1049d4e0);
        }
    }
    c.put16(dates.key + 34, c.u16(today));
    dates.due(c.u16(today + 2) + rule::bid_lead, true);
    dates.due(c.u16(today + 2) + rule::decision_lead, false);
    if (!c.u16(dates.key + 34)) dates.rollover(c.u16(today + 2));
    c.set({{3, list.base}, {4, dates.changes}});
    call.invoke(0x1049df70, 0x1049d794);
    c.set({{3, dates.changes}, {4, ~0u}});
    call.finish(frame, call.invoke(0x10738c20, 0x1049d7a0));
}
} // namespace cm::aot::host_country
