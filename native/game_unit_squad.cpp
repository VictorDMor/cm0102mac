// GAME.CPP block `squad`: 0x1013d7a0, the daily pass over the squads' dislikes. Like the other blocks it keeps the original's frame (stmw r15) and the
// non-volatile registers it holds at each call (Kept; tools/call_registers.py), because its callees save them; the callees are called through the dispatcher
// (invoke, with the address after the original's `bl`) except the unit's own 0x1013ef40 and 0x1013edd0 and the draw's second level 0x10119e90, which are called
// directly. Every callee reads only its explicit arguments among r4-r10 (tools/call_arguments.py), so no leftover register is mirrored, and its caller reads
// nothing after the call (tools/register_contract.py --after 0x1013d7a0). The stack contract (tools/stack_contract.py module GAME.CPP) lists no reader of the
// bytes this routine leaves.
//
// The draws are inlined at the original's call sites (game_unit_pool.hpp). The large arm exists only where the limit is a word: the club count of the first
// and the second pass; every other limit is a signed byte plus five or a sum of five signed bytes less 43, so the original's large arm cannot run there.
#include "aot_runtime.hpp"
#include "database.hpp"
#include "database_generation.hpp"
#include "database_lookups.hpp"
#include "game_unit_detail.hpp"
#include "game_unit_pool.hpp"

namespace cm::aot::game_unit {

void review_squad_dislikes(Cpu& c) {
    // r16-r21, r23-r24 and r27-r29 TOC slots and the pool (r16 the people's cell until the third pass uses it for the draws' limit and result, r17 the date, r18 the
    // club count's cell and then, in the third pass, the end of the people walked, r19 the clubs' cell, r20 the contract manager's cell, r21 the cell of the record
    // looked at, r23 the pool's end cell, r24 its start, r27 the unit's doubles, r28 the salt's cell, r29 the cursor's cell), r22 the pass counter (10 after the
    // first pass, which the third pass reads as a squad slot), r15 the second pick's club or a draw's result, r25 the draw's result or the contract record, r26 the
    // club count, then the club row, r30 the second pick or a draw's limit and then the score, r31 the first pick or the person.
    Kept k(c);
    Frame frame(c, 0x1013d7a0, 0xa0, {.first_gpr = 15});
    k[21] = c.toc(-0x7b78);
    k[22] = 0;
    k[27] = c.toc(toc::constants);
    k[18] = c.toc(toc::club_count);
    k[19] = c.toc(toc::clubs);
    k[28] = c.toc(toc::rng_salt);
    k[24] = c.toc(toc::rng_start);
    k[23] = c.toc(toc::rng_end);
    k[29] = c.toc(toc::rng_cursor);
    k[16] = c.toc(toc::people);
    k[20] = c.toc(toc::contract_manager);
    k[17] = c.toc(toc::game_date);
    const Pool pool{k[28], k[24], k[23], k[29]};
    const auto call = [&](std::uint32_t callee, std::uint32_t back, std::initializer_list<std::uint32_t> args = {}) {
        k.sync();
        return invoke(c, callee, back, args);
    };
    // The club a person's contract record names, or 0 (`10082f20(manager, person)`, the record stored in the cell k[21], then the club row it indexes).
    const auto club_of = [&](std::uint32_t person, std::uint32_t back) {
        const auto holder = call(0x10082f20, back, {c.u32(k[20]), person});
        c.put32(k[21], holder);
        return holder != 0 ? c.u32(k[19]) + c.u32(holder + 4) * 0x248 : 0;
    };
    const auto manager = [&] { return c.u32(k[20]); };
    // `bl` to a routine of another unit called typed (in place): the arguments and the link register, with the non-volatile registers as held.
    const auto direct = [&](std::uint32_t back, std::initializer_list<std::uint32_t> args) {
        k.sync();
        enter(c, back, args);
    };

    // The first pass: ten pairs. Two squad-mates of one club (the club, then two slots, by draws) where the first dislikes the second (after a draw below the
    // first's byte that comes out 0): then, one in three each, a record of the feud is made (0x100d9b80, 0x100d9960) or another is (0x100d9e10); and when the
    // first is disliked in turn, 0x100d9e90 and, if both are in one club and the first's contract has the 0x800 condition, 0x100eb5e0.
    for (k[22] = 0; std::int32_t(k[22]) < 10; ++k[22]) {
        k[26] = c.u32(k[18]);
        k[25] = k[26] == 0 ? 0 : std::uint32_t(draw_word(c, k, pool, std::int32_t(k[26]), 25, k[27], 0x1013d818, 0x1013d8f0));
        const auto row = c.u32(k[19]) + k[25] * 0x248;
        k[26] = row;
        // The slot is the signed remainder (divw): a sample plus a salt that came out negative (the salt is masked to 16 bits by the refill, so only a poked cell
        // gets there) indexes below the squad's slots, as the original's does.
        const auto first_slot = std::uint32_t(next_sample(c, k, pool, 0x1013d980) % std::int32_t(slot_table::count));
        k[31] = c.u32(row + slot_table::first + first_slot * 4);
        const auto second_slot = std::uint32_t(next_sample(c, k, pool, 0x1013d9e4) % std::int32_t(slot_table::count));
        k[30] = c.u32(row + slot_table::first + second_slot * 4);
        if (k[31] == 0 || k[30] == 0 || k[31] == k[30]) continue;
        const auto first = k[31], second = k[30];
        k[25] = std::uint32_t(sext8(c.u8(first + 0x67)));
        k[26] = k[25] == 0 ? 0 : std::uint32_t(draw_small(c, k, pool, std::int32_t(k[25]), 0x1013da74));
        if (k[26] != 0) continue;
        // DATABASE.CPP's owners 0x100d9580, 0x100d9b80, 0x100d9960, 0x100d9e10 and 0x100d9e90 are called in place by the original's page (try_modern_database), never
        // through the dispatcher, so the rewrite calls them typed: a case's answer would otherwise reach the rewrite alone.
        direct(0x1013dbc4, {second, first});
        if (!database::dislikes_person(c, second, first)) {
            if (next_sample(c, k, pool, 0x1013dd08) % 3 == 0) {
                direct(0x1013dd50, {first, second, 1});
                database::person_dislike_person(c, first, second, 1);
            } else if (next_sample(c, k, pool, 0x1013dd74) % 3 == 0) {
                direct(0x1013ddbc, {first, second, 1});
                database::person_favour_person(c, first, second, 1);
            } else {
                direct(0x1013ddcc, {first, second});
                database::person_remove_favourite_staff(c, first, second);
            }
            continue;
        }
        direct(0x1013dbd8, {first, second});
        database::person_remove_disliked_staff(c, first, second);
        if (club_of(first, 0x1013dbe4) == 0) continue;
        k[15] = club_of(second, 0x1013dc20);
        if (club_of(first, 0x1013dc54) != k[15]) continue;
        const auto holder = call(0x10082f20, 0x1013dc90, {manager(), first});
        c.put32(k[21], holder);
        k[25] = call(0x10082f90, 0x1013dcc4, {manager(), first, holder != 0 ? c.u32(k[19]) + c.u32(holder + 4) * 0x248 : 0});
        if (k[25] != 0 && (c.u32(k[25] + 0x50) & 0x800) != 0) call(0x100eb5e0, 0x1013dce4, {first, second});
    }

    if (sext16(c.u16(k[17] + date_layout::day)) % 0x32 == 0) {
        // On a day divisible by 50: a hundredth of the clubs, each at a draw below the club count, settle their squads' dislikes (0x1013edd0).
        for (k[22] = 0; std::int32_t(k[22]) < c.i32(k[18]) / 100; ++k[22]) {
            k[16] = c.u32(k[18]);
            k[15] = k[16] == 0 ? 0 : std::uint32_t(draw_word(c, k, pool, std::int32_t(k[16]), 15, k[27], 0x1013ec3c, 0x1013ed14));
            k[26] = c.u32(k[19]) + k[15] * 0x248;
            k.sync();
            enter(c, 0x1013ed8c, {k[26]});
            settle_squad_dislikes(c, k[26]);
        }
        return;
    }

    // Otherwise, every person but the last sixteen (the human managers) who has a record and a preferences record, with a club and a contract
    // (the club's slot 10, as r22 holds it, is what the contract query is given): three draws below the person's bytes plus five (all nonzero: skipped);
    // else a score from the person's bytes, less 3, 5, 15 and 15 where a draw below a byte comes out 0 (the last two only when the contract has flags, or one
    // draw in a hundred does), and less 5 for a reputation above 0x1194 that the club's is below; and a draw below the score under 1, with a squad-mate the
    // person dislikes (0x1013ef40) on the day its id plus the day modulo 14 cancels: the dislike is recorded (0x100ea600) and the contract's review
    // condition applied (0x1037fa80), by whether the disliked is the club's captain (0x2000), vice-captain (0x1000) or neither (0x800).
    const auto count = c.i32(c.toc(toc::people_count));
    const auto people = c.u32(k[16]);
    k[31] = people;
    k[18] = c.u32(k[16]) + std::uint32_t(count - 0x11) * person_row::size;
    for (; k[31] < k[18]; k[31] += person_row::size) {
        const auto person = k[31];
        if (c.u32(person + 0x14) == 0 || c.u32(person + 0x18) == 0) continue;
        k[26] = club_of(person, 0x1013de44);
        if (k[26] == 0) continue;
        const auto club = k[26];
        k[25] = call(0x10082f90, 0x1013de8c, {manager(), c.u32(club + slot_table::first + k[22] * 4), club});
        if (k[25] == 0) continue;
        const auto contract = k[25];
        // The draw below a signed byte plus five (0 for a limit of 0); a draw is the pooled generator's remainder, negated below zero.
        const auto draw_below = [&](std::int32_t limit, std::uint32_t back) { return limit == 0 ? 0 : draw_small(c, k, pool, limit, back); };
        k[30] = std::uint32_t(sext8(c.u8(person + 0x67)) + 5);
        k[16] = std::uint32_t(draw_below(std::int32_t(k[30]), 0x1013decc));
        bool skip = false;
        if (std::int32_t(k[16]) != 0) {
            k[30] = std::uint32_t(sext8(c.u8(person + 0x69)) + 5);
            k[16] = std::uint32_t(draw_below(std::int32_t(k[30]), 0x1013e048));
            if (std::int32_t(k[16]) != 0) {
                k[30] = std::uint32_t(sext8(c.u8(person + 0x66)) + 5);
                k[16] = std::uint32_t(draw_below(std::int32_t(k[30]), 0x1013e1c4));
                skip = std::int32_t(k[16]) != 0;
            }
        }
        if (skip) continue;
        // The score: the low byte of the halfword at +0x5c and the bytes +0x66, +0x65, +0x67 and +0x68, each signed.
        k[30] = std::uint32_t(sext8(c.u8(person + 0x65)) + sext8(c.u8(person + 0x66)) + sext8(c.u8(person + 0x67)) + sext8(c.u8(person + 0x68)) +
                              sext8(c.u16(person + 0x5c)));
        k[16] = std::uint32_t(sext8(c.u8(person + 0x65)));
        k[15] = std::uint32_t(draw_below(std::int32_t(k[16]), 0x1013e374));
        if (std::int32_t(k[15]) == 0) k[30] -= 3;
        k[16] = std::uint32_t(sext8(c.u8(person + 0x66)));
        k[15] = std::uint32_t(draw_below(std::int32_t(k[16]), 0x1013e4f0));
        if (std::int32_t(k[15]) == 0) k[30] -= 5;
        // A contract with no flags goes on only on one sample in a hundred (a raw sample, not a draw below a limit).
        const bool more = c.u32(contract + 0x50) != 0 || next_sample(c, k, pool, 0x1013e664) % 100 == 0;
        if (more) {
            k[16] = std::uint32_t(sext8(c.u8(person + 0x67)));
            k[15] = std::uint32_t(draw_below(std::int32_t(k[16]), 0x1013e6d4));
            if (std::int32_t(k[15]) == 0) k[30] -= 0xf;
            k[16] = std::uint32_t(sext8(c.u8(person + 0x69)));
            k[15] = std::uint32_t(draw_below(std::int32_t(k[16]), 0x1013e850));
            if (std::int32_t(k[15]) == 0) k[30] -= 0xf;
        }
        const auto reputation = sext16(c.u16(c.u32(person + 0x14) + 0xa));
        if (reputation > 0x1194 && reputation > sext16(c.u16(club + club_row::reputation))) k[30] -= 5;
        k[15] = std::uint32_t(draw_below(std::int32_t(k[30]), 0x1013e9f0));
        if (std::int32_t(k[15]) >= 1) continue;
        k.sync();
        enter(c, 0x1013eb40, {club, person});
        const auto disliked = first_disliked_in_slots(c, club, person);
        if (disliked == 0) continue;
        const auto day = sext16(c.u16(k[17] + date_layout::day));
        if (c.u32(person) + std::uint32_t(day % 14) != 0) continue;
        if (disliked == c.u32(club + club_row::captain)) {
            call(0x100ea600, 0x1013eb94, {person, disliked, 0});
            call(0x1037fa80, 0x1013eba4, {contract, 0x2000, 0});
        } else if (disliked == c.u32(club + club_row::vice_captain)) {
            call(0x100ea600, 0x1013ebc0, {person, disliked, 1});
            call(0x1037fa80, 0x1013ebd0, {contract, 0x1000, 0});
        } else {
            call(0x100ea600, 0x1013ebe0, {person, disliked, 2});
            call(0x1037fa80, 0x1013ebf0, {contract, 0x800, 0});
        }
    }
}
}
