#pragma once
#include "search.hpp"
#include "engine/key_nation/period.hpp"

namespace cm::aot::key_nation {
namespace dates {
struct Output {
    Word scratch, first_back, last_back;
};
// Each branch constructs two temporaries on the caller's stack.
// Keep the materialized day, year and flags visible after each call.
constexpr Output location(rules::Period p) {
    using enum rules::Period;
    switch (p) {
    case late:
        return {0x90, 0x10192ac8, 0x10192b00};
    case early:
        return {0x80, 0x10192b44, 0x10192b74};
    case between:
        return {0x70, 0x10192ba8, 0x10192bd8};
    case before:
        return {0x60, 0x10192c18, 0x10192c48};
    case after:
        return {0x50, 0x10192c8c, 0x10192cc4};
    case inside:
        return {0x40, 0x10192cf8, 0x10192d28};
    }
    std::unreachable();
}
struct Range {
    Call& call;
    guest::Cpu& c;
    static constexpr Word end_date = 0x98;
    void copy_end() {
        auto src = c.r(30) + Calendar::last;
        c.set(6, c.u8(src + 4));
        c.set(8, c.u16(src + 2));
        c.set(7, Word(c.i16(src)));
        c.set(5, Word(c.i16(src + 8)));
        c.set(4, c.u8(src + 10));
        c.set(3, c.u16(src + 12));
        c.set(0, Word(c.i16(src + 14)));
        auto dest = c.sp() + end_date;
        c.put16(dest + 2, c.r(8));
        c.put16(dest, c.r(7));
        c.put8(dest + 4, c.r(6));
        c.put16(dest + 8, c.r(5));
        c.put8(dest + 10, c.r(4));
        c.put16(dest + 12, c.r(3));
        c.put16(dest + 14, c.r(0));
        c.set(0, c.u32(c.r(27) + Club::league));
        c.compare(0, std::int32_t(c.r(0)), -1);
        if (c.r(0) == UINT32_MAX) return;
        // The legacy April adjustment touches the copied month and day,
        // but leaves the ordinal used by the test below unchanged.
        c.set(0, c.u8(dest + 10));
        c.set(0, Word(std::int8_t(c.r(0))));
        for (unsigned month : {3u, 4u, 5u}) {
            c.compare(0, std::int32_t(c.r(0)), month);
            if (c.r(0) == month) {
                c.set({{3, 4}, {0, 30}});
                c.put8(dest + 10, c.r(3));
                c.put16(dest + 8, c.r(0));
                return;
            }
        }
    }
    void locate() {
        c.set(4, c.u32(c.r(27) + Club::nation));
        if (!call.nonnull(4)) return;
        if (const auto result = scan(c.s, c.r(26), c.r(4), 0x101929fc)) {
            c.set({{0, result->last}, {3, c.r(26) + result->row * Calendar::bytes}, {5, result->row}});
            c.s.wr<4>(guest::reg::ctr, rules::count - result->row);
            c.compare_logical(0, result->last, c.r(4));
            if (!result->found()) return;
            c.set(0, result->row * Calendar::bytes);
            c.set(30, c.r(3));
            return copy_end();
        }
        c.set({{0, rules::count}, {3, c.r(26)}, {5, 0}});
        c.s.wr<4>(guest::reg::ctr, c.r(0));
        do {
            c.s.step(0x101929fc);
            c.set(0, c.u32(c.r(3)));
            if (call.equal(0, 4)) {
                c.set(0, c.r(5) * Calendar::bytes);
                c.set(30, c.r(26) + c.r(0));
                return copy_end();
            }
            c.set({{3, c.r(3) + Calendar::bytes}, {5, c.r(5) + 1}});
        } while (call.counted());
    }
    void stamp(unsigned dest, Word scratch, int year_delta, Word back) {
        if (year_delta) {
            c.set(0, c.r(5) + Word(year_delta));
            c.set(5, c.r(0) & 0xffff);
        }
        call.owned<try_modern_date>(0x107156b0, back);
        c.set(0, c.u16(c.sp() + scratch + 2));
        c.put16(c.r(dest) + 2, c.r(0));
        c.set(0, Word(c.i16(c.sp() + scratch)));
        c.put16(c.r(dest), c.r(0));
        c.set(0, c.u8(c.sp() + scratch + 4));
        c.put8(c.r(dest) + 4, c.r(0));
    }
    bool resolve() {
        c.set(4, Word(c.i16(c.r(30) + Calendar::first)));
        c.set(0, Word(c.i16(c.sp() + end_date)));
        const auto first = std::int32_t(c.r(4)), last = std::int32_t(c.r(0));
        c.compare(0, first, last);
        c.set(3, Word(c.i16(c.r(31))));
        const auto p = rules::period(first, last, std::int32_t(c.r(3)));
        const auto window = rules::window(p);
        const auto site = location(p);
        if (call.nonnull(28)) {
            c.set(5, c.u16(c.r(31) + 2));
            c.set(3, c.sp() + site.scratch);
            stamp(28, site.scratch, window.first_year, site.first_back);
        }
        if (call.nonnull(29)) {
            // The first output may overlap the year or the temporary end.
            // Three paths read the end before the year. The other three
            // fetch the year first, even when only one output is requested.
            const Word scratch = site.scratch - 8;
            using enum rules::Period;
            if (p == early || p == before || p == inside) {
                c.set(4, Word(c.i16(c.sp() + end_date)));
                c.set(3, c.sp() + scratch);
                c.set(5, c.u16(c.r(31) + 2));
            } else {
                c.set(5, c.u16(c.r(31) + 2));
                c.set(3, c.sp() + scratch);
                c.set(4, Word(c.i16(c.sp() + end_date)));
            }
            stamp(29, scratch, window.last_year, site.last_back);
        }
        return window.active;
    }
};
} // namespace dates

inline void club_dates(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x101929b0, services);
    auto& c = call.cpu;
    call.save<26>();
    c.set(26, c.toc(slot::table));
    c.set(27, c.r(3));
    c.set(31, c.toc(slot::date));
    c.set({{28, c.r(4)}, {29, c.r(5)}, {30, c.r(26) + rules::default_region * Calendar::bytes}});
    call.push(0xc0);
    c.set(3, c.sp() + dates::Range::end_date);
    call.owned<try_modern_date>(0x10715880, 0x101929e0);
    dates::Range range{call, c};
    range.locate();
    call.finish<26>(0xc0, range.resolve());
}
} // namespace cm::aot::key_nation
