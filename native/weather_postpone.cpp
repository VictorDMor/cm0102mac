// WEATHER.CPP, the postponement decision: 0x10433da0, native-first.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module WEATHER.CPP`, ref-week: the unit's three readers are 0x10433410's and 0x104339b0's,
// of the fixture row's bytes in a caller's frame): this routine reads no stale stack. It owns the four weather bytes it asks 0x10433410
// for, at sp+0x38 of its own frame (0x60 bytes, with the stmw r24 image), as a guest buffer, because the callee writes through the pointer
// and, for an object with no regions, writes nothing: the bytes are then read as they lie. Every other local is native.
//
// Registers: the callees it dispatches (KEY_NATION, FINANCE, the pool's refill) save r24-r31 in their frames and may reach imports, so each
// call holds the original's r24-r31 (r26 is the nation table until the finance object replaces it).
#include "weather.hpp"
#include "weather_detail.hpp"
#include "guest_values.hpp"

namespace cm::aot::weather {
namespace {
using guest::Frame;
using namespace detail;
}

std::uint32_t postponement(Cpu& c, std::uint32_t object, std::uint32_t fixture) {
    Frame frame(c, 0x10433da0, 0x60, {.first_gpr = 24});
    const auto nations = c.toc(toc::nations);   // r26
    const auto date = c.toc(toc::date);         // r27
    const Pool pool(c);                         // r28..r31: the salt, the pool's start and end and the cursor (cells)
    std::uint32_t held_26 = nations;
    const auto hold = [&] {
        c.set({{24, object}, {25, fixture}, {26, held_26}, {27, date}, {28, pool.salt}, {29, pool.start}, {30, pool.end}, {31, pool.cursor}});
    };
    hold();
    // The first tests: a stadium with a locator and a size, a competition, a home club with a league, and the league being the fixture's.
    const auto stadium = c.u32(fixture + fixture::stadium);
    if (stadium == 0 || c.u32(stadium + stadium::locator) == 0 || c.i32(stadium + stadium::capacity) == 0) return 0;
    if (c.u32(fixture + fixture::competition) == 0) return 0;
    const auto home = c.u32(fixture + fixture::home_club);
    if (c.u32(home + club::league) == 0) return 0;
    std::int8_t nation = -1;
    if (home != 0) {
        c.set({{3, home}, {4, stadium}});
        c.call(routine::key_nation, 0x10433e34);
        nation = std::int8_t(c.r(3));
    }
    if (c.u32(fixture + fixture::competition) != c.u32(c.u32(fixture + fixture::home_club) + club::league)) return 0;
    if (c.i8(c.u32(fixture + fixture::stadium) + stadium::never_postponed) != 0) return 0;
    // Out of season for the nation: its table's last day, in the nation's year.
    if (nation >= 0 && nation < std::int8_t(nation_row::count)) {
        const auto row = nations + std::uint32_t(nation) * nation_row::size;
        const std::int32_t end_day = c.i16(row + nation_row::end_day);
        const bool same_year = c.u16(date + date::year) == c.u16(row + nation_row::year);
        if (end_day > 0x3c) {
            if (same_year && end_day - 0x3c < std::int32_t(c.i16(date + date::day))) return 0;
        } else if (same_year && std::int32_t(c.i16(date + date::day)) > 0x154) {
            return 0;
        }
    }
    // A match the club's finances can lose (the category byte 2): one draw in 5000 (1000 for a finance answer of -2, 2500 above 15 for -1).
    if (c.u8(fixture + fixture::category) == 2) {
        c.set(3, c.u32(c.toc(toc::finance)));
        c.set(4, c.u32(fixture + fixture::home_club));
        c.call(routine::finance_object, 0x10433efc);
        const auto finance = c.r(3);
        held_26 = finance;
        c.set(26, finance);
        if (finance != 0) {
            c.set(3, finance);
            c.call(routine::finance_check, 0x10433f08);
            const auto answer = std::int8_t(c.r(3));
            std::int32_t divisor;
            std::uint32_t back;
            if (answer == -1 && c.i8(finance + 0x166) >= 0x10) { divisor = 2500; back = 0x10433fb8; }
            else if (answer == -1) { divisor = 5000; back = 0x1043401c; }
            else if (answer == -2) { divisor = 1000; back = 0x10433f44; }
            else { divisor = 5000; back = 0x10434080; }
            pool.advance(back, hold);
            if (pool.divisible(divisor)) return 0x12;
        }
    }
    // The weather the fixture has (the four bytes at sp+0x38).
    const auto bytes = frame.at(0x38);
    c.set({{3, object}, {4, bytes}, {5, fixture}});
    c.link(0x104340d4);
    fixture_weather(c, object, bytes, fixture);
    const auto precipitation = c.u8(bytes + result::precipitation);
    const std::int32_t temperature = c.i8(bytes + result::temperature);
    const auto grounds = [&] { return c.u32(fixture + fixture::stadium); };
    const auto small = [&] { return c.i8(c.u32(fixture + fixture::home_club) + club::small_club) == 1; };
    const auto protected_pitch = [&] { return c.i8(grounds() + stadium::protected_pitch) != 0; };
    const auto capacity = [&] { return c.i32(grounds() + stadium::capacity); };
    // The pool draws below, in the original's order: each `advance` is one draw, `divisible` its test.
    if (precipitation == 5 && temperature < 14 && temperature >= 1) {
        if (protected_pitch()) return 0;
        const auto x = capacity();
        if (x > 20000) return 0;
        std::int32_t divisor;
        std::uint32_t back;
        if (x > 0x30d4) { divisor = 250; back = 0x1043414c; }
        else if (x > 0x1388) { divisor = small() ? 150 : 30; back = small() ? 0x104341c8 : 0x1043422c; }
        else { divisor = small() ? 50 : 10; back = small() ? 0x104342a4 : 0x10434308; }
        pool.advance(back, hold);
        return pool.divisible(divisor) ? 9 : 0;
    }
    if (std::int8_t(precipitation) == 8) {
        if (protected_pitch()) return 0;
        const auto x = capacity();
        if (x > 15000) return 0;
        // The first draw's test and answer, then the second's: for a small club or a size above 7500 the tests are a multiple of 4, of 30, of 15
        // or of 3, as the listing's branches have them.
        if (x > 0x1d4c) {
            if (small()) {
                pool.advance(0x104343bc, hold);
                if (!pool.divisible(4)) return 5;
                pool.advance(0x10434410, hold);
                return pool.divisible(4) ? 6 : 0;
            }
            pool.advance(0x10434468, hold);
            if (pool.divisible(30)) return 6;
            pool.advance(0x104344cc, hold);
            return pool.divisible(15) ? 0 : 5;
        }
        if (small()) {
            pool.advance(0x10434544, hold);
            if (pool.divisible(30)) return 6;
            pool.advance(0x104345a8, hold);
            return pool.divisible(15) ? 0 : 5;
        }
        pool.advance(0x10434610, hold);
        if (!pool.divisible(25)) return 5;
        pool.advance(0x10434670, hold);
        return pool.divisible(3) ? 0 : 6;
    }
    if (std::int8_t(precipitation) == 9) {
        const bool first = c.u8(bytes + result::sky) == 4;
        if (protected_pitch()) {
            // A protected pitch plays on nine in ten (a draw that is a multiple of 10 or 20 continues).
            pool.advance(first ? 0x104346f4 : 0x104348f4, hold);
            if (first ? !pool.divisible(10) : !pool.divisible(20)) return 0;
        }
        const auto x = capacity();
        if (x > 10000) {
            // Over 10000: a draw not a multiple of 20 (10 for the sky 4) is 5; then a multiple of 10 (4) is 6.
            pool.advance(first ? 0x10434768 : 0x10434968, hold);
            if (first ? !pool.divisible(20) : !pool.divisible(10)) return 5;
            pool.advance(first ? 0x104347c8 : 0x104349c8, hold);
            return pool.divisible(first ? 10 : 4) ? 6 : 0;
        }
        pool.advance(first ? 0x1043482c : 0x10434a20, hold);
        if (pool.divisible(50)) return 6;
        pool.advance(first ? 0x1043488c : 0x10434a80, hold);
        return pool.divisible(first ? 8 : 4) ? 0 : 5;
    }
    return 0;
}
}
