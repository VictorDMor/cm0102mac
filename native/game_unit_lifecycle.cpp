// GAME.CPP block `lifecycle`: the application's run, start-up and shut-down (0x10118ec0, 0x10118ef0, 0x10118fe0), the day loop
// (0x10119070), the daily schedule (0x10131070) and the pooled generator's draw (0x10119e90). Like the helpers, a routine that calls
// generated code keeps the original's frame and the non-volatile registers it holds at each call (Kept; tools/call_registers.py), and
// writes the volatile registers a later callee reads where the original writes them (tools/call_arguments.py masks against
// tools/call_registers.py's definitions). The callees are called through the dispatcher (invoke) with the address after the
// original's `bl`; the unit's own rewritten routines are called directly. The stack contract (tools/stack_contract.py module
// GAME.CPP, ref-week and multi-week): 0x10119e90's prologue bytes are read by the import glue (0x10bf7bbc) and 0x10131070's saved
// r15, r17 and r19 by NATIONAL_TEAMS 0x102abbc0 (its 0x102abc30/0x102abc84/0x102abcd8 read the three stale bytes next to a date
// the DATE routine writes), so both build the original's frame (stmw, link register, back chain) and 0x10119070 holds r15, r17
// and r19 as the original does at its call.
#include "croatia_super_cup.hpp"
#include "game_unit_detail.hpp"
#include "inter_amer_cup_retirement.hpp"
#include <bit>

namespace cm::aot::game_unit {
namespace {
// The date struct the game keeps: halfword day +0 (signed), halfword year +2 (unsigned), byte +4.
namespace date_layout { inline constexpr std::uint32_t day = 0, year = 2, extra = 4; }

// `a` before `b`: the years (unsigned), then the days (signed). The compiler's xor/shift/and form of the day test is a signed `<`.
bool date_before(Cpu& c, std::uint32_t a, std::uint32_t b) {
    const auto year_a = c.u16(a + date_layout::year), year_b = c.u16(b + date_layout::year);
    if (year_a != year_b) return year_a < year_b;
    return sext16(c.u16(a + date_layout::day)) < sext16(c.u16(b + date_layout::day));
}
// `date` and `other` hold the same day and year.
bool date_equal(Cpu& c, std::uint32_t a, std::uint32_t b) {
    return c.u16(a + date_layout::year) == c.u16(b + date_layout::year) && sext16(c.u16(a + date_layout::day)) == sext16(c.u16(b + date_layout::day));
}

// divw by a nonzero constant or divisor, truncating, without the host's trap for INT_MIN / -1 (undefined on the PowerPC; the
// dividend here is a halfword plus the salt, or the limit times ten).
std::int32_t divide(std::int32_t dividend, std::int32_t divisor) { return std::int32_t(std::int64_t(dividend) / divisor); }
// The compiler's `sample % limit` (divw, mullw, subf) with the sign of the limit: the remainder, negated for a limit of 0 or below.
std::int32_t oriented_remainder(std::uint32_t sum, std::int32_t limit) {
    const auto quotient = divide(std::int32_t(sum), limit);
    const auto rest = sum - std::uint32_t(quotient) * std::uint32_t(limit);
    return std::int32_t(limit > 0 ? rest : 0u - rest);
}
}

std::uint32_t run_application(Cpu& c) {
    Frame frame(c, 0x10118ec0, 0x40, {});
    invoke(c, 0x107474a0, 0x10118ed4, {0});
    invoke(c, 0x10119530, 0x10118ed8);
    return 0;
}

std::uint32_t start_application(Cpu& c, std::uint32_t arguments) {
    // r29 the object being built, r30 the pool, r31 the argument buffer (TOC -0x7410).
    Kept k(c);
    Frame frame(c, 0x10118ef0, 0x50, {.first_gpr = 29});
    k[31] = c.toc(-0x7410);
    k[30] = c.toc(toc::pool);
    const auto call = [&](std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> args) {
        k.sync();
        return invoke(c, target, back, args);
    };
    call(0x1077dbf0, 0x10118f28, {k[31], arguments != 0 ? arguments : k[30]});
    call(0x10739640, 0x10118f30, {k[31]});
    k[29] = call(0x10773520, 0x10118f38, {0x150});
    if (k[29] != 0) call(0x1013f030, 0x10118f48, {k[29]});
    c.put32(c.toc(-0x7ac8), k[29]);
    k[29] = call(0x10773520, 0x10118f5c, {0x4f1a0});
    if (k[29] != 0) call(0x10140730, 0x10118f6c, {k[29]});
    c.put32(c.toc(-0x7414), k[29]);
    c.put8(c.toc(-0x7418), 1);
    if (k[31] != 0 && std::int8_t(c.u8(k[31])) != 0 && call(0x1077dda0, 0x10118fa0, {k[31], k[30] + 1}) == 0) c.put8(c.toc(-0x741c), 0);
    return 1;
}

void end_application(Cpu& c) {
    // r30 the hall of fame's cell, r31 the configuration's.
    Kept k(c);
    Frame frame(c, 0x10118fe0, 0x40, {.first_gpr = 30});
    k[31] = c.toc(-0x7ac8);
    k[30] = c.toc(-0x7414);
    const auto call = [&](std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> args) {
        k.sync();
        return invoke(c, target, back, args);
    };
    call(0x1034dea0, 0x10119004, {1});
    if (c.u32(k[30]) != 0) {
        if (c.u32(k[30]) != 0) call(0x107735a0, 0x10119020, {c.u32(k[30])});
        c.put32(k[30], 0);
    }
    if (c.u32(k[31]) != 0) {
        call(0x1013f4d0, 0x10119040, {c.u32(k[31]), 1});
        c.put32(k[31], 0);
    }
    c.put8(c.toc(-0x7418), 0);
}

void play_days(Cpu& c) {
    // r13 and r14 TOC slots, r15 the object built each day and then the human managers counted, r16 the person walked (the end of
    // the table after the loop), r17 the progress step, r18 the days to go, r19 the year the fixture manager last saw, r20-r31 TOC
    // slots; r31 the game date, r30 the target date. NATIONAL_TEAMS reads the r15, r17 and r19 that 0x10131070 saves at the call
    // below, so they are the original's there.
    Kept k(c);
    Frame frame(c, 0x10119070, 0xc0, {.first_gpr = 13});
    k[20] = c.toc(-0x7990);
    k[21] = c.toc(-0x79e8);
    k[22] = c.toc(-0x7a68);
    k[23] = c.toc(-0x7430);
    k[14] = c.toc(-0x7afc);
    k[13] = c.toc(-0x742c);
    k[24] = c.toc(-0x7ba0);
    k[25] = c.toc(-0x7bb8);
    k[26] = c.toc(toc::people_count);
    k[27] = c.toc(toc::fixture_queue);
    k[28] = c.toc(-0x79ec);
    k[29] = c.toc(toc::fixture_manager);
    k[30] = c.toc(-0x7a9c);
    k[31] = c.toc(toc::game_date);
    k[19] = 0;
    k[17] = 0;
    const auto date = k[31], target = k[30];
    const auto call = [&](std::uint32_t callee, std::uint32_t back, std::initializer_list<std::uint32_t> args = {}) {
        k.sync();
        return invoke(c, callee, back, args);
    };
    call(0x102d5b30, 0x101190cc, {0x100, 0});
    call(0x102d5b30, 0x101190d8, {0x1000, 0});
    call(0x102d5b30, 0x101190e4, {0x800, 0});
    call(0x102d5b30, 0x101190f0, {0x200, 0});
    // The days to go: the day difference plus 365 times the year difference.
    k[18] = std::uint32_t(sext16(c.u16(target + date_layout::day)) - sext16(c.u16(date + date_layout::day))) +
            (c.u16(target + date_layout::year) - c.u16(date + date_layout::year)) * 0x16d;
    c.set(6, std::uint32_t(sext16(c.u16(target + date_layout::day))));  // `lha r6,0(r30)`: the first fixture-manager call reads it
    while (date_before(c, date, target)) {
        if ((k[19] & 0xffff) != c.u16(date + date_layout::year)) {
            call(0x10488590, 0x1011913c, {c.u32(k[29]), c.u16(date + date_layout::year)});
            k[19] = c.u16(date + date_layout::year);
        }
        k[15] = call(0x10773520, 0x10119148, {0x3c});
        if (k[15] != 0) call(0x101cb060, 0x10119164, {k[15], date, std::uint32_t(sext8(c.u8(k[28])))});
        c.put32(k[27], k[15]);
        call(0x101cb9d0, 0x10119170, {c.u32(k[27])});
        call(0x10489280, 0x10119178, {c.u32(k[29])});
        call(0x103868c0, 0x10119188, {cell(c, -0x7b48), date});
        k.sync();
        enter(c, 0x10119190, {0});
        notify_competitions(c, 0);
        call(0x101cb780, 0x1011919c, {c.u32(k[27]), 1});
        c.put32(k[27], 0);
        call(0x10079050, 0x101191c0, {cell(c, -0x7b7c), date, std::uint32_t(sext8(c.u8(k[28]))), 1});
        if (c.u8(k[28]) == 2) {
            k[16] = cell(c, toc::people);
            for (k[15] = 0; std::int32_t(k[15]) < c.i32(k[26]); ++k[15], k[16] += person_row::size) {
                const auto result = call(0x100c6a10, 0x101191e8, {k[16], date});
                c.put16(k[16] + 0x5c, std::uint32_t(sext8(result)));
            }
            call(0x10433080, 0x10119210, {cell(c, -0x7aac)});
            call(0x10727890, 0x10119220, {k[25], c.toc(toc::pool) + 0xc});
            call(0x10743120, 0x10119238, {c.toc(toc::manager_screen), k[25], k[17], k[18], 0xffffffffu});
            ++k[17];
            call(0x100df2d0, 0x1011924c, {cell(c, -0x7aa4), date});
            call(0x10185410, 0x10119254, {c.u32(k[24])});
            call(0x104b3b60, 0x10119264, {cell(c, -0x7a48), 1});
            call(0x104364e0, 0x10119274, {cell(c, -0x7bb4), date});
            k.sync();
            enter(c, 0x1011927c, {1});
            notify_competitions(c, 1);
            call(0x1049d430, 0x1011928c, {cell(c, -0x7424), date});
            k.sync();
            enter(c, 0x10119290, {});
            run_daily_schedule(c);
            k.sync();
            enter(c, 0x10119294, {});
            update_ranking_history(c);
            call(0x102abbc0, 0x101192a4, {cell(c, -0x7a64), date});
            call(0x100fa6e0, 0x101192b4, {cell(c, -0x7ab8), date});
            call(0x102d15d0, 0x101192c0, {cell(c, -0x7428)});
            call(0x10196390, 0x101192cc, {cell(c, -0x79f0)});
            call(0x104af1d0, 0x101192d8, {c.u32(k[13]), date});
        }
        call(0x10013650, 0x101192e0, {c.u32(k[14])});
        c.put8(k[28], c.u8(k[28]) + 1);
        if (c.u8(k[28]) > 2) {
            c.put8(k[28], 0);
            const auto next = frame.at(0x60);
            call(0x10717890, 0x10119314, {next, date, 1});
            c.put16(date + date_layout::year, c.u16(next + date_layout::year));
            c.put16(date + date_layout::day, c.u16(next + date_layout::day));
            c.put8(date + date_layout::extra, c.u8(next + date_layout::extra));
            // The first milestone: once the date has passed the second date, the flag, the state and the notice (1); the second:
            // 25 days after it, the notice (0).
            if (std::int8_t(c.u8(k[23])) != 0 && std::int8_t(c.u8(k[22])) == 0 && date_before(c, k[21], date)) {
                c.put8(k[22], 1);
                c.put8(k[20], 5);
                call(0x100edaf0, 0x101193c4, {1});
            } else if (std::int8_t(c.u8(k[23])) != 0 && std::int8_t(c.u8(k[22])) == 0) {
                const auto later = frame.at(0x58);
                call(0x10717b20, 0x101193f4, {later, k[21], 0x19});
                if (date_equal(c, later, date)) call(0x100edaf0, 0x1011943c, {0});
            }
        }
        call(0x1076fe80, 0x10119440);
    }
    // The target is reached: the date one day on becomes the next day's, the state is 2 and the game screen opens.
    const auto after = frame.at(0x50);
    call(0x10717b20, 0x101194bc, {after, date, 1});
    const auto next_date = c.toc(-0x7434), state = c.toc(-0x7438);
    c.put16(next_date + date_layout::year, c.u16(after + date_layout::year));
    c.put16(next_date + date_layout::day, c.u16(after + date_layout::day));
    c.put8(next_date + date_layout::extra, c.u8(after + date_layout::extra));
    c.put8(state, 2);
    c.set(5, state);
    c.set(6, c.u8(after + date_layout::extra));
    call(0x103573c0, 0x101194fc, {c.u32(cell(c, -0x7b40) + 0x988)});
    call(0x102d5b30, 0x10119508, {0x203b, 0});
    call(0x101843d0, 0x10119510, {c.u32(k[24])});
}

void run_daily_schedule(Cpu& c) {
    // r13-r15, r18, r23-r30 TOC slots (r31 the game date, r24 the rows, r25 the date the last roll-over ran, r27 the cell of the
    // object that remembers it); r19 the progress step, r20 the number of steps due, r21 the row, r22 its index, r16 the item
    // of the row's list and r17 its index.
    Kept k(c);
    Frame frame(c, 0x10131070, 0x180, {.first_gpr = 13});
    k[23] = c.toc(-0x745c);
    k[24] = c.toc(-0x7b44);
    k[25] = c.toc(-0x5500);
    k[26] = c.toc(-0x7b3c);
    k[27] = c.toc(-0x7444);
    k[18] = c.toc(-0x7afc);
    k[15] = c.toc(-0x7ab8);
    k[28] = c.toc(-0x7aa4);
    k[29] = c.toc(toc::manager_screen);
    k[30] = c.toc(toc::people_count);
    k[14] = c.toc(toc::people);
    k[13] = c.toc(-0x7b48);
    k[31] = c.toc(toc::game_date);
    const auto date = k[31];
    const auto call = [&](std::uint32_t callee, std::uint32_t back, std::initializer_list<std::uint32_t> args = {}) {
        k.sync();
        return invoke(c, callee, back, args);
    };
    // `bl 0x10781320` with r12 the descriptor in the object's vtable at `slot`, as the import glue takes it; the glue's saved TOC
    // comes back from the caller's frame.
    const auto virtual_call = [&](std::uint32_t object, std::uint32_t slot, std::uint32_t back) {
        k.sync();
        c.set({{12, c.u32(c.u32(object) + slot)}, {3, object}});
        c.call(0x10781320, back);
        c.set(2, c.u32(c.sp() + 0x14));
        return c.r(3);
    };
    // The progress screen: shown when ten or more steps are due and the byte at r23 is set.
    const auto progress = [&](std::uint32_t step, std::uint32_t back) {
        if (std::int32_t(k[20]) >= 10 && std::int8_t(c.u8(k[23])) != 0) call(0x10743120, back, {k[29], frame.at(0x60), step, k[20], 0xffffffffu});
    };
    const auto text = frame.at(0x60);
    if (std::int8_t(c.u8(c.r(2) - 0x3954u)) == 0) {
        call(0x10715880, 0x101310c8, {k[25]});
        c.put8(c.r(2) - 0x3954u, 1);
    }
    k[20] = 0;
    for (k[22] = 0; std::int32_t(k[22]) < 0x22; ++k[22]) {
        k[21] = k[24] + k[22] * 0x4c;
        if (std::int32_t(c.u16(k[21] + 0x16)) == sext16(c.u16(date + date_layout::day))) {
            k[20] += 2;
        } else {
            const auto next = frame.at(0x58);
            call(0x10717890, 0x10131110, {next, date, 1});
            if (std::int32_t(c.u16(k[21] + 0x16)) == sext16(c.u16(next))) k[20] += 4;
        }
    }
    k[19] = 0;
    if (std::int32_t(k[20]) >= 10 && std::int8_t(c.u8(k[23])) != 0) {
        call(0x10727890, 0x10131158, {text, c.toc(toc::pool) + 0x21});
        progress(k[19], 0x10131170);
    }
    for (k[22] = 0; std::int32_t(k[22]) < 0x22; ++k[22]) {
        const auto row = k[21] = k[24] + k[22] * 0x4c;
        if (std::int32_t(c.u16(row + 0x16)) == sext16(c.u16(date + date_layout::day))) {
            const auto holder = c.u32(row);
            // A row with no holder, or a holder whose byte at +0x120 is set, moves both its dates on a step when the year differs.
            if ((holder == 0 || std::int8_t(c.u8(holder + 0x120)) != 0) && c.u16(row + 0x38) != c.u16(date + date_layout::year)) {
                const auto step = std::uint32_t(sext8(c.u8(row + 0x1c)));
                c.put16(row + 0x38, c.u16(row + 0x38) + step);
                c.put16(row + 0x48, c.u16(row + 0x48) + step);
                const auto first = frame.at(0x50);
                call(0x107156f0, 0x101311fc, {first, std::uint32_t(sext16(c.u16(row + 0x34))), c.u8(row + 0x36), c.u16(row + 0x38), std::uint32_t(sext16(c.u16(row + 0x3a)))});
                c.put16(row + 0x2e, c.u16(first + 2));
                c.put16(row + 0x2c, c.u16(first));
                c.put8(row + 0x30, c.u8(first + 4));
                const auto second = frame.at(0x48);
                call(0x107156f0, 0x1013122c, {second, std::uint32_t(sext16(c.u16(row + 0x44))), c.u8(row + 0x46), c.u16(row + 0x48), std::uint32_t(sext16(c.u16(row + 0x4a)))});
                c.put16(row + 0x3e, c.u16(second + 2));
                c.put16(row + 0x3c, c.u16(second));
                c.put8(row + 0x40, c.u8(second + 4));
                c.set(4, c.u16(second + 2));  // `lhz r4,0x4a(r1)`: the item loop's first question reads r4 as left here
            }
            if (k[22] == 3) {
                // The fourth row clears byte +0x6d of every person. r4 counts them.
                std::uint32_t person = c.u32(k[14]), counted = 0;
                for (; std::int32_t(counted) < c.i32(k[30]); ++counted, person += person_row::size) c.put8(person + 0x6d, 0);
                c.set(4, counted);
            }
            ++k[19];
            progress(k[19], 0x101312a4);
            k.sync();
            croatia_super_cup::before_rollover(c.s, k[21]);
            for (k[17] = 0; std::int32_t(k[17]) < c.i32(row + 0xc); ++k[17]) {
                k[16] = c.u32(c.u32(row + 0x10) + k[17] * 4);
                // The generated reference's two retirements (0x101312b8): the Inter-American Cup and the Croatian Super Cup are passed over.
                k.sync();
                if (inter_amer_cup_retired_object(c.s, k[16]) || croatia_super_cup::owns(c.s, k[16])) continue;
                if (k[16] == 0) continue;
                if (std::int8_t(virtual_call(k[16], 0x14, 0x101312d0)) == 0) continue;
                if (std::int8_t(virtual_call(k[16], 0x34, 0x101312ec)) != 0) continue;
                k.sync();
                enter(c, 0x10131300, {k[16]});
                run_competition_chain(c, k[16]);
                virtual_call(k[16], 0x10, 0x10131310);
                call(0x100df260, 0x10131320, {c.u32(k[28]), c.u32(k[16] + 4)});
                // The date the roll-over last ran for (r25) against today: equal, nothing more for this item.
                c.set(5, c.u32(date + 4));
                c.set(4, date_equal(c, date, k[25]) ? 1 : 0);
                if (c.r(4) != 0) continue;
                call(0x10370db0, 0x1013136c, {c.u32(k[27]), 1});
                k[16] = call(0x10773520, 0x10131374, {8});
                if (k[16] != 0) call(0x1036ff60, 0x10131388, {k[16], 0});
                c.set(4, c.u16(date + date_layout::year));
                c.put16(k[25] + date_layout::year, c.u16(date + date_layout::year));
                c.put16(k[25] + date_layout::day, c.u16(date + date_layout::day));
                c.put8(k[25] + date_layout::extra, c.u8(date + date_layout::extra));
                c.put32(k[27], k[16]);
            }
            k.sync();
            croatia_super_cup::after_rollover(c.s, k[21]);
            ++k[19];
            progress(k[19], 0x101313e4);
        } else {
            const auto next = frame.at(0x40);
            call(0x10717890, 0x101313fc, {next, date, 1});
            if (std::int32_t(c.u16(row + 0x16)) == sext16(c.u16(next))) {
                call(0x10011bd0, 0x10131418, {c.u32(k[18]), row});
                ++k[19];
                progress(k[19], 0x10131448);
                call(0x10302b20, 0x10131454, {c.u32(k[26]), row});
                ++k[19];
                progress(k[19], 0x10131484);
                call(0x100fcfd0, 0x10131490, {c.u32(k[15]), row});
                ++k[19];
                progress(k[19], 0x101314c0);
                call(0x103861e0, 0x101314cc, {c.u32(k[13]), row});
                ++k[19];
                progress(k[19], 0x101314fc);
            }
        }
    }
}

std::int32_t pooled_draw(Cpu& c, std::int32_t limit) {
    Frame frame(c, 0x10119e90, 0x80, {.first_gpr = 23});
    if (limit == 0) {
        c.set(3, 0);
        return 0;
    }
    const auto cursor_cell = c.toc(toc::rng_cursor), salt_cell = c.toc(toc::rng_salt);
    // The next sample: the cursor moves two bytes on; past the pool's last sample it returns to the first and the salt is drawn
    // afresh (0x1077b770, called with the registers r24-r31 as the original holds them).
    const auto advance = [&](std::uint32_t back, std::uint32_t held_r30) {
        const auto next = c.u32(cursor_cell) + 2;
        c.put32(cursor_cell, next);
        if (next > cell(c, toc::rng_end)) {
            c.put32(cursor_cell, c.toc(toc::rng_start));
            c.set({{24, c.toc(toc::constants)}, {25, salt_cell}, {26, c.toc(toc::rng_start)}, {27, c.toc(toc::rng_end)}, {28, cursor_cell}, {29, std::uint32_t(limit)}, {30, held_r30}});
            c.put32(salt_cell, invoke(c, 0x1077b770, back) & 0xffff);
        }
    };
    // The sample under the cursor plus the salt.
    const auto sample = [&] { return c.u16(c.u32(cursor_cell)) + c.u32(salt_cell); };
    advance(0x10119ee4, c.r(30));
    if (limit >= -0xffff && limit <= 0xffff) {
        const auto result = oriented_remainder(sample(), limit);
        c.set(3, std::uint32_t(result));
        return result;
    }
    // Beyond one draw: the first sample (taken modulo 0xffff) scales limit / 0xffff through a double, and a second draw below
    // limit * 10 / 0xffff (the product wraps in a word) contributes a tenth of itself, rounded; the sum stays below the limit. The
    // second draw's own range is at most 0x8000 in magnitude (|limit * 10| <= 2^31), so it is always one draw: the original's
    // deeper levels of the same step (inlined for ranges beyond 0xffff) cannot run.
    Fpu fp(c);
    const auto constants = c.toc(toc::constants);
    const auto from_signed = [&](std::int32_t value) {
        return fp.fsub(std::bit_cast<double>(std::uint64_t(0x43300000) << 32 | (std::uint32_t(value) ^ 0x80000000u)), c.f64(constants + 8));
    };
    const auto first = sample();
    const auto first_sample = c.u16(c.u32(cursor_cell));
    const auto first_quotient = divide(std::int32_t(first), 0xffff);
    const auto taken = first - std::uint32_t(first_quotient) * 0xffff;
    const auto scale = fp.fdiv(from_signed(limit), c.f64(constants));
    const auto scaled = std::uint32_t(fp.fctiwz(0, fp.fmul(scale, from_signed(std::int32_t(taken)))));
    const auto second_limit = divide(std::int32_t(std::uint32_t(limit) * 10), 0xffff);
    // r5-r8 as the first level leaves them (a second draw's refill call replaces them).
    c.set({{5, 0xffff}, {6, std::int32_t(first) < 0 ? 1u : 0u}, {7, first}, {8, first_sample}});
    std::int32_t second = 0;
    if (second_limit != 0) {
        advance(0x10119fe4, scaled);
        const auto drawn = sample();
        second = oriented_remainder(drawn, second_limit);
        c.set({{5, std::uint32_t(second_limit)}, {6, drawn}});
    }
    // (second + 5) / 10, truncated: the high word of the product with 0x66666667, shifted by 2, plus its sign bit (r4).
    const auto shifted = std::int32_t((std::int64_t(0x66666667) * std::int32_t(std::uint32_t(second) + 5)) >> 32) >> 2;
    const auto sign = std::uint32_t(shifted) >> 31;
    auto result = std::int32_t(scaled + std::uint32_t(shifted) + sign);
    if (result > std::int32_t(std::uint32_t(limit) - 1)) result = std::int32_t(std::uint32_t(limit) - 1);
    c.set({{3, std::uint32_t(result)}, {4, sign}});
    return result;
}
}
