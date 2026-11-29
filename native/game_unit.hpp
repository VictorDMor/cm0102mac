#pragma once
// GAME.CPP (tools/game_unit_audit.py): the application's game object. Each block of the module declares its routines in its
// own section below, with the original's entry; a routine takes the `Cpu` where the original leaves registers a caller can
// read (game_unit_routines*.inc lines call it with the guest ABI's arguments and set r3). game_unit_detail.hpp names the
// records and globals the routines read.
//
// Dependencies still generated, called through the dispatcher (c.call; block `middle` adds the driver's callees, the large 0x1011c330 among them, listed in game_unit_middle.cpp at each call): the match engine's watched-day advance 0x101ccdb0
// (its own adapter runs it; the call site's return address is how it knows who called). Block `squad` calls the contract manager's 0x10082f20 and 0x10082f90, 0x100d9580,
// 0x100d9b80, 0x100d9960, 0x100d9e10, 0x100d9e90, 0x100eb5e0, 0x100ea600 and 0x1037fa80 through the dispatcher, listed in game_unit_squad.cpp at each call. Block `helpers` adds COMP_STATS.CPP's 0x10459b50, 0x100ea600, 0x1001dae0, 0x10489280, the list object's append and
// next (0x10738d10, 0x10738e00), the host queries 0x1073afc0 and 0x1073b0b0 and the screens 0x103556e0, 0x101c7370,
// 0x10338a90 (still generated or run by another unit's builder owner; listed in game_unit_helpers.cpp at each call).
#include "guest_abi.hpp"

namespace cm::aot::game_unit {
using guest::Cpu;

// Block `leaves` (game_unit_leaves.cpp): small queries, two qsort comparators and two thin callbacks.
// 0x1013aca0: value + change as a signed halfword, held between `minimum` and `maximum` (below the minimum the minimum wins,
// otherwise the smaller of the sum and the maximum, so a minimum above the maximum still returns the minimum for a small sum).
// All four arguments are the low bytes of their registers, signed; the result is the sum's low byte (a sum outside the byte
// range can only come out when the maximum lies outside it). Leaves r4 (the clamped value as a halfword) as the original does.
std::int8_t add_clamped(Cpu&, std::int8_t value, std::int8_t change, std::int8_t minimum, std::int8_t maximum);
// 0x1013acf0: qsort comparator of an array of signed halfwords (the sort passes the elements' addresses): first minus second.
// Leaves r4 (the second element) as the original does.
std::int32_t compare_halfwords(Cpu&, std::uint32_t first, std::uint32_t second);
// 0x1013ad10: qsort comparator of an array of record pointers (the sort passes the slots' addresses): the signed halfword at
// +4 ascending, then the one at +6. Leaves r4 (the second record) and r5 (the first) as the original does.
std::int32_t compare_records_by_pair(Cpu&, std::uint32_t first_slot, std::uint32_t second_slot);
// 0x1013ad50: whether `day` (a signed halfword) equals the word at `source` modulo 365 (remainder of the truncating division,
// so negative for a negative word), or that remainder plus 120, or plus 240 (each taken modulo 365 again, truncating). Leaves
// r4 (the sign bit of the last division's correction when the first test hits, else `day`), r5, r6, r7 (the three remainders)
// and r8 (the word) as the original does; its caller 0x1011c330 reads r7-r10 afterwards.
bool day_in_three_part_cycle(Cpu&, std::int16_t day, std::uint32_t source);
// 0x1013ae10: whether the signed halfword `value` is 0, 80, 173 or 250.
bool is_marker_value(Cpu&, std::int16_t value);
// 0x10131dd0: a descriptor target (the game driver registers it, 0x10119530): with a fixture queue (the word the TOC
// -0x7420 cell holds) it advances the watched matches, 0x101ccdb0(queue, 0). Returns r3: the queue-cell's address when the
// queue is null (the original returns what it loaded), else the callee's result.
std::uint32_t advance_watched_fixtures(Cpu&);
// 0x1013ef40: the first person in the 50 slots at +0x98 of `table` (a null slot or `person` itself is skipped) whom `person`
// dislikes (0x100d9580); 0 when `person` has no preferences record (+0x18) or none qualifies. Leaves r4 and the registers
// the dislike query leaves as the original does.
std::uint32_t first_disliked_in_slots(Cpu&, std::uint32_t table, std::uint32_t person);

// Block `helpers` (game_unit_helpers.cpp): the callers of the leaves and small passes over the human managers, the
// competitions and the clubs. None returns a value except 0x1011b330.
// 0x1013ae50: for each of the 16 human managers (the last people) whose state byte is 1 and whose club's competition has
// no marked entry row and is not yet in the list the pass keeps, announces the competition's pairings (0x104a0ab0) and
// adds its id to the list.
void announce_human_competitions(Cpu&);
// 0x1013afc0: when the competition `competition`'s record id is active (0x104646d0), runs the chain step 0x1013b040 (below) on it
// and on each competition its +0x20 id names in turn, until the id is -1. Callers read r4-r10 afterwards.
void run_competition_chain(Cpu&, std::uint32_t competition);
// 0x1013edd0: for each person in the club's 50 squad slots who has a club contract and dislikes a squad-mate (0x1013ef40),
// on a day where the person's id plus the day modulo 14 is zero: records the dislike (0x100ea600, kind 0/1/2 by whether
// the disliked person is the club's +0x90, +0x94 or neither) and applies the contract's review condition 0x2000/0x1000/0x800.
void settle_squad_dislikes(Cpu&, std::uint32_t club);
// 0x1011b680: sends the notification (vtable slot +0x1c, with the game date and the flag word) to every competition object
// of the table; with the flag's low byte set, then 0x10489280 on the fixture manager.
void notify_competitions(Cpu&, std::uint32_t flag);
// 0x1011b710: scales the reputation (+0x1ec) of each club in a competition with a stats row that qualifies, by a factor
// from the row's games, marks and the competition's club count (double arithmetic, truncated to a halfword).
void rescale_club_reputations(Cpu&);
// 0x1011b330: the daily review of the human managers' news. `review` holds the date it last ran. Returns 1 when it ran or
// was skipped to the screen, 0 when nothing needed attention (in the second mode).
std::uint32_t review_human_news(Cpu&, std::uint32_t review);
// 0x10131520: the ranking rows' history: the first call copies each row's first value over its history; on the day that
// starts a month it ranks the rows (a sort of row/score pairs), and on the last month's day it also folds the row's
// points into its newest value and shifts the history.
void update_ranking_history(Cpu&);
// 0x101317c0: the game's splash: loads the logo, one of two pictures chosen by one draw of the pooled generator (a sample plus
// the salt, remainder modulo 20) and a third, plays the two intro sounds when there is a sound player, and shows the logo and
// the third picture centred, each faded in and out (the logo while the second intro runs or for 2.5 seconds, the third for
// 2.5 seconds; a skip request ends a wait). The second picture is loaded and freed but not shown: the generated reference
// skips the publisher's picture (compile_recomp.py, 0x10131c00). A picture that does not load reports
// the assertion (lines 0x154d, 0x1557, 0x1560, 0x1569) and ends the routine, with the loaded ones still held.
void show_splash(Cpu&);
// Block `lifecycle` (game_unit_lifecycle.cpp): the application's run, start-up and shut-down, the day loop, the daily
// schedule and the pooled generator's draw.
// 0x10118ec0: one step of the application: 0x107474a0(0), then the driver 0x10119530. Returns 0.
std::uint32_t run_application(Cpu&);
// 0x10118ef0: start-up. Copies the argument text (the pool's empty string when `arguments` is 0) into the TOC -0x7410 buffer,
// builds the configuration object (0x150 bytes, GAME_CONFIG's constructor) and the hall of fame (0x4f1a0 bytes), marks the
// game started and, when the buffer holds text, asks 0x1077dda0 about it (a zero answer clears the TOC -0x741c byte).
// Returns 1.
std::uint32_t start_application(Cpu&, std::uint32_t arguments);
// 0x10118fe0: shut-down: 0x1034dea0(1), frees the hall of fame object and destroys the configuration object, each cell
// cleared, and clears the started byte.
void end_application(Cpu&);
// 0x10119070: the day loop. Runs one game day after another while the game date is before the target date (TOC -0x7a9c):
// each pass builds the day's match driver object, runs the day's services (fixtures, competitions, the human managers'
// updates at phase 2, the schedule 0x10131070, the ranking history) and advances the phase; the third phase moves the date on
// one day and tests the two milestone dates. When the target is reached it stores the date 1 day on and opens the screen.
void play_days(Cpu&);
// 0x10131070: the daily schedule: the 34 rows of 0x4c bytes of the TOC -0x7b44 table, each due on the game day (rolled
// forward by its step and then its competitions walked) or the day after (its four service routines run), with a progress
// count shown when 10 or more steps are due. The two Croatian Super Cup boundaries and the Inter-American Cup skip of the
// generated reference (compile_recomp.py SUPER_CUP_BOUNDARIES, 0x101312b8) run where the page runs them.
void run_daily_schedule(Cpu&);
// 0x10119e90: the pooled generator's draw below `limit` (0 for a limit of 0): the sample under the cursor plus the salt, taken as a
// remainder of the limit (negated for a negative limit); the cursor moves two bytes first and, past the pool's last sample, returns
// to the first and the salt is drawn afresh (0x1077b770). Beyond +-0xffff the sample, modulo 0xffff, scales limit / 0xffff (a
// double) and a second draw below limit * 10 / 0xffff adds a tenth of itself, rounded; the sum is held at limit - 1. Returns it
// (r3); r4-r10 are left as the original leaves them on every path (callers read r6-r10).
std::int32_t pooled_draw(Cpu&, std::int32_t limit);

// Block `middle` (game_unit_middle.cpp): the game driver and the three weekly and monthly passes over clubs and people that draw from the pooled generator.
// 0x10119530: the game driver, the loop the application runs (it never returns but when the first query 0x103342b0 answers 0): the splash, the human managers'
// competitions, then pass after pass: the screen requests of the human manager object, the day's fixture queue object, and, when the date or the phase differs from
// the last pass's, the day's services (the clubs' and the people's state, and at phase 2 the competition passes below, the schedule, the ranking history and the
// milestone notices), the review of the human managers' news until it asks for nothing more, the phase (and the date after phase 2), a monthly pass over the clubs
// with two draws, the progress screen and the event pump. Calls the generated 0x1011c330 and the dispatcher's NATIONAL_TEAMS and HOST_COUNTRY with the
// original stack pointer and registers (they read stack bytes the callees before them left).
void run_game_loop(Cpu&);
// 0x1011aa60: on every seventh day, for each club that is not a human's, has a squad and a competition (or a high reputation): the club's squad need (the signed byte at
// +4 of its row, from the competition's size, the club's reputation and the statistics row's two marks, through pow), the count of its qualifying players (+5),
// the 0x10000000 flag of the players' contract records set or cleared (one draw below a signed byte), and the club's rating row lowered by five (held within 1..10000).
void review_club_squads(Cpu&);
// 0x1011b920: for each club that is not a human's, with one draw in seven: the players' weighted contract sum, then for each player a draw below a scaled share and a
// draw below a sixth of its contract byte, and by their signed sum one draw each way, a call 0x100d3570(person, -1 or +1, 1) (a morale or attitude shift, inferred).
void shift_squad_attitudes(Cpu&);
// 0x1013cd10: a window of count / 250 consecutive people starting at one draw's offset: each person with a club who is not otherwise exempt gets a score from the person's
// fields, and with draws below it, or below a signed byte, is passed to 0x10007a50 (on the first draw that comes out zero).
void review_player_window(Cpu&);

// Block `squad` (game_unit_squad.cpp): the daily pass over the squads' dislikes.
// 0x1013d7a0: ten pairs of squad-mates at random clubs (a feud noted, or 0x100d9e90 and 0x100eb5e0 when the first is disliked in turn); then, on a day divisible by 50,
// a hundredth of the clubs have their squads' dislikes settled (0x1013edd0), and on any other day every person but the human managers with a record, a club and a
// contract gets a score from their bytes and, below a drawn limit, a squad-mate they dislike (0x1013ef40) is recorded (0x100ea600) with the contract's review
// condition (0x1037fa80). The first pass leaves r22 at 10, which the third reads as a squad slot (an original quirk kept). No result.
void review_squad_dislikes(Cpu&);

// Block `chain` (game_unit_chain.cpp): the chain step of a competition.
// 0x1013b040: for each club's standing row in the competition's statistics (0x10459db0), moves the club's funds (+8 of its row) by what the row's two figures say,
// scaled by a factor that depends on the competition's kind (a double); the money comes in the club's own way (a flag), with up to nine pooled draws, from the competition's tier,
// the tier of the competitions its +0x1c and +0x20 ids name (through the virtual +0xa0 and +0xa4), and the club's reputation; then the funds are limited by the tier, held at
// least 500 and between the club's floor (+0xc) and ceiling (+0x10). The rows are freed. No result; its caller (0x1013afc0) hands r4-r10 on, so they are the last callee's.
void run_chain_step(Cpu&, std::uint32_t competition);

// Block `develop` (game_unit_develop.cpp), written in three passes (A, B, C): the daily development of one person.
// 0x10131e10: the person's character bytes drift on one draw in ten; the rate of progress from the age's distance to the peak and its effect on the player record's
// ratings; the four player values, the noise and the table steps; the injury manager's draws against the person's condition and injury; the club's and staff's scaling
// of a positive rate; the draws on a young or an old person's rate; the rate applied to the current ability (+4 of the player record), the competition's pull on it,
// the contract review it may ask for, and the ability held to the record's limit (+6); then the ratings by branches on the rate of progress (pass B), and by the
// person's age band, the two closing calls 0x100c2800 and 0x100da5b0 (pass C). Returns r3: one byte, the final rate's nonzero test, 0 after the missing-record assertion.
std::uint32_t develop_person(Cpu&, std::uint32_t person);

// Block `daily` (game_unit_daily*.cpp, a draft written in sections): the daily pass over the people.
// 0x1011c330: for each person but the last record whose +0xc word is set and whose contract row is not of kind 2: the contract and
// club lookups, then the person's day (the player arms, the develop call 0x10131e10, the staff and contract passes). At the end,
// when a pass asked for it, the progress table's rows are sorted and held to their limits. No result.
void daily_pass(Cpu&);
}
