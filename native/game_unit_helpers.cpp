// GAME.CPP block `helpers`: the callers of the leaves and the small passes over the human managers, the competitions, the
// clubs and the ranking rows. A routine that calls another keeps the original's frame (the generated callees run on its stack
// pointer) and the non-volatile registers the original holds at each call (Kept: a callee saves them and the replay compares
// them at every import below it). Rewritten routines of other units are called directly through their typed headers
// (comp_util, contract_manager, database, date, league_base, qsort4x) and the unit's own leaves; the generated callees, the
// builder-owned ones and the owners whose answers a case must control (news, human manager, add_weeks) go through the
// dispatcher (invoke), each with the address after the original's `bl`. Callers read r4-r10 after 0x1013afc0 and r7-r10 after
// 0x1011b330; the others leave nothing a caller reads (tools/register_contract.py --after), so those registers are the
// callees' leftovers where a call is the last writer.
#include "comp_util.hpp"
#include "contract_manager.hpp"
#include "database_records.hpp"
#include "date.hpp"
#include "game_unit_detail.hpp"
#include "holiday_return.hpp"
#include "league_base.hpp"
#include "qsort4x.hpp"
#include <bit>

namespace cm::aot::game_unit {
namespace {
// The list object the passes keep on their frames (generated routines, run by the utility builder's owner).
namespace list_object {
inline constexpr std::uint32_t construct = 0x10738c00, destroy = 0x10738c20, append = 0x10738d10, next = 0x10738e00;
inline constexpr std::uint32_t head = 0x04, cursor = 0x0c;  // the cursor restarts at the head
}
// Generated routines of the unit and of others that the helpers call (the dispatcher runs them).
namespace dependency {
inline constexpr std::uint32_t
    stats_row_of = 0x10459b50,                                  // COMP_STATS.CPP: a club's row in a statistics object
    note_dislike = 0x100ea600,                                  // (person, disliked person, kind 0..2)
    review_conditions = 0x1037fa80,                             // staff_contracts' apply_review_conditions (a builder owner)
    fixture_manager_step = 0x10489280, discard_person_news = 0x1001dae0, screen_run = 0x1073c730,
    screen_a = 0x103556e0, screen_b = 0x101c7370, screen_c = 0x10338a90,
    free_disk_megabytes = 0x1073afc0, free_memory_megabytes = 0x1073b0b0,
    // Rewritten owners that 0x1011b330 calls through the dispatcher, so that a case can answer them and the call trace pairs them.
    requires_attention = 0x102cd8b0, open_news = 0x102ce710, away = 0x10147e70, add_weeks = 0x10717a10,
    allocate = 0x10775130, release = 0x10775170, notify_import = 0x10781320,
    // The splash's: the event pump, the data path, the region loader (graph_carbon), the screen manager's sound calls, the
    // pooled generator's refill, the bitmap blit, fade and free.
    pump_events = 0x1076fe80, data_path = 0x10746280, load_region = 0x1076b2f0, milliseconds = 0x10746a30,
    sound_load = 0x10744860, sound_clear = 0x10744700, sound_finished = 0x10744c50, reseed = 0x1077b770,
    blit = 0x1076b140, fade = 0x10769460, free_bitmap = 0x1076b7e0;
}
// The person of the human manager `ordinal`, counted from the end of the table (0 = the last person).
std::uint32_t human_person(Cpu& c, std::uint32_t ordinal) {
    return cell(c, toc::people) + (cell(c, toc::people_count) - ordinal - 1) * person_row::size;
}
}

void announce_human_competitions(Cpu& c) {
    // r26 is the announce flag, r27 the competition, r28 the human's index; r29-r31 hold the TOC slots the loop reads.
    Kept k(c);
    Frame frame(c, 0x1013ae50, 0x60, {.first_gpr = 26});
    k[29] = c.toc(toc::competitions);
    k[30] = c.toc(toc::people_count);
    k[31] = c.toc(toc::people);
    const auto seen = frame.at(0x38);
    k.sync();
    invoke(c, list_object::construct, 0x1013ae74, {seen});
    for (k[28] = cell(c, toc::people_count) - human_count; std::int32_t(k[28]) < std::int32_t(cell(c, toc::people_count)); ++k[28]) {
        const auto person = cell(c, toc::people) + k[28] * person_row::size;
        k[26] = 1;
        if (c.u8(person + person_row::human_state) != 1) continue;
        const auto club = c.u32(person + person_row::club);
        if (club == 0 || c.u32(club + club_row::competition) == 0) continue;
        const auto competition = c.u32(cell(c, toc::competitions) + c.u32(c.u32(club + club_row::competition)) * 4);
        if (competition == 0) continue;
        k[27] = competition;
        // To announce: no entry row is marked, and the competition's id is not in the list yet.
        for (std::int32_t row = 0; std::int16_t(row) < c.i16(competition + competition_object::club_count); ++row) {
            const auto entry = c.u32(competition + competition_object::entries) + std::uint32_t(std::int32_t(std::int16_t(row))) * competition_object::entry_size;
            if (std::int8_t(c.u8(entry + competition_object::entry_marker)) != 0) { k[26] = 0; break; }
        }
        c.put32(seen + list_object::cursor, c.u32(seen + list_object::head));
        const auto record = c.u32(competition + competition_object::record);
        // The list is walked even when a marked row has decided already (its cursor and the calls are the original's).
        k.sync();
        while (const auto item = invoke(c, list_object::next, 0x1013af60, {seen})) {
            if (c.u32(item) == c.u32(record)) { k[26] = 0; break; }
            k.sync();
        }
        if (std::int8_t(k[26]) == 0) continue;
        k.sync();
        enter(c, 0x1013af7c, {competition, 0});
        league_base::announce_pairings(c, competition, 0);
        invoke(c, list_object::append, 0x1013af8c, {seen, record, 4});
    }
    k.sync();
    invoke(c, list_object::destroy, 0x1013afa8, {seen, 0xffffffffu});
}

void run_competition_chain(Cpu& c, std::uint32_t competition) {
    Kept k(c);
    Frame frame(c, 0x1013afc0, 0x40, {.first_gpr = 30});
    k[30] = competition;
    k[31] = c.toc(toc::competitions);
    const auto id = c.u32(c.u32(competition + competition_object::record));
    k.sync();
    enter(c, 0x1013afe8, {id});
    if (!comp_util::competition_is_active(c, std::int32_t(id))) return;
    do {
        k[30] = competition;
        k.sync();
        enter(c, 0x1013aff8, {competition});
        run_chain_step(c, competition);
        const auto next = c.i32(competition + competition_object::next);
        competition = next == -1 ? 0 : c.u32(cell(c, toc::competitions) + std::uint32_t(next) * 4);
    } while (competition != 0);
}

void settle_squad_dislikes(Cpu& c, std::uint32_t club) {
    // r27 the club, r28 the slot, r29 the contract (as the last lookup left it), r30 and r31 the contract manager's and the date's slots.
    Kept k(c);
    Frame frame(c, 0x1013edd0, 0x50, {.first_gpr = 27});
    k[27] = club;
    k[30] = c.toc(toc::contract_manager);
    k[31] = c.toc(toc::game_date);
    for (k[28] = 0; std::int32_t(k[28]) < std::int32_t(slot_table::count); ++k[28]) {
        const auto slot = k[28];
        const auto occupant = [&] { return c.u32(club + slot_table::first + 4 * slot); };
        const auto person = occupant();
        if (person == 0) continue;
        k.sync();
        enter(c, 0x1013ee20, {cell(c, toc::contract_manager), person, club});
        const auto contract = contract_manager::club_contract(c, cell(c, toc::contract_manager), person, club);
        k[29] = contract;
        if (contract == 0) continue;
        k.sync();
        enter(c, 0x1013ee3c, {club, occupant()});
        const auto disliked = first_disliked_in_slots(c, club, c.r(4));
        if (disliked == 0) continue;
        // The person's id plus the day modulo 14 (the day is a signed halfword, the remainder truncated towards zero): only a
        // person whose id cancels it is settled today.
        const auto day = std::int32_t(c.i16(c.toc(toc::game_date)));
        if (c.u32(occupant()) + std::uint32_t(day % 14) != 0) continue;
        // Which place the disliked person holds decides the kind noted and the condition applied.
        std::uint32_t kind, mask, note_back;
        if (disliked == c.u32(club + club_row::captain)) { kind = 0; mask = 0x2000; note_back = 0x1013eea8; }
        else if (disliked == c.u32(club + club_row::vice_captain)) { kind = 1; mask = 0x1000; note_back = 0x1013eee0; }
        else { kind = 2; mask = 0x800; note_back = 0x1013ef0c; }
        invoke(c, dependency::note_dislike, note_back, {occupant(), disliked, kind});
        invoke(c, dependency::review_conditions, note_back + 0x10, {contract, mask, 0});
    }
}

void notify_competitions(Cpu& c, std::uint32_t flag) {
    // r27 the flag word, r28 the index; r29-r31 the count's, the table's and the date's slots.
    Kept k(c);
    Frame frame(c, 0x1011b680, 0x50, {.first_gpr = 27});
    k[27] = flag;
    k[29] = c.toc(toc::competition_count);
    k[30] = c.toc(toc::competitions);
    k[31] = c.toc(toc::game_date);
    for (k[28] = 0; std::int32_t(k[28]) < std::int32_t(cell(c, toc::competition_count)); ++k[28]) {
        const auto competition = c.u32(cell(c, toc::competitions) + k[28] * 4);
        if (competition == 0) continue;
        // `lwz r12,0(r3); lwz r12,0x1c(r12); bl 0x10781320; lwz r2,0x14(r1)`: the import glue calls the descriptor in r12.
        k.sync();
        c.set({{12, c.u32(c.u32(competition) + competition_object::notify_slot)}, {3, competition}, {4, c.toc(toc::game_date)}, {5, flag}});
        c.call(dependency::notify_import, 0x1011b6d0);
        c.set(2, c.u32(c.sp() + 0x14));
    }
    k.sync();
    if (std::int8_t(flag) != 0) {
        const auto manager = cell(c, toc::fixture_manager);
        c.set(3, manager);
        fix_man::call(c, dependency::fixture_manager_step, 0x1011b6f8, [&] { fix_man::daily_pass(c, manager); });
    }
}

void rescale_club_reputations(Cpu& c) {
    // r27 the club's competition id, r28 the club, r29 the end of the table, r30 the competitions' slot, r31 the constants.
    Kept k(c);
    Frame frame(c, 0x1011b710, 0x80, {.first_gpr = 27});
    Fpu fp(c);
    k[30] = c.toc(toc::competitions);
    k[31] = c.toc(toc::constants);
    const auto constants = k[31];
    const auto constant = [&](std::uint32_t offset) { return c.f64(constants + offset); };
    // The compiler's integer to double: the word's bits under the high word 0x43300000, less the bias (unsigned: +0x48; signed,
    // with the sign bit flipped: +0x08).
    const auto from_bits = [&](std::uint32_t low) { return std::bit_cast<double>(std::uint64_t(0x43300000) << 32 | low); };
    const auto from_unsigned = [&](std::uint32_t value) { return fp.fsub(from_bits(value), constant(0x48)); };
    const auto from_signed = [&](std::int32_t value) { return fp.fsub(from_bits(std::uint32_t(value) ^ 0x80000000u), constant(0x08)); };
    k[29] = cell(c, toc::clubs) + cell(c, toc::club_count) * club_row::size;
    for (k[28] = cell(c, toc::clubs); k[28] < k[29]; k[28] += club_row::size) {
        const auto club = k[28];
        const auto holder = c.u32(club + club_row::competition);
        k[27] = holder != 0 ? c.u32(holder) : 0xffffffffu;
        const auto id = std::int32_t(k[27]);
        if (id == -1) continue;
        k.sync();
        enter(c, 0x1011b774, {club});
        if (std::int8_t(database::range_position_doubled(c, club)) != 0) continue;
        const auto competitions = cell(c, toc::competitions);
        const auto competition_at = [&] { return c.u32(competitions + (std::uint32_t(id) << 2)); };
        if (competition_at() == 0) continue;
        if (c.u32(competition_at() + competition_object::stats) == 0) continue;
        k.sync();
        const auto row = invoke(c, dependency::stats_row_of, 0x1011b7c0, {c.u32(competition_at() + competition_object::stats), club});
        const auto teams = std::int32_t(c.i16(competition_at() + competition_object::club_count));
        // `lha r7`: the next lookup reads r7 as the original leaves it (through a callee's assertion report), and the checker's call
        // trace compares it, so the count stays in r7 as in the original.
        c.set(7, std::uint32_t(teams));
        if (row == 0 || teams == 0) continue;
        if (c.u8(row + stats_row::fourth_mark) == c.u8(row + stats_row::third_mark)) continue;
        if (c.u8(row + stats_row::second_mark) == c.u8(row + stats_row::first_mark)) continue;
        const auto games = c.u8(row + stats_row::games);
        if (games <= 6) continue;
        // The factor: constants 0x30 less 0x38 * games over 2 * (clubs - 1), not below 0x40; the reputation is scaled by
        // 0x18 plus the marks' difference over clubs times that factor, truncated to a halfword.
        const auto played = from_unsigned(games);
        const auto share = fp.fmul(constant(0x38), played);
        const auto steps = from_signed(std::int32_t(std::uint32_t(teams - 1) << 1));
        auto factor = fp.fsub(constant(0x30), fp.fdiv(share, steps));
        fp.fcmp(0, factor, constant(0x40));
        if (factor < constant(0x40)) factor = constant(0x40);
        const auto weight = fp.fmul(from_signed(teams), factor);
        const auto marks = from_signed(std::int32_t(c.u8(row + stats_row::first_mark)) - std::int32_t(c.u8(row + stats_row::second_mark)));
        const auto scale = fp.fadd(constant(0x18), fp.fdiv(marks, weight));
        const auto scaled = fp.fmul(from_signed(c.i16(club + club_row::reputation)), scale);
        c.put16(club + club_row::reputation, std::uint32_t(fp.fctiwz(0, scaled)));
    }
}

std::uint32_t review_human_news(Cpu& c, std::uint32_t review) {
    // The generated page's entry runs the holiday-return host hook (`holiday_return::slot`, HOLIDAY_RETURN_HOOKS) before the hook
    // of this routine, and in-place owner calls leave 0x1011b330 out (owner_entries_in_place), so the C++ does not repeat it.
    // r22 and r23 are the loop counters and flags (their roles differ in the two passes), r24 the person, r25-r30 the TOC slots
    // the pass reads, r31 the review object.
    Kept k(c);
    Frame frame(c, 0x1011b330, 0x90, {.first_gpr = 22});
    k[31] = review;
    k[25] = c.toc(toc::news_queue);
    k[26] = c.toc(toc::humans);
    k[27] = c.toc(toc::manager_screen);
    k[28] = c.toc(toc::people_count);
    k[29] = c.toc(toc::people);
    k[30] = c.toc(toc::game_date);
    k[23] = 0;
    k[22] = 0;
    const auto screen = k[27];
    const auto date = k[30];
    // Every call below writes the registers first.
    const auto call = [&](std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> arguments = {}) {
        k.sync();
        return invoke(c, target, back, arguments);
    };
    const auto run_screen = [&](std::uint32_t back) { call(dependency::screen_run, back, {screen}); };
    // The pass is over: the review date moves a week on (the result lands in the frame, then in the object), the screen runs.
    const auto finish = [&](std::uint32_t result_at, std::uint32_t add_back, std::uint32_t screen_back) {
        call(dependency::add_weeks, add_back, {frame.at(std::int32_t(result_at)), date, 1});
        c.put16(review + 2, c.u16(frame.at(std::int32_t(result_at) + 2)));
        c.put16(review, c.u16(frame.at(std::int32_t(result_at))));
        c.put8(review + 4, c.u8(frame.at(std::int32_t(result_at) + 4)));
        run_screen(screen_back);
        c.set(3, 1);
        return 1u;
    };
    // The person of the pass at `ordinal` (the original loads r24 for it).
    const auto person_of = [&](std::uint32_t ordinal) { return k[24] = human_person(c, ordinal); };
    // A person's news is opened (0x102ce710), or discarded (0x1001dae0) when the person has a club link and nothing asks for them.
    const auto open_or_discard = [&](std::uint32_t person, bool test_attention, std::uint32_t attention_back, std::uint32_t discard_back, std::uint32_t open_back) {
        if (c.u32(person + person_row::club) != 0 || c.u32(person + person_row::link) != 0) {
            if (test_attention) {
                if (std::int8_t(call(dependency::requires_attention, attention_back, {cell(c, toc::news_queue), person, 0})) == 0) {
                    call(dependency::discard_person_news, discard_back, {person, 0, 0, 0, 0});
                    return;
                }
            } else {
                call(dependency::discard_person_news, discard_back, {person, 0, 0, 0, 0});
                return;
            }
        }
        call(dependency::open_news, open_back, {person, 0});
    };
    const auto first = call(dependency::screen_a, 0x1011b36c, {0});
    if (first == 0 && std::int8_t(c.u8(c.toc(toc::screen_busy))) != 0) {
        call(dependency::screen_b, 0x1011b388);
        run_screen(0x1011b390);
        c.set(3, 1);
        return 1;
    }
    // The holiday screen can still be open at the session boundary. Its
    // caller's date copy is live there, including the second word.
    const auto day_and_year = c.u32(date), detail = c.u32(date + 4);
    c.put32(frame.at(0x38), day_and_year);
    const bool same_year = c.u16(review + 2) == c.u16(frame.at(0x3a));
    c.put32(frame.at(0x3c), detail);
    const bool same_date = same_year && c.i16(frame.at(0x38)) == c.i16(review);
    bool enough = false;
    if (!same_date) {
        // Free disk space in MiB at least 0x19 (the idiom `((a ^ b) >> 1) - ((a ^ b) & a)` is the signed `b < a`), then free memory at least 2.
        const auto space = std::int32_t(call(dependency::free_disk_megabytes, 0x1011b3e0, {0}));
        if (space >= 0x19) enough = std::int32_t(call(dependency::free_memory_megabytes, 0x1011b400)) >= 2;
    }
    if (!enough) {
        // The first pass: r23 counts the humans, r22 says whether one was found.
        for (k[23] = 0; std::int32_t(k[23]) < 0x10; ++k[23]) {
            const auto person = person_of(k[23]);
            if (std::int8_t(c.u8(person + person_row::human_state)) == 0) continue;
            k[22] = 1;
            open_or_discard(person, true, 0x1011b474, 0x1011b494, 0x1011b4a4);
        }
        if (std::int8_t(k[22]) == 0) call(dependency::screen_c, 0x1011b4bc);
        return finish(0x48, 0x1011b4d0, 0x1011b4f0);
    }
    // Enough room: first the humans the queue marks for attention (and not away, with no screen busy) are opened. r22 counts the
    // humans, r23 says whether one was opened.
    for (k[22] = 0; std::int32_t(k[22]) < 0x10; ++k[22]) {
        const auto ordinal = k[22];
        c.put8(frame.at(0x50) + ordinal, 0);
        const auto person = person_of(ordinal);
        if (std::int8_t(c.u8(person + person_row::human_state)) == 0) continue;
        call(dependency::requires_attention, 0x1011b540, {cell(c, toc::news_queue), person, 1});
        // The generated reference's host hook after the query (HOLIDAY_RETURN_HOOKS, 0x1011b540): r24 is the person and r3 the
        // answer; a manager who has just come back from a holiday counts as having news.
        holiday_return::stop_for(c.s);
        if (std::int8_t(c.r(3)) == 0) continue;
        if (std::int8_t(call(dependency::away, 0x1011b554, {cell(c, toc::humans), person})) != 0) continue;
        if (c.u16(screen + 0x2581ac) != 0) continue;
        // The hook before the open (0x1011b574): the returning manager gets the plain screen (r4 = 0).
        c.set({{3, person}, {4, 1}});
        holiday_return::stop_screen(c.s);
        call(dependency::open_news, 0x1011b578, {c.r(3), c.r(4)});
        c.put8(frame.at(0x50) + ordinal, 1);
        k[23] = 1;
    }
    if (std::int8_t(k[23]) == 0) { c.set(3, 0); return 0; }
    for (k[22] = 0; std::int32_t(k[22]) < 0x10; ++k[22]) {
        const auto person = person_of(k[22]);
        if (std::int8_t(c.u8(frame.at(0x50) + k[22])) != 0) continue;
        if (std::int8_t(c.u8(person + person_row::human_state)) == 0) continue;
        open_or_discard(person, false, 0, 0x1011b608, 0x1011b618);
    }
    return finish(0x40, 0x1011b638, 0x1011b658);
}

void update_ranking_history(Cpu& c) {
    // r23 whether it is the last month's first day, r24 the day and then the scratch array, r25-r31 the TOC slots the pass reads.
    Kept k(c);
    Frame frame(c, 0x10131520, 0xa0, {.first_gpr = 23});
    Fpu fp(c);
    k[23] = 0;
    k[25] = c.toc(toc::message_buffer);
    k[26] = c.toc(toc::month_starts);
    k[27] = c.toc(toc::ranking_count);
    k[28] = c.toc(toc::ranking_rows);
    k[29] = c.toc(toc::constants);
    k[30] = c.toc(toc::game_date);
    k[31] = c.toc(toc::pool);
    const auto constants = k[29];
    const auto constant = [&](std::uint32_t offset) { return c.f64(constants + offset); };
    const auto from_bits = [&](std::uint32_t low) { return std::bit_cast<double>(std::uint64_t(0x43300000) << 32 | low); };
    const auto from_signed = [&](std::int32_t value) { return fp.fsub(from_bits(std::uint32_t(value) ^ 0x80000000u), constant(0x08)); };
    // Two statics of the unit, addressed from the TOC register: whether the table is new (the guard byte starts it).
    const auto guard = c.r(2) - 0x3956, fresh = c.r(2) - 0x3955;
    if (std::int8_t(c.u8(guard)) == 0) {
        c.put8(fresh, 1);
        c.put8(guard, 1);
    }
    const auto row_count = [&] { return std::int32_t(cell(c, toc::ranking_count)); };
    if (std::int8_t(c.u8(fresh)) != 0) {
        // A new table: each row's first value over its whole history.
        auto row = cell(c, toc::ranking_rows);
        for (std::int32_t index = 0; std::int16_t(index) < row_count(); ++index, row += ranking_row::size) {
            const auto first = c.u64(row + ranking_row::oldest);
            for (const std::uint32_t at : {0x28u, 0x20u, 0x18u, 0x10u, 0x08u}) c.put64(row + at, first);
        }
        c.put8(fresh, 0);
    }
    const auto date = k[30];
    k[24] = std::uint32_t(std::int32_t(c.i16(date)));
    const auto day = std::int32_t(k[24]);
    k.sync();
    enter(c, 0x101315c8, {date});
    const auto month = std::int8_t(date::month(c, date));
    const auto starts = k[26];
    if (day != std::int32_t(c.i16(starts + (std::uint32_t(std::int32_t(month)) << 1)))) return;
    k.sync();
    const auto tally = invoke(c, dependency::allocate, 0x101315ec, {std::uint32_t(row_count()) * 12});
    k[24] = tally;
    if (tally == 0) {
        const auto pool = k[31];
        k.sync();
        guest::report_assertion(c, {0x10131608, pool + 0x34, pool + 0x3d, pool + 0x4a, frame.at(0x40), frame.at(0x38), 0x14e3});
        return;
    }
    // On the first day of the last month the rows also fold their points in and shift.
    if (c.i16(starts + 0x16) == std::int32_t(c.i16(date))) k[23] = 1;
    const bool year_end = std::int8_t(k[23]) != 0;
    auto row = cell(c, toc::ranking_rows);
    for (std::int32_t index = 0; std::int16_t(index) < row_count(); ++index, row += ranking_row::size) {
        const auto entry = tally + std::uint32_t(std::int32_t(std::int16_t(index))) * 12;
        c.put32(entry, row);
        auto score = fp.fadd(c.f64(row + 0x30), c.f64(row + 0x28));
        score = fp.multiply_add(0x101316b4, constant(0x148), c.f64(row + 0x20), score);
        score = fp.multiply_add(0x101316b8, constant(0x88), c.f64(row + 0x18), score);
        score = fp.multiply_add(0x101316bc, constant(0x128), c.f64(row + 0x10), score);
        score = fp.multiply_add(0x101316c0, constant(0x90), c.f64(row + 0x08), score);
        c.put_f64(entry + 4, score);
        if (!year_end) continue;
        if (std::int8_t(c.u8(row + ranking_row::months)) < 12) {
            const auto points = from_signed(c.i16(row + ranking_row::points));
            const auto per = fp.fdiv(points, constant(0x50));
            const auto missing = from_signed(12 - std::int32_t(std::int8_t(c.u8(row + ranking_row::months))));
            const auto bonus = fp.fmul(constant(0x80), missing);
            c.put_f64(row + ranking_row::newest, fp.multiply_add(0x10131738, bonus, per, c.f64(row + ranking_row::newest)));
        }
        for (std::uint32_t at = 0x08; at < 0x30; at += 8) c.put64(row + at, c.u64(row + at + 8));
        c.put64(row + ranking_row::newest, c.u64(constants + 0xc0));
        c.put8(row + ranking_row::months, 0);
    }
    k.sync();
    enter(c, 0x101317a4, {tally, std::uint32_t(row_count()), 12, c.toc(toc::ranking_order)});
    qsort4x::sort(c, tally, std::uint32_t(row_count()), 12, c.toc(toc::ranking_order));
    k.sync();
    invoke(c, dependency::release, 0x101317ac, {tally});
}

namespace {
// Where the splash's pictures go: centred in the window, from (x, y) to (x + w - 1, y + h - 1).
struct Placed { std::int32_t x, y, last_x, last_y; };
// The unit's strings the splash uses (offsets in the pool): the data folder, the pictures, the sound folder and its two sounds.
namespace splash_text { inline constexpr std::uint32_t data = 0x50, logo = 0x58, picture_a = 0x61, picture_b = 0x6b, third = 0x78, sounds = 0x80, intro_one = 0x8b, intro_two = 0x96; }
// The compiler's signed halving: (v + sign bit of v) >> 1.
std::int32_t half(std::int32_t value) { return std::int32_t(std::uint32_t(value) + (std::uint32_t(value) >> 31)) >> 1; }
}

void show_splash(Cpu& c) {
    // The original's registers: r18/r19 the window's width and height slots, r20 the second intro's answer, r21 the message buffer
    // slot and then the picture's last row, r22 the cursor's slot and then its last column, r23 the generator's start and then the
    // picture's top, r24 the pool and then its left, r25 the skip flag's slot, r26 the sound handle, r27 the salt's slot and then the
    // third picture, r28 the player's slot, r29 the end's slot and then the second picture, r30 the logo, r31 the clock's start.
    Kept k(c);
    Frame frame(c, 0x101317c0, 0x110, {.first_gpr = 18});
    k[19] = c.toc(toc::window_height);
    k[18] = c.toc(toc::window_width);
    k[20] = 0;
    k[28] = c.toc(toc::sound_player);
    k[25] = c.toc(toc::skip_flag);
    k[21] = c.toc(toc::message_buffer);
    k[27] = c.toc(toc::rng_salt);
    k[23] = c.toc(toc::rng_start);
    k[29] = c.toc(toc::rng_end);
    k[22] = c.toc(toc::rng_cursor);
    k[24] = c.toc(toc::pool);
    const auto pool = k[24];
    const auto assertion = [&](std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line) {
        k.sync();
        guest::report_assertion(c, {at, pool + 0x34, pool + 0x3d, pool + 0x4a, frame.at(name), frame.at(extension), line});
    };
    const auto call = [&](std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> arguments = {}) {
        k.sync();
        return invoke(c, target, back, arguments);
    };
    const auto skip_requested = [&] { return std::int8_t(c.u8(c.toc(toc::skip_flag))) != 0; };
    const auto pump = [&](std::uint32_t back) { call(dependency::pump_events, back); };
    const auto player = [&] { return cell(c, toc::sound_player); };
    const auto ticks = [&](std::uint32_t back) { return call(dependency::milliseconds, back); };
    const auto load = [&](std::uint32_t folder, std::uint32_t file, std::uint32_t path_back, std::uint32_t load_back) {
        const auto path = call(dependency::data_path, path_back, {pool + folder, pool + file});
        return call(dependency::load_region, load_back, {path, 0});
    };

    pump(0x10131800);
    const auto logo = k[30] = load(splash_text::data, splash_text::logo, 0x1013180c, 0x10131814);
    if (logo == 0) { assertion(0x10131830, 0xb8, 0x50, 0x154d); return; }

    // One draw of the pooled generator picks the second picture: the cursor moves two bytes (wrapping to the start, with a new
    // salt, past the end), and a sample plus the salt that leaves a remainder modulo 20 loads the first of two.
    const auto cursor = k[22], salt = k[27];
    const auto advanced = c.u32(cursor) + 2;
    c.put32(cursor, advanced);
    if (advanced > c.u32(k[29])) {
        c.put32(cursor, k[23]);
        c.put32(salt, call(dependency::reseed, 0x10131890) & 0xffff);
    }
    const auto sum = std::int32_t(std::uint32_t(c.u16(c.u32(cursor))) + c.u32(salt));
    std::uint32_t second;
    if (sum % 20 != 0) {
        second = k[29] = load(splash_text::data, splash_text::picture_a, 0x101318d8, 0x101318e0);
        if (second == 0) { assertion(0x101318fc, 0x98, 0x48, 0x1557); return; }
    } else {
        second = k[29] = load(splash_text::data, splash_text::picture_b, 0x10131948, 0x10131950);
        if (second == 0) { assertion(0x1013196c, 0x78, 0x40, 0x1560); return; }
    }
    const auto third = k[27] = load(splash_text::data, splash_text::third, 0x101319b8, 0x101319c0);
    if (third == 0) { assertion(0x101319dc, 0x58, 0x38, 0x1569); return; }
    const auto free_pictures = [&](std::uint32_t first_back, std::uint32_t second_back, std::uint32_t third_back) {
        call(dependency::free_bitmap, first_back, {logo});
        call(dependency::free_bitmap, second_back, {second});
        call(dependency::free_bitmap, third_back, {third});
    };

    // The sound (when the game has a player): the first intro runs to its end (a finished query that answers nonzero ends the
    // splash if a skip was asked), then the second starts; r20 keeps the second's answer.
    if (player() != 0) {
        auto path = call(dependency::data_path, 0x10131a34, {pool + splash_text::sounds, pool + splash_text::intro_one});
        k[26] = call(dependency::sound_load, 0x10131a48, {player(), 2, path, 0});
        while (std::int8_t(call(dependency::sound_finished, 0x10131a90, {player(), k[26]})) != 0) {
            pump(0x10131a54);
            if (skip_requested()) {
                call(dependency::sound_clear, 0x10131a68, {player()});
                free_pictures(0x10131a70, 0x10131a78, 0x10131a80);
                return;
            }
        }
        path = call(dependency::data_path, 0x10131aa4, {pool + splash_text::sounds, pool + splash_text::intro_two});
        k[26] = call(dependency::sound_load, 0x10131ab8, {player(), 2, path, 0});
        k[20] = call(dependency::sound_finished, 0x10131acc, {player(), k[26]});
    }

    // A picture is shown centred: blitted, then faded in over 0x46 steps; its rectangle fades out again over -0x32.
    const auto show = [&](std::uint32_t region, std::uint32_t blit_back, std::uint32_t fade_back) {
        const auto width = std::int32_t(c.u32(region)), height = std::int32_t(c.u32(region + 4));
        const auto x = half(std::int32_t(cell(c, toc::window_width)) - width), y = half(std::int32_t(cell(c, toc::window_height)) - height);
        const auto last_x = std::int32_t(std::uint32_t(x) + std::uint32_t(width) - 1);
        const auto last_y = std::int32_t(std::uint32_t(y) + std::uint32_t(height) - 1);
        // `subf r8,r6,r4`: the window's width less the picture's is left in r8 (the later passes of the game read it as it is; the last placement stays).
        c.set(8, std::uint32_t(cell(c, toc::window_width)) - std::uint32_t(width));
        k[24] = std::uint32_t(x);
        k[23] = std::uint32_t(y);
        k[22] = std::uint32_t(last_x);
        k[21] = std::uint32_t(last_y);
        call(dependency::blit, blit_back, {std::uint32_t(x), std::uint32_t(y), region});
        call(dependency::fade, fade_back, {std::uint32_t(x), std::uint32_t(y), std::uint32_t(last_x), std::uint32_t(last_y), 0x46});
        return Placed{x, y, last_x, last_y};
    };
    const auto fade_out = [&](const Placed& at, std::uint32_t back) {
        call(dependency::fade, back, {std::uint32_t(at.x), std::uint32_t(at.y), std::uint32_t(at.last_x), std::uint32_t(at.last_y), 0xffffffceu});
    };
    constexpr std::uint32_t display_time = 0x9c4;  // 2.5 seconds, in milliseconds

    const auto first_at = show(logo, 0x10131b28, 0x10131b40);
    if (std::int8_t(k[20]) == 0) k[31] = ticks(0x10131b4c);
    bool skipped = false;
    // The first picture stays while the second intro runs, or (with no sound) for 2.5 seconds, unless a skip is asked.
    while (true) {
        const bool stay = std::int8_t(k[20]) != 0 ? std::int8_t(call(dependency::sound_finished, 0x10131ba8, {player(), k[26]})) != 0
                                                  : ticks(0x10131bb4) - k[31] < display_time;
        if (!stay) break;
        pump(0x10131b58);
        if (!skip_requested()) continue;
        if (player() != 0) call(dependency::sound_clear, 0x10131b78, {player()});
        fade_out(first_at, 0x10131b90);
        skipped = true;
        break;
    }
    if (!skipped) {
        fade_out(first_at, 0x10131bec);
        if (player() != 0) call(dependency::sound_clear, 0x10131c00, {player()});
        // The generated reference skips the publisher's picture here (compile_recomp.py, "Skip the publisher opening splash and
        // its wait", 0x10131c00 to 0x10131cb4): the second picture was loaded above and is freed below, but not shown.
    }
    // The third picture: shown for 2.5 seconds (a skip ends it).
    const auto third_at = show(third, 0x10131d0c, 0x10131d24);
    k[31] = ticks(0x10131d28);
    bool asked = false;
    while (ticks(0x10131d78) - k[31] < display_time) {
        pump(0x10131d34);
        if (skip_requested()) { asked = true; break; }
    }
    if (asked) {
        fade_out(third_at, 0x10131d58);
        free_pictures(0x10131d60, 0x10131d68, 0x10131d70);
    } else {
        fade_out(third_at, 0x10131d9c);
        free_pictures(0x10131da4, 0x10131dac, 0x10131db4);
    }
}
}
