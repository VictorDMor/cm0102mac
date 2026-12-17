#pragma once
#include "dates.hpp"
#include "lifetime.hpp"
#include "date_adapter.hpp"
#include "fix_man_adapter.hpp"
#include "engine/ruling_body/eligibility.hpp"

namespace cm::aot::ruling_body::eligibility {
struct Fixture {
    Word address;
    constexpr Word home() const { return address + 0x1c; }
    constexpr Word away() const { return address + 0x20; }
    constexpr Word marker(bool at_home) const { return address + (at_home ? 0x40 : 0x41); }
    constexpr Word year() const { return address + 0x28; }
    constexpr Word day() const { return address + 0x2a; }
    constexpr Word stage() const { return address + 0x43; }
};

inline void date(Call& call, Fixture match, Word destination, Word back) {
    auto& c = call.cpu;
    c.set(0, c.u16(match.day()));
    c.set(3, destination);
    c.set(5, c.u16(match.year()));
    c.set(4, Word(std::int16_t(c.r(0))));
    call.owned<try_modern_date>(0x107156b0, back);
}
struct Schedule {
    guest::Cpu& c;
    Fixture candidate, match;
    std::int32_t prior() const {
        const auto id = c.i32(candidate.address);
        c.set(0, Word(id));
        c.compare(0, id, 0);
        return id;
    }
    std::int32_t target() const {
        const auto id = c.i32(match.address);
        c.set(5, Word(id));
        c.compare(0, id, 0);
        return id;
    }
    std::int8_t prior_body(std::int32_t id) const {
        c.set(6, c.u32(c.r(31)));
        c.set(0, Word(id) * 4);
        c.set(3, c.u32(c.r(6) + c.r(0)));
        c.set(0, c.u8(c.r(3) + 0x4a));
        const auto index = std::int8_t(c.r(0));
        c.set(4, Word(index));
        c.compare(0, index, -1);
        return index;
    }
    std::int8_t target_body(std::int32_t id) const {
        c.set(0, Word(id) * 4);
        c.set(3, c.u32(c.r(6) + c.r(0)));
        const auto index = c.i8(c.r(3) + 0x4a);
        c.set(0, Word(index));
        c.compare(0, std::int32_t(c.r(4)), index);
        return index;
    }
};

inline bool counts(guest::Cpu& c, Fixture candidate, Fixture match) {
    const rules::ProjectedFixture fixture{c.i8(candidate.stage())};
    c.set(0, Word(fixture.stage));
    c.compare(0, fixture.stage, -1);
    Schedule schedule{c, candidate, match};
    return fixture.counts(schedule);
}
inline void select_side(Call& call, Word person, Fixture match) {
    auto& c = call.cpu;
    c.set(0, c.u32(person + 0x24));
    c.set(3, c.u32(match.home()));
    if (!call.same(c.r(0), c.r(3))) {
        c.set(0, c.u32(person + 0x20));
        if (!call.same(c.r(0), c.r(3))) {
            c.set(0, c.u8(match.marker(false)));
            c.set(8, c.u32(match.away()));
            return;
        }
    }
    c.set(0, c.u8(match.marker(true)));
    c.set(8, c.r(3));
}

inline Word count_fixtures(Call& call, Word person, Ban ban, Fixture match, record_list::List list) {
    auto& c = call.cpu;
    select_side(call, person, match);
    const bool marked = c.r(0) != 0;
    c.set({{0, marked ? 32u : 31u}, {3, Word(-2)}});
    c.put32(c.sp() + 0x38, c.r(3));
    c.set(0, Word(marked));
    c.set(3, c.toc(-0x7a60));
    c.set(9, list.address);
    c.put32(c.sp() + 0x3c, c.r(0));
    c.set(10, ~Word{});
    c.set(4, Word(c.i16(ban.start())));
    c.set(0, Word(c.i16(c.sp() + 0x58)));
    c.set(3, c.u32(c.r(3)));
    c.set(4, std::uint16_t(c.r(4)));
    c.set(5, c.u16(ban.year()));
    c.set(6, std::uint16_t(c.r(0)));
    c.set(8, c.u32(c.r(8)));
    call.owned<try_modern_fix_man>(0x1048b180, 0x105bc8a8);

    c.set(0, c.u32(list.first()));
    c.set(28, 0);
    c.put32(list.current(), c.r(0));
    Word total = 0;
    for (;;) {
        c.s.step(0x105bc918);
        c.set(3, list.address);
        call.list(0x10738e00, 0x105bc920);
        if (!call.present(c.r(3))) return total;
        if (counts(c, {c.r(3)}, match)) c.set(28, ++total);
    }
}

inline bool projected(Call& call, Word person, Ban ban, Fixture match) {
    auto& c = call.cpu;
    if (!call.present(match.address)) return false;
    const record_list::List list{c.sp() + 0x68};
    c.set(3, list.address);
    lifetime::list(call, 0x10738c00, 0x105bc78c);
    date(call, match, c.sp() + 0x58, 0x105bc7a0);
    c.set(3, c.u32(ban.start()));
    c.set(0, c.u32(ban.start() + 4));
    c.put32(c.sp() + 0x40, c.r(3));
    const auto year = c.u16(c.sp() + 0x5a);
    c.set(7, year);
    const auto start = c.u16(c.sp() + 0x42);
    c.set(3, start);
    c.put32(c.sp() + 0x44, c.r(0));
    if (pending_date(call, {c.sp() + 0x58, year}, {c.sp() + 0x40, start}, true)) {
        c.set({{3, list.address}, {4, ~Word{}}});
        lifetime::list(call, 0x10738c20, 0x105bc808);
        return false;
    }
    const auto index = std::int16_t(count_fixtures(call, person, ban, match, list));
    const auto limit = c.i8(ban.matches());
    const bool covered = rules::Suspension::covers_match(limit, 0, index);
    c.set({{5, index < 0},
           {3, list.address},
           {7, Word(limit)},
           {4, ~Word{}},
           {6, Word(limit >> 31)},
           {0, covered},
           {24, covered}});
    c.s.wr<1>(guest::reg::xer_ca, limit < 0);
    lifetime::list(call, 0x10738c20, 0x105bc954);
    return covered;
}
} // namespace cm::aot::ruling_body::eligibility
