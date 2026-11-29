#pragma once
// Case helpers for 0x1011c330, the daily pass over the people (game_unit_daily.hpp), shared by its sections' case files.
// One call walks the whole people table (7,661 records in ref-week; a whole call costs about 0.25 s a side), so most cases run the
// whole walk with a few pokes; `through` ends the walk after a chosen person (it pokes the people count; the loop never visits the
// table's last record), and `skipping` clears the filter's +0xc word of a range of people for the call. Every write is undone after
// the case.
#include "game_unit_checks.hpp"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace cm::aot::game_unit_checks::daily_cases {
inline constexpr std::uint32_t entry = 0x1011c330;
inline constexpr std::uint32_t person_size = 0x70;
// The program's TOC (the snapshot's r2 is not it): every case sets r2.
inline constexpr std::uint32_t toc_base = 0x108bba90;
// Callees answered (r3, both sides) because the checker has no host for the files they reach:
// - 0x10748ce0 writes the injury history file (FSMakeFSSpec / HGetVol) when an injury closes, as INJURY.CPP's checks answer it;
// - 0x10305700 (PLAYER_STATS' club appearances, called by s4 at 0x10127158) reads the history archive file for some people
//   (index 652 in ref-week): whole walks answer it 0; a case about s4's use of it runs a walk that ends before such a person.
inline constexpr std::pair<std::uint32_t, std::uint32_t> file_answer{0x10748ce0, 0}, archive_answer{0x10305700, 0};
// The person record's fields the loop's filter reads (game_unit_daily_loop.cpp).
namespace person_at { inline constexpr std::uint32_t id = 0x00, active = 0x0c, player = 0x14, club = 0x24, job = 0x62; }

// The people the loop visits (a nonzero +0xc word and a contract row whose kind is not 2), by index in the table.
std::vector<unsigned> visited(const Scenario& scenario);
// The pooled generator: the cells and the samples. The j-th draw of a call reads the sample at cursor + 2 (j + 1) while that stays
// within the pool; the draw after the last sample refills (0x1077b770: a new salt) and reads from the first sample on.
struct Pool { std::uint32_t cursor_cell, salt_cell, start, end; };
Pool pool(const Scenario& scenario);
// The cursor `back` samples before the pool's last (0: the first draw refills). A whole walk refills hundreds of times, so moving the
// cursor moves every refill to another draw site.
std::vector<Write> cursor_back(const Scenario& scenario, std::uint32_t back);
// Every sample of the pool (and the salt) set: from `seed` (a fixed generator), or one value for all.
std::vector<Write> samples(const Scenario& scenario, std::uint32_t seed, std::uint32_t salt);
std::vector<Write> constant_samples(const Scenario& scenario, std::uint32_t value, std::uint32_t salt);
// The writes that make the call end after the person at index `last` (the people count set to last + 2).
std::vector<Write> through(const Scenario& scenario, unsigned last);
// The writes that make the filter skip every person in [from, to) (their +0xc word cleared for the call).
std::vector<Write> skipping(const Scenario& scenario, unsigned from, unsigned to);
// A whole walk with `memory` written for the call (both file answers).
Case walk(std::string label, std::vector<Write> memory = {});
// A walk that ends after the person at `last`; give `archive_answer` in `answers` for a walk past index 651 in ref-week.
Case window(const Scenario& scenario, unsigned last, std::string label, std::vector<Write> memory = {},
            std::vector<std::pair<std::uint32_t, std::uint32_t>> answers = {file_answer});
}
