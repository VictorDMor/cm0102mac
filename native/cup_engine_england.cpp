// The cup engine's English profiles: ENG_CHARITY.CPP (the Charity Shield), ENG_FA_TROPHY.CPP (the FA Trophy, whose class also
// runs the 00/01 Conference Cup), ENG_CC_CUP.CPP (the League Cup), ENG_FA_CUP.CPP and ENG_AUTO_CUP.CPP (the Auto Windscreens Shield,
// drafts), each a Binding to the shipped binary and its Rules per edition. The sites and the calendars are
// generated from the listing (.local/rewrites/eng_cups/work/gen.py).
#include "cup_engine_detail.hpp"
#include "english_cup_rules_389.hpp"

namespace cm::aot::cup_engine {
namespace {
#include "cup_engine_england_sites.inc"
#include "cup_engine_england_calendar.inc"

// The levels of the English pyramid (1 the Premier League ... 5 the Conference, 6 the lower division) and the FA Cup's cell.
constexpr std::array<std::int32_t, level_count> english_levels{-0x67a0, -0x67a4, -0x67a8, -0x67ac, -0x6874, -0x7a0c};
constexpr std::int32_t fa_cup_cell = -0x6918, conference_cup_cell = -0x687c, record_count_cell = -0x7b64;

using Kind = EntryRule::Kind;
// The champion and the FA Cup winner; the champion's runner-up when they are the same club.
constexpr EntryRule charity_entry[] = {
    {.kind = Kind::placed, .competition = Competition::level_1, .place = 0},
    {.kind = Kind::placed, .competition = Competition::fa_cup, .same_competition = Competition::level_1, .place = 0, .same_place = 1},
};
// Ten drawn from up to 100 clubs of the nation outside the six levels, then the Conference's clubs to 32.
constexpr EntryRule fa_trophy_entry[] = {
    {.kind = Kind::random_outside, .level = 6, .pool = 100, .take = 10},
    {.kind = Kind::division, .level = 5},
};
// 00/01: the ten best-ranked of up to 50 lower-division clubs (the first tenth shuffled), then the Conference's.
constexpr EntryRule fa_trophy_389_entry[] = {
    {.kind = Kind::ranked_draw, .level = 6, .need_level = 5, .pool = 50, .take = 10, .need = 22},
    {.kind = Kind::division, .level = 5},
};
// 00/01 Conference Cup: the Conference's 22, promoted first, those down from the Third Division last, the rest by rank.
constexpr EntryRule conference_cup_389_entry[] = {
    {.kind = Kind::moved_order, .level = 5, .from_below = 6, .from_above = 4},
};
// The League Cup: the four divisions' clubs, the Third Division first; a club in a European competition joins later (the
// European entrants, counted in +0xb4 and capped at 12, move the first rounds' counts: league_cup_rounds' per_extra). Seeds
// by the previous division and place; then sorted by seed, each row's byte its tier (1 Premier League, 2 First Division, 3 the rest).
constexpr EntryRule league_cup_entry[] = {
    {.kind = Kind::division, .level = 4, .defer_european = true},
    {.kind = Kind::division, .level = 3, .defer_european = true},
    {.kind = Kind::division, .level = 2, .defer_european = true, .seed_by_previous = {0x46, 0x28}},
    {.kind = Kind::division, .level = 1, .defer_european = true, .seed_by_previous = {0x78, 0x64}},
    {.kind = Kind::deferred_european, .level = 4, .seed = 0x78, .cap = 12},
};
// The FA Cup (ENG_FA_CUP.CPP; the listing settles the design's open points): 38 non-league qualifiers drawn from up to 300
// English clubs in no level (0x104c49a0's byte 0x26, the pool cap 0x12c at 0x104c4ce4), 22 Conference clubs (0x16), then the FA
// Trophy's winner and runner-up (TOC -0x6878, places 0 and 1: 0x104c4c24/0x104c4c48) when the nation's record has flag 4
// (0x104c4b88) or in 2001 (0x104c4b94; else the club table's first club if in the Conference), each taking a place of its group
// (0x104c4e8c: 37; 0x104c4da8: 21); the Third, Second and First Divisions (then 60 swaps among the last 24 rows, 0x104c5620),
// the Premier League; the club world championship's English clubs (TOC -0x6960) enter last. 1999: a single such club withdraws
// unless its manager kept it in (the flag byte 2), the field one short (0x104c4ab4..0x104c4aec, 0x104c5808); the notice on
// 1 Sep 1999 to the human manager of the club at TOC -0x7310 (0x104c60d8..0x104c6198). Set up on 3 September (0x104c61b0).
constexpr EntryRule fa_cup_entry[] = {
    {.kind = Kind::qualifiers, .competition = Competition::fa_trophy, .level = 5, .from_below = 6, .pool = 300, .take = 38,
     .take_level = 22},
    {.kind = Kind::division, .level = 4, .exclude_finalists = true, .exclude_held = true},
    {.kind = Kind::division, .level = 3, .exclude_held = true},
    {.kind = Kind::division, .level = 2, .exclude_held = true},
    {.kind = Kind::shuffle_tail, .pool = 24, .swaps = 60},
    {.kind = Kind::division, .level = 1, .exclude_held = true},
    {.kind = Kind::held_entrants},
};
constexpr HeldEntrants fa_cup_held{.competition_cell = -0x6960, .defaults_cell = -0x4654, .most = 2, .withdrawal_season = 1999, .stays = 2};
constexpr DatedNews fa_cup_news{.day = 1, .month = 9, .year = 1999, .club_cell = -0x7310, .kind = 0x28};
using Init = ExtraByte::Init;
// The League Cup's European count (cleared before the save is read, read whole or the assertion); the FA Cup's held count,
// withdrawn byte and 1999 flag (set only on a fresh cup; the flag cleared each season and absent from saves up to version 0x3e001,
// where it reads 3).
constexpr ExtraByte league_cup_extras[] = {{Init::before_load, 0xb4, 0, false, 0, 0}};
constexpr ExtraByte fa_cup_extras[] = {
    {Init::fresh, 0xb5, 0, false, 0, 0}, {Init::fresh, 0xb6, 1, false, 0, 0}, {Init::fresh, 0xb4, 0, true, 0x3e001, 3}};
constexpr auto conference_cup_389_rounds = [] {
    std::array<CupRound, english_rules::conference_cup_389.rounds.size()> rounds{};
    for (unsigned n = 0; n < rounds.size(); ++n) rounds[n] = cup_round(english_rules::conference_cup_389.rounds[n], n);
    return rounds;
}();

const Rules* charity_select(const CompetitionRules& rules, bool) { return rules.english_cups.charity; }
const Rules* fa_cup_select(const CompetitionRules& rules, bool) { return rules.english_cups.fa_cup; }
const Rules* league_cup_select(const CompetitionRules& rules, bool) { return rules.english_cups.league_cup; }
const Rules* auto_cup_select(const CompetitionRules& rules, bool) { return rules.english_cups.auto_cup; }
const Rules* fa_trophy_select(const CompetitionRules& rules, bool alternate) {
    return alternate && rules.english_cups.conference_cup ? rules.english_cups.conference_cup : rules.english_cups.fa_trophy;
}

// The Auto Windscreens Shield (ENG_AUTO_CUP.CPP): 56 clubs, the Second and Third Divisions' (48), the first Conference club relegated
// from the Third Division, and the rest from the Conference and the clubs outside the levels (drawn: 0x104c11a0..0x104c12bc) or,
// with the nation record's flag 4, the Conference's clubs by place from 6th (0x104c10c8..0x104c119c); sorted, the first half is the
// northern section's stage (0x104c1380, stage 0, code 0x41e), the second the cup's own (0x104c0930, code 0x41d); the section winners
// meet in the final (0x104c1620, stage 1).
constexpr CupStage auto_cup_stages[] = {{0x41e, auto_cup_rounds, 0, 0}, {0, auto_cup_rounds_1, 1, 5}};
constexpr Sections auto_cup_sections{.pool = 56, .section = 28, .levels = {3, 4}, .came_down_to = 5, .came_down_from = 4,
                                     .ranked_flag = 4, .drawn_pool = 30, .outside_level = 6, .first_place = 6, .region = 0xf,
                                     .section_stage = {0, 1, -1}, .final_stage = {1, 1, 0x14}, .final_at = 1,
                                     .winner_honour = {0, 0x96, 0x5a}, .share = {1, 0x50, 5}, .first_place_after = 3, .place_step = 2};
constexpr SectionsBinding auto_cup_binding{.pool = 0xb4, .pool_size = 0xb8, .region = 0x4b, .pool_order = -0x6130, .half_order = -0x6134,
                                           .rank_order = -0x6188, .reserved_cell = -0x7b04, .rating = 0x1ec, .list = 0x60, .winner_text = 0x24};
}

namespace england {
const Rules auto_cup_rules{.rounds = auto_cup_rounds, .entrants = 28, .entry = {}, .prize = 400000, .bench = 5, .substitutes = 3,
                           .code = 0x41d, .stages = auto_cup_stages, .sections = &auto_cup_sections};
const Rules charity_rules{.rounds = charity_rounds, .entrants = 2, .entry = charity_entry, .prize = 300000, .bench = 7, .substitutes = 5};
const Rules fa_trophy_rules{.rounds = fa_trophy_rounds, .entrants = 32, .entry = fa_trophy_entry, .prize = 300000, .bench = 3,
                            .substitutes = 3};
const Rules fa_trophy_389_rules{.rounds = fa_trophy_rounds, .entrants = 32, .entry = fa_trophy_389_entry,
                                .failure = EntryFailure::release, .prize = 300000, .bench = 3, .substitutes = 3};
const Rules conference_cup_389_rules{.rounds = conference_cup_389_rounds, .entrants = std::uint16_t(english_rules::conference_cup_389.entrants),
                                     .entry = conference_cup_389_entry, .failure = EntryFailure::release, .sites = RuleSites::exit,
                                     .prize = 300000, .bench = 3, .substitutes = 3, .absent_from_old_saves = true};

const Rules league_cup_rules{.rounds = league_cup_rounds, .entrants = 92, .entry = league_cup_entry,
                             .order = {.sort = EntrantSort::by_seed_then_tier, .tier = {1, 2}, .other_tier = 3},
                             .setup = SetupPolicy::season_year_start, .prize = 1000000};
const Rules fa_cup_rules{.rounds = fa_cup_rounds, .entrants = 152, .entry = fa_cup_entry, .setup = SetupPolicy::dated,
                         .setup_day = {3, 9, false, -1}, .setup_failure = 1, .draw_first_round = true, .news = &fa_cup_news,
                         .held = &fa_cup_held, .finalists_season = 2001, .finalists_flag = 4, .prize = 2000000};
const Profile charity{
    .binding = {.entries = {0x104c3280, 0x104c3560, 0x104c3a70, 0x104c3650, 0x104c3cc0, 0x104c37e0, 0, 0, 0, 0, 0, 0, 0},
                .vtable_slot = -0x6120, .pool_slot = -0x4664, .text = {0, 0x10, 0x1d}, .sites = charity_sites,
                .setup_test = SetupTest::negative, .start_registers = {5, 7, 1, -1, 0, leave},
                .calendar_registers = {6, 1, 0, leave, leave, leave, leave}, .level_cells = english_levels,
                .fa_cup_cell = fa_cup_cell, .alternate_record_cell = 0, .record_count_cell = record_count_cell, .exit = 0,
                .calendar_exit = 0},
    .competition = RuleCompetition::english_charity, .select = charity_select, .original = &charity_rules};
const Profile fa_trophy{
    .binding = {.entries = {0x104c6930, 0x104c6c00, 0x104c7480, 0x104c6cf0, 0x104c76d0, 0x104c7150, 0, 0, 0, 0, 0, 0, 0},
                .vtable_slot = -0x6118, .pool_slot = -0x464c, .text = {0, 0x12, 0x1f}, .sites = fa_trophy_sites,
                .setup_test = SetupTest::zero, .start_registers = {3, 1, -1, 0, leave, leave},
                .calendar_registers = {3, 1, 2, 6, 0, leave, leave}, .level_cells = english_levels,
                .fa_cup_cell = fa_cup_cell, .alternate_record_cell = conference_cup_cell, .record_count_cell = record_count_cell,
                .exit = 0x104c746c, .calendar_exit = 0x104c712c},
    .competition = RuleCompetition::fa_trophy, .select = fa_trophy_select, .original = &fa_trophy_rules};
const Profile league_cup{
    .binding = {.entries = {0x104c1d00, 0x104c1fe0, 0x104c2ef0, 0x104c20d0, 0x104c3140, 0x104c2940, 0x104c26f0, 0x104c31a0, 0x104c3250, 0, 0, 0, 0},
                .vtable_slot = -0x6124, .pool_slot = -0x4668, .text = {0, 0xf, 0x1c}, .sites = league_cup_sites,
                .setup_test = SetupTest::negative, .start_registers = {1, -1, 0, leave, leave, leave},
                .calendar_registers = {1, 2, 3, 0, 6, leave, leave}, .level_cells = english_levels,
                .fa_cup_cell = fa_cup_cell, .alternate_record_cell = 0, .record_count_cell = record_count_cell, .exit = 0,
                .calendar_exit = 0, .extras = league_cup_extras, .extras_checked = true, .count_byte = 0xb4,
                .entrant_order_cell = -0x6128},
    .competition = RuleCompetition::english_league_cup, .select = league_cup_select, .original = &league_cup_rules};
const Profile fa_cup{
    .binding = {.entries = {0x104c3d20, 0x104c4010, 0x104c5dd0, 0x104c4100, 0x104c6020, 0x104c4930, 0x104c6080, 0x104c6400, 0x104c64a0,
                            0x104c5850, 0x104c6510, 0x104c65a0, 0x104c67a0},
                .vtable_slot = -0x611c, .pool_slot = -0x4650, .text = {0, 0xf, 0x1c}, .sites = fa_cup_sites,
                .setup_test = SetupTest::negative, .start_registers = {1, -1, 0, leave, leave, leave},
                .calendar_registers = {0x1e8480, 1, 2, 6, 3, 0, leave}, .level_cells = english_levels, .fa_cup_cell = fa_cup_cell,
                .fa_trophy_cell = -0x6878, .random_constants = -0x4658, .alternate_record_cell = 0,
                .record_count_cell = record_count_cell, .exit = 0, .calendar_exit = 0, .extras = fa_cup_extras, .count_byte = 0xb5,
                .withdrawn_byte = 0xb6, .flag_byte = 0xb4,
                .reloaded_format_roles = 1u << unsigned(Role::select_entrants)},
    .competition = RuleCompetition::english_fa_cup, .select = fa_cup_select, .original = &fa_cup_rules};
const Profile auto_cup{
    .binding = {.entries = {0x104bfd60, 0x104c0120, 0x104c0a50, 0x104c0280, 0x104c0e60, 0x104c0930, 0, 0, 0, 0, 0, 0, 0, 0x104c1560,
                            0x104c0ec0, 0x104c1870, 0x104c0800, 0x104c19d0, 0x104c1c70, 0x104c0f00, 0x104c1380, 0x104c1620},
                .vtable_slot = -0x612c, .pool_slot = -0x466c, .text = {0, 0x11, 0x1e}, .sites = auto_cup_sites,
                .setup_test = SetupTest::zero, .start_registers = {5, 9, 1, 2, -1, 0},
                .calendar_registers = {1, 2, 6, 0x83, 0, leave, leave}, .level_cells = english_levels, .fa_cup_cell = fa_cup_cell,
                .alternate_record_cell = 0, .record_count_cell = record_count_cell, .exit = 0, .calendar_exit = 0,
                .sections = &auto_cup_binding, .stage_in_r8 = true, .calendar_flag_in_r4 = false},
    .competition = RuleCompetition::english_auto_cup, .select = auto_cup_select, .original = &auto_cup_rules};
}
}
