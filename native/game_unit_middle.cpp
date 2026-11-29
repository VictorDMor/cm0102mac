// GAME.CPP block `middle`: the game driver (0x10119530) and the three passes over clubs and people that draw from the pooled generator
// (0x1011aa60, 0x1011b920, 0x1013cd10). Like the other blocks, a routine that calls generated code keeps the original's frame and the
// non-volatile registers it holds at each call (Kept; tools/call_registers.py), and writes the volatile registers a later callee reads where the
// original writes them (tools/call_arguments.py masks against tools/call_registers.py's definitions). The callees are called through the dispatcher
// (invoke) with the address after the original's `bl`; the unit's own rewritten routines are called directly. The stack contract (tools/stack_contract.py
// module GAME.CPP, ref-week and multi-week): NATIONAL_TEAMS 0x102abbc0 reads the r15/r17/r19 that 0x10131070's stmw saved, and HOST_COUNTRY 0x1049d430 and
// the import glue read bytes 0x1011c330's prologue left, so the driver calls all of them with its own stack pointer and holds r15, r17 and r19 as the
// original does at the call of 0x10131070; 0x1011b920 builds the original's frame (it lies between 0x1011c330 and HOST_COUNTRY).
//
// The pooled generator's draws are inlined at the original's call sites: the cursor moves two bytes (past the end it returns to the start and the salt is
// drawn afresh, 0x1077b770, called with the registers held there), the sample plus the salt is taken as a remainder of the limit. Where the limit is a
// sign-extended byte (or the quotient of one) the original's large arm cannot run: only 0x1011b920's first limit and 0x1013cd10's window are words, and
// they take the large arm through the draw 0x10119e90 itself (pooled_draw, called directly) for the second level.
#include "aot_runtime.hpp"
#include "game_unit_detail.hpp"
#include "holiday_return.hpp"
#include <bit>

namespace cm::aot::game_unit {
namespace {
// divw as the generated code has it (aot_runtime.hpp's divide_signed): a zero divisor faults, INT_MIN / -1 wraps.
std::int32_t divide(std::int32_t dividend, std::int32_t divisor) {
    return std::int32_t(std::uint32_t(divide_signed<4>(std::uint32_t(dividend), std::uint32_t(divisor))));
}
// The compiler's `sample % limit` (divw, mullw, subf) with the sign of the limit: the remainder, negated for a limit below zero. The limit is not 0.
std::int32_t oriented_remainder(std::int32_t sum, std::int32_t limit) {
    const auto rest = std::int32_t(std::uint32_t(sum) - std::uint32_t(divide(sum, limit)) * std::uint32_t(limit));
    return limit > 0 ? rest : std::int32_t(0u - std::uint32_t(rest));
}

// The pooled generator's cells as a routine holds them in registers: the salt's cell, the first sample's address, the cell of the last sample's
// address and the cell of the cursor.
struct Pool { std::uint32_t salt, start, end, cursor; };
// The next sample plus the salt: the cursor moves two bytes on; past the pool's last sample it returns to the first and the salt is drawn afresh
// (0x1077b770, whose return address in the original is `refill_back`).
std::int32_t next_sample(Cpu& c, Kept& k, const Pool& pool, std::uint32_t refill_back) {
    const auto end = c.u32(pool.end);
    const auto next = c.u32(pool.cursor) + 2;
    c.put32(pool.cursor, next);
    if (next > end) {
        c.put32(pool.cursor, pool.start);
        k.sync();
        c.put32(pool.salt, invoke(c, 0x1077b770, refill_back) & 0xffff);
    }
    return std::int32_t(c.u16(c.u32(pool.cursor)) + c.u32(pool.salt));
}
// The draw below a limit that is not 0 and not beyond +-0xffff.
std::int32_t draw_small(Cpu& c, Kept& k, const Pool& pool, std::int32_t limit, std::uint32_t refill_back) {
    return oriented_remainder(next_sample(c, k, pool, refill_back), limit);
}
// The draw below a limit that is not 0 and may be beyond +-0xffff (a word): the inlined first level of the original, whose second level is the draw
// 0x10119e90 called at `call_back` (r3 = limit * 10 / 0xffff, wrapped in a word). The register `result` of the routine holds the first level's quotient
// at that call. `constants` is the register that holds the unit's table of doubles.
std::int32_t draw_word(Cpu& c, Kept& k, const Pool& pool, std::int32_t limit, unsigned result, std::uint32_t constants, std::uint32_t refill_back,
                       std::uint32_t call_back) {
    const auto first = next_sample(c, k, pool, refill_back);
    if (limit >= -0xffff && limit <= 0xffff) return oriented_remainder(first, limit);
    Fpu fp(c);
    const auto from_signed = [&](std::int32_t value) {
        return fp.fsub(std::bit_cast<double>(std::uint64_t(0x43300000) << 32 | (std::uint32_t(value) ^ 0x80000000u)), c.f64(constants + 8));
    };
    const auto taken = std::int32_t(std::uint32_t(first) - std::uint32_t(divide(first, 0xffff)) * 0xffffu);
    const auto scale = fp.fdiv(from_signed(limit), c.f64(constants));
    const auto scaled = std::uint32_t(fp.fctiwz(0, fp.fmul(scale, from_signed(taken))));
    const auto second_limit = divide(std::int32_t(std::uint32_t(limit) * 10), 0xffff);
    k[result] = scaled;
    k.sync();
    enter(c, call_back, {std::uint32_t(second_limit)});
    const auto second = pooled_draw(c, second_limit);
    auto value = std::int32_t(scaled + std::uint32_t(divide(second + 5, 10)));
    if (value > std::int32_t(std::uint32_t(limit) - 1)) value = std::int32_t(std::uint32_t(limit) - 1);
    return value;
}
}

void run_game_loop(Cpu& c) {
    // r13 the people count's cell, r14 the TOC -0x765c cell (the club id list), r15 the human object's loop counter, then the object built each pass, the
    // people walked (the end of the table after the loop) and the first human competition's club; r16 the people counted, r17 the club pointer and r18 its id,
    // r19 the parity draw, r20 the human managers' object (+0x988); r21-r30 TOC slots, r31 the game date. NATIONAL_TEAMS reads the r15, r17 and r19 that
    // 0x10131070 saves at the call below.
    Kept k(c);
    Frame frame(c, 0x10119530, 0xc0, {.first_gpr = 13});
    k[21] = c.toc(toc::club_count);
    k[22] = c.toc(-0x7a0c);
    k[23] = c.toc(toc::clubs);
    k[14] = c.toc(-0x765c);
    k[24] = c.toc(toc::rng_salt);
    k[25] = c.toc(toc::rng_start);
    k[26] = c.toc(toc::rng_end);
    k[27] = c.toc(toc::rng_cursor);
    k[28] = c.toc(toc::humans);
    k[15] = c.toc(-0x54f0);
    k[29] = c.toc(toc::manager_screen);
    k[13] = c.toc(toc::people_count);
    k[30] = c.toc(-0x79ec);
    k[31] = c.toc(toc::game_date);
    const auto date = k[31], phase = k[30];
    const Pool pool{k[24], k[25], k[26], k[27]};
    const auto call = [&](std::uint32_t callee, std::uint32_t back, std::initializer_list<std::uint32_t> args = {}) {
        k.sync();
        return invoke(c, callee, back, args);
    };
    // `bl` to a routine of this unit written in C++, called directly: the link register and the arguments.
    const auto direct = [&](std::uint32_t back, std::initializer_list<std::uint32_t> args = {}) {
        k.sync();
        enter(c, back, args);
    };
    const auto buffer = c.toc(-0x7bb8);
    c.put16(frame.at(0x68), 0);
    call(0x10715880, 0x10119588, {frame.at(0x60)});
    c.put32(k[29] + 0x2580f8, k[15]);
    direct(0x10119590);
    show_splash(c);
    c.put8(k[29] + 0x12d5a0, 1);
    if (sext8(call(0x103342b0, 0x101195a4)) == 0) {
        call(0x1034dea0, 0x101195b4, {1});
        return;
    }
    c.put16(frame.at(0x62), c.u16(date + date_layout::year));
    c.put16(frame.at(0x60), c.u16(date + date_layout::day));
    c.put8(frame.at(0x64), c.u8(date + date_layout::extra));
    if (sext8(c.u8(c.toc(-0x743c))) != 0) {
        direct(0x101195e4);
        announce_human_competitions(c);
    }
    call(0x10747080, 0x101195e8);
    for (;;) {
        // The fixture manager learns each new year.
        if (c.u16(frame.at(0x68)) != c.u16(date + date_layout::year)) {
            call(0x10488590, 0x1011960c, {cell(c, toc::fixture_manager), c.u16(date + date_layout::year)});
            c.put16(frame.at(0x68), c.u16(date + date_layout::year));
        }
        // The human managers' screen requests: while the object has any, every manager with a request is shown (r15 the manager) and the screens run.
        if (c.u32(k[28]) != 0) {
            while (c.i32(c.u32(k[28]) + 8) > 0) {
                for (k[15] = 0; sext16(k[15]) < 0x10; ++k[15]) {
                    if (sext16(c.u16(k[29] + std::uint32_t(sext16(k[15])) * 2 + 0x2c38)) > 0) {
                        c.put16(k[29] + 0x2c58, k[15]);
                        call(0x10338a90, 0x1011964c);
                    }
                }
                call(0x1073c730, 0x10119664, {k[29]});
            }
        }
        // The day's fixture queue: built, run, notified and dropped.
        k[15] = call(0x10773520, 0x1011967c, {0x3c});
        if (k[15] != 0) call(0x101cb060, 0x10119698, {k[15], date, std::uint32_t(sext8(c.u8(phase)))});
        c.put32(c.toc(toc::fixture_queue), k[15]);
        call(0x101cb8d0, 0x101196ac, {cell(c, toc::fixture_queue)});
        call(0x101cb9d0, 0x101196b8, {cell(c, toc::fixture_queue)});
        direct(0x101196c0, {0});
        notify_competitions(c, 0);
        call(0x103868c0, 0x101196d0, {cell(c, -0x7b48), date});
        call(0x101cb8d0, 0x101196dc, {cell(c, toc::fixture_queue)});
        call(0x101cb780, 0x101196ec, {cell(c, toc::fixture_queue), 1});
        // The last pass's date and phase (the words at TOC -0x7434 and -0x7438), against this pass's.
        const auto last = c.toc(-0x7434);
        c.put32(c.toc(toc::fixture_queue), 0);
        const bool same_date = c.u16(last + date_layout::year) == c.u16(date + date_layout::year) &&
                               sext16(c.u16(last + date_layout::day)) == sext16(c.u16(date + date_layout::day));
        // The comparison's leftovers (`li r7,0`, `li r5,0/1`, `lwz r6,4(r3)`), which the callees after it read as they are.
        c.set({{5, same_date ? 1u : 0u}, {6, c.u32(last + 4)}, {7, 0}});
        if (!(same_date && c.u8(phase) == c.u8(c.toc(-0x7438)))) {
            k[15] = cell(c, toc::people);
            for (k[16] = 0; std::int32_t(k[16]) < c.i32(k[13]); ++k[16], k[15] += person_row::size) {
                const auto state = call(0x100c6a10, 0x10119778, {k[15], date});
                c.put16(k[15] + 0x5c, std::uint32_t(sext8(state)));
            }
            call(0x103ea840, 0x101197ac, {cell(c, -0x7b40), date, std::uint32_t(sext8(c.u8(phase)))});
            call(0x10079050, 0x101197c8, {cell(c, toc::contract_manager), date, std::uint32_t(sext8(c.u8(phase))), 1});
            if (c.u8(phase) == 2) {
                call(0x10700400, 0x101197e0, {cell(c, -0x7440)});
                if (sext16(call(0x10715b20, 0x101197e8, {date})) == 1) {
                    direct(0x101197f8);
                    rescale_club_reputations(c);
                }
                direct(0x101197fc);
                review_club_squads(c);
                call(0x10433080, 0x10119808, {cell(c, -0x7aac)});
                call(0x10185410, 0x10119814, {cell(c, -0x7ba0)});
                call(0x100df2d0, 0x10119824, {cell(c, -0x7aa4), date});
                call(0x104b3b60, 0x10119834, {cell(c, -0x7a48), 1});
                call(0x104364e0, 0x10119844, {cell(c, -0x7bb4), date});
                direct(0x1011984c, {1});
                notify_competitions(c, 1);
                call(0x1011c330, 0x10119850);
                direct(0x10119854);
                shift_squad_attitudes(c);
                call(0x1049d430, 0x10119864, {cell(c, -0x7424), date});
                direct(0x10119868);
                run_daily_schedule(c);
                direct(0x1011986c);
                update_ranking_history(c);
                call(0x102abbc0, 0x1011987c, {cell(c, -0x7a64), date});
                if (sext16(c.u16(date + date_layout::day)) % 30 == 0) call(0x103568e0, 0x101198bc, {c.u32(cell(c, -0x7b40) + 0x988), 0});
                call(0x10357d30, 0x101198cc, {c.u32(cell(c, -0x7b40) + 0x988)});
                call(0x100fa6e0, 0x101198dc, {cell(c, -0x7ab8), date});
                k[15] = cell(c, -0x7b28);
                call(0x102d8920, 0x101198ec, {k[15]});
                call(0x102dabb0, 0x101198f4, {k[15]});
                call(0x103d0950, 0x10119904, {cell(c, -0x7a7c), date});
                direct(0x1011990c, {std::uint32_t(sext16(c.u16(date + date_layout::day)))});
                if (is_marker_value(c, std::int16_t(c.u16(date + date_layout::day)))) call(0x102d86c0, 0x10119920, {cell(c, -0x7b28)});
                call(0x100cae30, 0x10119928, {0});
                call(0x102d15d0, 0x10119934, {cell(c, -0x7428)});
                call(0x10370e10, 0x10119940, {cell(c, -0x7444)});
                call(0x10196390, 0x1011994c, {cell(c, -0x79f0)});
                call(0x104af1d0, 0x1011995c, {cell(c, -0x742c), date});
                call(0x10004070, 0x10119968, {cell(c, -0x7b24)});
                call(0x1070c510, 0x10119974, {cell(c, -0x7484)});
                call(0x10109e20, 0x10119980, {cell(c, -0x7ba4)});
                call(0x1013d7a0, 0x10119984);
                direct(0x10119988);
                review_player_window(c);
                if (sext8(c.u8(c.toc(-0x797c))) != 0 && cell(c, -0x7978) != 0) call(0x106fd990, 0x101199b4, {cell(c, -0x7978)});
                // The milestone dates (as in the day loop 0x10119070): once the date has passed the second date, the flag, the state and the notice (1);
                // 25 days after it, the notice (0).
                const auto second = c.toc(-0x79e8), notice = c.toc(-0x7430), raised = c.toc(-0x7a68), state = c.toc(-0x7990);
                if (sext8(c.u8(notice)) != 0 && sext8(c.u8(raised)) == 0 && date_before(c, second, date)) {
                    c.put8(raised, 1);
                    c.put8(state, 5);
                    call(0x100edaf0, 0x10119a64, {1});
                } else if (sext8(c.u8(notice)) != 0 && sext8(c.u8(raised)) == 0) {
                    const auto later = frame.at(0x58);
                    call(0x10717b20, 0x10119a9c, {later, second, 0x19});
                    if (date_equal(c, later, date)) call(0x100edaf0, 0x10119ae4, {0});
                }
            }
            call(0x10013650, 0x10119af0, {cell(c, -0x7afc)});
            call(0x10311230, 0x10119afc, {cell(c, -0x7b1c)});
            c.put16(last + date_layout::year, c.u16(date + date_layout::year));
            c.put16(last + date_layout::day, c.u16(date + date_layout::day));
            c.put8(last + date_layout::extra, c.u8(date + date_layout::extra));
            c.put8(c.toc(-0x7438), c.u8(phase));
        }
        // The human managers' news, reviewed until nothing more is asked of the screen.
        // Each call enters 0x1011b330, whose generated page entry runs the holiday-return hook first (HOLIDAY_RETURN_HOOKS:
        // a holiday ends on its chosen date). The C++ call skips that entry, so the hook runs here, once per call.
        do {
            direct(0x10119b34, {frame.at(0x60)});
            holiday_return::slot(c.s);
        } while (sext8(review_human_news(c, frame.at(0x60))) != 0);
        c.put8(phase, c.u8(phase) + 1);
        if (c.u8(phase) > 2) {
            c.put8(phase, 0);
            const auto next = frame.at(0x50);
            call(0x10717890, 0x10119b70, {next, date, 1});
            c.put16(date + date_layout::year, c.u16(next + date_layout::year));
            c.put16(date + date_layout::day, c.u16(next + date_layout::day));
            c.put8(date + date_layout::extra, c.u8(next + date_layout::extra));
        }
        // On the first phase of a day, when the byte at TOC -0x7448 is set: the monthly pass over the clubs' states. One draw's parity (r19), then for each
        // club of the id list with a competition link its statistics row's age (+9, up to 200) and the review of its state with draws below 70 and 5.
        if (sext8(c.u8(c.toc(-0x7448))) != 0 && c.u8(phase) == 0) {
            k[20] = c.u32(cell(c, -0x7b40) + 0x988);
            const auto sample = next_sample(c, k, pool, 0x10119bd0);
            k[15] = 0;
            k[19] = std::uint32_t(sample % 2);
            for (; std::int32_t(k[15]) < c.i32(k[21]); ++k[15]) {
                k[18] = c.u32(c.u32(k[14]) + k[15] * 4);
                k[17] = c.u32(k[23]) + k[18] * 0x248;
                if (c.u32(k[17] + 0x2c) == 0) continue;
                k[16] = c.u32(k[20] + 0xdc) + k[18] * 0xc;
                if (c.u8(k[16] + 9) < 200) c.put8(k[16] + 9, c.u8(k[16] + 9) + 1);
                const auto human = call(0x103660b0, 0x10119c60, {k[20], k[17], 0xffffffffu});
                if (sext8(human) == 0 && c.u8(k[16] + 4) == 2) {
                    call(0x10357cb0, 0x10119c80, {k[20], k[17]});
                } else {
                    const auto first = next_sample(c, k, pool, 0x10119ca4);
                    if (std::int32_t(c.u8(k[16] + 9)) > first % 70 + 0x1e) {
                        const auto second = next_sample(c, k, pool, 0x10119d10);
                        if (second % 5 == 0) call(0x10357cb0, 0x10119d58, {k[20], k[17]});
                    }
                }
                if (sext8(c.u8(c.u32(k[17] + 0x2c) + 0x120)) == 0) {
                    if (sext16(c.u16(k[17] + 0x1ec)) > 0x186a || std::int32_t(k[18] + k[19]) % 7 == 0) call(0x1036d6e0, 0x10119dac, {k[20], k[17]});
                } else if (c.u32(k[17] + 0x30) == 0 || c.i32(c.u32(k[17] + 0x30)) == c.i32(k[22])) {
                    if (std::int32_t(k[18] + k[19]) % 7 == 0) call(0x1036d6e0, 0x10119e18, {k[20], k[17]});
                } else {
                    call(0x1036d6e0, 0x10119ddc, {k[20], k[17]});
                }
            }
            call(0x10698f50, 0x10119e34, {cell(c, -0x7b94)});
            call(0x1069e480, 0x10119e40, {cell(c, -0x7b94)});
        }
        call(0x10716eb0, 0x10119e54, {date, buffer, 2000, c.u8(phase)});
        call(0x10743120, 0x10119e6c, {k[29], buffer, 0xffffffffu, 0, 0xffffffffu});
        call(0x1076fe80, 0x10119e70);
    }
}

void review_club_squads(Cpu& c) {
    // r13-r14 and r24-r30 the pool and TOC slots (r24 the cell of the contract record looked at, r25 the clubs' state rows, r26 the unit's doubles, r27 the
    // clubs' cell, r30 the contract manager's cell), r15 the player's contract record (or the statistics row's second mark), r16 the first mark and then the
    // slot, r17 the count of qualifying players, r18 and r19 the statistics row's words +0x1c and +0x30, r20 the club's index, r21 the club row, r22 the person
    // (then the person's byte), r23 the draw's result, r31 the game date.
    Kept k(c);
    Frame frame(c, 0x1011aa60, 0xa0, {.first_gpr = 13});
    k[31] = c.toc(toc::game_date);
    k[24] = c.toc(-0x7b78);
    k[25] = c.toc(-0x7984);
    k[19] = 0;
    k[26] = c.toc(toc::constants);
    k[18] = 0;
    k[27] = c.toc(toc::clubs);
    k[17] = 0;
    k[28] = c.toc(toc::rng_salt);
    k[14] = c.toc(toc::rng_start);
    k[13] = c.toc(toc::rng_end);
    k[29] = c.toc(toc::rng_cursor);
    k[30] = c.toc(toc::contract_manager);
    const auto date = k[31], constants = k[26];
    const Pool pool{k[28], k[14], k[13], k[29]};
    if (sext16(c.u16(date + date_layout::day)) % 7 != 0) return;
    const auto call = [&](std::uint32_t callee, std::uint32_t back, std::initializer_list<std::uint32_t> args = {}) {
        k.sync();
        return invoke(c, callee, back, args);
    };
    Fpu fp(c);
    const auto from_signed = [&](std::int32_t value) {
        return fp.fsub(std::bit_cast<double>(std::uint64_t(0x43300000) << 32 | (std::uint32_t(value) ^ 0x80000000u)), c.f64(constants + 8));
    };
    // The club's row of the statistics table (8 bytes by club id): +4 the signed byte, +5 the count.
    const auto state_row = [&](std::uint32_t id) { return c.u32(k[25]) + id * 8; };
    const auto flags_kind = [&](std::uint32_t contract) { return c.u8(contract + 0x60) & 0xf; };
    const auto flagged = [&](std::uint32_t contract) { return (c.u32(contract + 0x50) & 0x10000000) != 0; };
    k[21] = c.u32(k[27]);
    for (k[20] = 0; std::int32_t(k[20]) < c.i32(c.toc(toc::club_count)); ++k[20], k[21] += 0x248) {
        const auto club = k[21];
        if (sext8(call(0x100c7d00, 0x1011aae4, {club})) != 0) continue;
        const auto squad = c.u32(club + 0x2c);
        if (squad == 0 || c.u32(squad + 0x74) == 0) continue;
        const auto link = c.u32(club + 0x30);
        const auto objects = cell(c, toc::competitions);
        if (!(link != 0 && c.u32(objects + c.u32(link) * 4) != 0) && sext16(c.u16(club + 0x1ec)) < 0x1194) continue;
        // The club's squad need: a signed byte from the statistics row's marks, the competition's size and the club's reputation.
        bool computed = false;
        if (link != 0 && c.u32(objects + c.u32(link) * 4) != 0 && c.u32(c.u32(objects + c.u32(link) * 4) + 8) != 0) {
            const auto object = c.u32(objects + c.u32(link) * 4);
            const auto row = call(0x10459b50, 0x1011abb4, {c.u32(object + 8), club, link});
            if (row != 0 && c.u8(row + 4) > 8) {
                computed = true;
                k[15] = std::uint32_t(sext8(c.u8(row + 0x76)));
                k[16] = std::uint32_t(sext8(c.u8(row + 0x75)));
                k[19] = c.u32(row + 0x30);
                k[18] = c.u32(row + 0x1c);
                const auto size = sext16(c.u16(object + 0x3e));
                double scale = size > 0 ? fp.fdiv(c.f64(constants + 0x10), from_signed(size)) : c.f64(constants + 0x18);
                const auto limit = sext16(c.u16(link + 0x18));
                const auto reputation = sext16(c.u16(club + 0x1ec));
                if (limit >= 10 && reputation > limit * 500) {
                    // pow(scale * (3 + (reputation - 5000) / c4 + (reputation - limit * 500) / c4), c5), the doubles of the unit's table.
                    const auto fifth = fp.fdiv(from_signed(reputation - 5000), c.f64(constants + 0x20));
                    const auto above = from_signed(reputation - limit * 500);
                    const auto sum = fp.fadd(c.f64(constants + 0x18), fifth);
                    const auto tail = fp.fdiv(above, c.f64(constants + 0x20));
                    const auto factor = fp.fadd(sum, tail);
                    c.set_f(1, fp.fmul(scale, factor));
                    c.set_f(2, c.f64(constants + 0x28));
                    k.sync();
                    invoke(c, 0x10780fc0, 0x1011acf0);
                    c.set(2, c.u32(c.sp() + 0x14));
                    scale = c.f(1);
                }
                const auto difference = sext8(k[16]) - sext8(k[15]);
                const auto low = std::uint32_t(fp.fctiwz(0, fp.fmul(scale, from_signed(difference))));
                c.put8(state_row(k[20]) + 4, low);
                if (sext8(k[15]) < 3) {
                    if (sext8(c.u8(state_row(k[20]) + 4)) < -1) c.put8(state_row(k[20]) + 4, 0xff);
                } else {
                    // The competition object's virtual query at +0xa0, through the import glue (r4 the link, r5 the high word of the conversion).
                    k.sync();
                    c.set({{12, c.u32(c.u32(object) + 0xa0)}, {3, object}, {4, link}, {5, 0x43300000}});
                    c.call(0x10781320, 0x1011ada0);
                    c.set(2, c.u32(c.sp() + 0x14));
                    if (sext8(c.r(3)) != 0 && sext8(k[15]) < 5 && sext8(c.u8(state_row(k[20]) + 4)) < -1) c.put8(state_row(k[20]) + 4, 0xff);
                }
            }
        }
        if (!computed) c.put8(state_row(k[20]) + 4, 0);
        c.put8(state_row(k[20]) + 5, 0);
        // The club's squad: each person in the 50 slots.
        for (k[16] = 0; std::int32_t(k[16]) < 0x32; ++k[16]) {
            k[22] = c.u32(club + 0x98 + k[16] * 4);
            if (k[22] == 0 || c.u32(k[22] + 0x14) == 0 || std::int32_t(c.u32(k[22])) >= c.i32(c.toc(toc::people_count))) continue;
            k[15] = call(0x10082f20, 0x1011ae7c, {c.u32(k[30]), k[22]});
            if (k[15] != 0 && c.u32(k[15] + 0x50) != 0) {
                const auto kind = flags_kind(k[15]);
                if (kind == 1 || kind == 2 || kind == 3 || sext16(c.u16(c.u32(k[22] + 0x14) + 0xc)) > 0x128e || sext8(c.u8(k[15] + 0x44)) > 0x41) {
                    const auto home = call(0x10082f20, 0x1011aeec, {c.u32(k[30]), k[22]});
                    c.put32(k[24], home);
                    const auto home_club = home != 0 ? c.u32(k[27]) + c.u32(home + 4) * 0x248 : 0;
                    if (c.u32(k[22] + 0x24) == home_club) {
                        const auto grade = call(0x1037fa70, 0x1011af28, {k[15]});
                        if (std::int32_t(grade) != 4 || sext8(c.u8(k[22] + 0x67)) < 10) c.put8(state_row(k[20]) + 5, c.u8(state_row(k[20]) + 5) + 1);
                    }
                }
            }
            if (club != 0 && c.u32(club + 0x90) != 0 && k[15] != 0) {
                const auto captain = c.u32(club + 0x90);
                if (std::int32_t(call(0x10718130, 0x1011af88, {date, c.u32(captain + 0x4c), c.u32(captain + 0x50)})) > 0x64 && std::int32_t(k[19]) > 1 &&
                    !flagged(k[15]) && std::int32_t(call(0x10718130, 0x1011afb4, {date, c.u32(k[22] + 0x4c), c.u32(k[22] + 0x50)})) > 0x1e &&
                    sext8(c.u8(state_row(c.u32(club)) + 4)) < -2 && (flags_kind(k[15]) == 1 || flags_kind(k[15]) == 2 || flags_kind(k[15]) == 3) &&
                    sext8(call(0x100d9520, 0x1011b018, {k[22], c.u32(club + 0x90)})) == 0 && sext8(c.u8(k[22] + 0x65)) < 0x12 &&
                    sext8(c.u8(k[22] + 0x65)) - std::int32_t(k[19]) < 5 && sext8(c.u8(k[22] + 0x63)) + std::int32_t(k[19]) > 0xf)
                    call(0x1037fa80, 0x1011b06c, {k[15], 0x10000000, 0});
            }
            if (k[15] == 0 || !flagged(k[15])) continue;
            bool clear = false;
            if (k[18] != 0) {
                clear = sext8(c.u8(k[22] + 0x65)) + std::int32_t(k[18]) > 0xf || std::int32_t(k[18]) > 2 || sext8(c.u8(state_row(c.u32(club)) + 4)) > 0;
                if (!clear) {
                    k[22] = std::uint32_t(sext8(c.u8(k[22] + 0x65)));
                    k[23] = k[22] == 0 ? 0 : std::uint32_t(draw_small(c, k, pool, std::int32_t(k[22]), 0x1011b0f4));
                    clear = std::int32_t(k[23]) > 5;
                }
            }
            if (clear) {
                call(0x1037f7d0, 0x1011b248, {k[15], 0x10000000});
                continue;
            }
            // The club's rating row lowered by five (held within 1 and 10,000).
            if (club != 0) {
                const auto rows = c.u32(cell(c, -0x79f0));
                const auto at = rows + c.u32(club) * 0x4c + 6;
                c.put16(at, std::uint32_t(sext16(c.u16(at)) - 5));
                const auto value = sext16(c.u16(at));
                c.put16(at, std::uint32_t(value < 1 ? 1 : value > 0x2710 ? 0x2710 : value));
            }
            ++k[17];
        }
    }
}

void shift_squad_attitudes(Cpu& c) {
    // r16 the players counted and then the draws' limit and result, r17 the end of the clubs' table, r18 the first draw, r19 the people count's cell, r20 the
    // contract byte and then the signed sum, r21 the contract manager's cell, r22 and r25 the weighted and plain sums of the players' attribute byte, r23-r24
    // and r29-r30 the pool, r26 the unit's doubles, r27 the club, r28 the slot, r31 the person.
    Kept k(c);
    Frame frame(c, 0x1011b920, 0x90, {.first_gpr = 16});
    k[26] = c.toc(toc::constants);
    k[29] = c.toc(toc::rng_salt);
    k[24] = c.toc(toc::rng_start);
    k[23] = c.toc(toc::rng_end);
    k[30] = c.toc(toc::rng_cursor);
    k[19] = c.toc(toc::people_count);
    k[21] = c.toc(toc::contract_manager);
    k[27] = cell(c, toc::clubs);
    k[17] = k[27] + std::uint32_t(c.i32(c.toc(toc::club_count))) * 0x248;
    const Pool pool{k[29], k[24], k[23], k[30]};
    const auto call = [&](std::uint32_t callee, std::uint32_t back, std::initializer_list<std::uint32_t> args = {}) {
        k.sync();
        return invoke(c, callee, back, args);
    };
    for (; k[27] < k[17]; k[27] += 0x248) {
        const auto club = k[27];
        if (sext8(call(0x100c7d00, 0x1011b974, {club})) != 0) continue;
        if (next_sample(c, k, pool, 0x1011b99c) % 7 != 0) continue;
        k[16] = 0;
        k[28] = 0;
        k[22] = 0;
        k[25] = 0;
        // The club's players (slots whose person is in the table, belongs to the club and has a record): their number, attribute sum and weighted sum.
        const auto belongs = [&](std::uint32_t person) {
            return person != 0 && std::int32_t(c.u32(person)) < c.i32(k[19]) && c.u32(person + 0x24) == club && c.u32(person + 0x14) != 0;
        };
        for (; std::int32_t(k[28]) < 0x32; ++k[28]) {
            k[31] = c.u32(club + 0x98 + k[28] * 4);
            if (!belongs(k[31])) continue;
            const auto contract = call(0x10082f90, 0x1011ba44, {c.u32(k[21]), k[31], club});
            if (contract == 0) continue;
            ++k[16];
            const auto attribute = sext8(c.u8(c.u32(k[31] + 0x14) + 0x2f));
            k[25] += std::uint32_t(attribute);
            k[22] += std::uint32_t(attribute) * std::uint32_t(sext8(c.u8(contract + 0x4c)));
        }
        if (std::int32_t(k[16]) < 0x10) k[25] += (0x10 - k[16]) * 10;
        for (k[28] = 0; std::int32_t(k[28]) < 0x32 && std::int32_t(k[25]) != 0; ++k[28]) {
            k[31] = c.u32(club + 0x98 + k[28] * 4);
            if (!belongs(k[31])) continue;
            const auto contract = call(0x10082f90, 0x1011baf8, {c.u32(k[21]), k[31], club});
            k[20] = contract == 0 ? 0 : c.u8(contract + 0x4c);
            // A draw below twice the weighted sum over the person's attribute and the sum (a word: the large arm exists), and one below a twelfth of the
            // contract byte; their signed sum as a byte is the shift's strength.
            k[16] = std::uint32_t(divide(std::int32_t(k[22] << 1), sext8(c.u8(c.u32(k[31] + 0x14) + 0x2f)) + std::int32_t(k[25])));
            if (std::int32_t(k[16]) == 0) k[18] = 0;
            else k[18] = std::uint32_t(draw_word(c, k, pool, std::int32_t(k[16]), 18, k[26], 0x1011bb50, 0x1011bc28));
            const auto twelfth = sext8(k[20]) / 12;
            k[16] = twelfth == 0 ? 0 : std::uint32_t(draw_small(c, k, pool, twelfth, 0x1011bcd4));
            k[20] = std::uint32_t(sext8(k[18] + k[16]));
            if (std::int32_t(k[20]) < 0) {
                k[16] = std::uint32_t(draw_small(c, k, pool, std::int32_t(k[20]), 0x1011bf28));
                if (std::int32_t(k[16]) < oriented_remainder(next_sample(c, k, pool, 0x1011c0a0), -5)) {
                    call(0x100d3570, 0x1011c0f4, {k[31], 0xffffffffu, 1});
                    continue;
                }
            }
            if (std::int32_t(k[20]) > 0) {
                k[16] = std::uint32_t(draw_small(c, k, pool, std::int32_t(k[20]), 0x1011c130));
                if (next_sample(c, k, pool, 0x1011c2a8) % 5 < std::int32_t(k[16])) call(0x100d3570, 0x1011c2f8, {k[31], 1, 1});
            }
        }
    }
}

void review_player_window(Cpu& c) {
    // r14-r26 and r28-r30 TOC slots and the pool (r23 the cell of the contract record looked at, r25 the pool's start, r24 its end's cell, r26 the cell of the
    // 0x10007a50 object, r29 the unit's doubles), r15 the window's first person and then the score and draws' result, r16 the draws' limit or result, r17-r22 slots
    // (r20 the club row, then the contract record, and the person's byte while the score is summed), r19 the window's length, r27 the person's index in the
    // window, r31 the person.
    Kept k(c);
    Frame frame(c, 0x1013cd10, 0xa0, {.first_gpr = 14});
    k[23] = c.toc(-0x7b78);
    k[29] = c.toc(toc::constants);
    k[18] = c.toc(toc::clubs);
    k[28] = c.toc(toc::rng_salt);
    k[25] = c.toc(toc::rng_start);
    k[24] = c.toc(toc::rng_end);
    k[30] = c.toc(toc::rng_cursor);
    k[26] = c.toc(-0x7b24);
    k[17] = c.toc(-0x7a7c);
    k[14] = c.toc(-0x7ba0);
    k[22] = c.toc(toc::contract_manager);
    k[21] = c.toc(toc::game_date);
    const Pool pool{k[28], k[25], k[24], k[30]};
    const auto call = [&](std::uint32_t callee, std::uint32_t back, std::initializer_list<std::uint32_t> args = {}) {
        k.sync();
        return invoke(c, callee, back, args);
    };
    const auto count = c.i32(c.toc(toc::people_count));
    k[19] = std::uint32_t(count / 250);
    k[16] = std::uint32_t(count) - (k[19] + 1);
    // The window starts at one draw below the people left after it: a word, so the large arm exists.
    if (std::int32_t(k[16]) == 0) k[15] = 0;
    else k[15] = std::uint32_t(draw_word(c, k, pool, std::int32_t(k[16]), 15, k[29], 0x1013cda8, 0x1013ce80));
    k[27] = 0;
    k[31] = cell(c, toc::people) + k[15] * person_row::size;
    // The draw below a signed byte (not 0), then the person is passed to 0x10007a50 when it comes out 0 (back: that call's return address).
    const auto unlist = [&](std::uint32_t back) { call(0x10007a50, back, {c.u32(k[26]), k[31]}); };
    for (; std::int32_t(k[27]) < std::int32_t(k[19]); ++k[27], k[31] += person_row::size) {
        const auto person = k[31];
        if (c.u32(person + 0x14) == 0 || c.u8(person + 0x62) != 0xb) continue;
        const auto owner = call(0x10082f20, 0x1013cf24, {c.u32(k[22]), person});
        c.put32(k[23], owner);
        k[20] = owner != 0 ? c.u32(k[18]) + c.u32(owner + 4) * 0x248 : 0;
        if (k[20] == 0) continue;
        if (sext8(call(0x10003dc0, 0x1013cf64, {c.u32(k[26]), person, 0})) != 0) continue;
        const auto record = call(0x103d4390, 0x1013cf78, {c.u32(k[17]), person});
        if (record == 0 || sext8(c.u8(record + 0x15)) == 0) continue;
        if (sext8(call(0x10187680, 0x1013cf98, {c.u32(k[14]), person})) == 2) continue;
        // The score: the person's two bytes and the record's, and the halfword's low byte, as a signed byte, less five for each mark.
        const auto details = c.u32(person + 0x14);
        k[15] = std::uint32_t(sext8(std::uint32_t(sext8(c.u16(person + 0x5c))) + c.u8(person + 0x67) + c.u8(details + 0x44) + c.u8(details + 0x2f)));
        if (sext8(c.u8(person + 0x67)) == 1) k[15] -= 5;
        if (c.u8(c.u32(person + 0x14) + 0x44) == 1) k[15] -= 5;
        if (sext8(call(0x100d9580, 0x1013d004, {c.u32(k[20] + 0x90), person})) != 0) k[15] -= 5;
        if (sext8(call(0x100d9520, 0x1013d01c, {c.u32(k[20] + 0x90), person})) != 0) k[15] = std::uint32_t(sext8(k[15] + 2));
        if (sext8(c.u8(person + 0x67)) < 8 && sext8(c.u8(c.u32(person + 0x14) + 0x2f)) < 8 && sext8(k[15]) < 0x2b) {
            // A low-rated person: a draw below the byte plus 100, 50 or 25 by the distance 0x10718130 gives (under 30, 90, 180).
            k[20] = c.u8(person + 0x67);
            const auto distance = [&](std::uint32_t back) {
                return std::int32_t(call(0x10718130, back, {k[21], c.u32(person + 0x4c), c.u32(person + 0x50)}));
            };
            if (distance(0x1013d070) < 0x1e) k[20] += 0x64;
            else if (distance(0x1013d090) < 0x5a) k[20] += 0x32;
            else if (distance(0x1013d0b0) < 0xb4) k[20] += 0x19;
            if (sext8(k[20]) == 0) {
                k[15] = 0;
            } else {
                k[15] = std::uint32_t(draw_small(c, k, pool, sext8(k[20]), 0x1013d0ec));
                c.set(5, c.u32(pool.cursor));  // `lwz r5,0(r30)` of the inlined draw
            }
            if (std::int32_t(k[15]) == 0) {
                unlist(0x1013d258);
                continue;
            }
        }
        if (sext8(c.u8(person + 0x67)) >= 10) continue;
        const auto holder = call(0x10082f20, 0x1013d278, {c.u32(k[22]), person});
        c.put32(k[23], holder);
        k[20] = call(0x10082f90, 0x1013d2ac, {c.u32(k[22]), person, holder != 0 ? c.u32(k[18]) + c.u32(holder + 4) * 0x248 : 0});
        if (k[20] == 0) continue;
        const auto contract = k[20];
        if ((c.u32(contract + 0x50) & 0x8000) != 0) {
            k[16] = std::uint32_t(sext8(c.u8(person + 0x67)));
            k[15] = k[16] == 0 ? 0 : std::uint32_t(draw_small(c, k, pool, std::int32_t(k[16]), 0x1013d2f4));
            if (std::int32_t(k[15]) == 0) {
                unlist(0x1013d444);
                continue;
            }
        }
        if ((c.u32(contract + 0x50) & 0x30000) != 0) {
            k[16] = std::uint32_t(sext8(c.u8(person + 0x67)));
            k[15] = k[16] == 0 ? 0 : std::uint32_t(draw_small(c, k, pool, std::int32_t(k[16]), 0x1013d488));
            if (std::int32_t(k[15]) == 0) {
                unlist(0x1013d5d8);
                continue;
            }
        }
        if (sext8(c.u8(person + 0x67)) < 5 && (c.u32(contract + 0x50) & 0x7800) != 0) {
            k[15] = std::uint32_t(sext8(c.u8(person + 0x67)));
            k[16] = k[15] == 0 ? 0 : std::uint32_t(draw_small(c, k, pool, std::int32_t(k[15]), 0x1013d62c));
            if (std::int32_t(k[16]) == 0) unlist(0x1013d77c);
        }
    }
}
}
