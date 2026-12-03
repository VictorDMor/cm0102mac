// The cup engine's English profiles: ENG_CHARITY.CPP (the Charity Shield) and ENG_FA_TROPHY.CPP (the FA Trophy, whose class also
// runs the 00/01 Conference Cup), each a Binding to the shipped binary and its Rules per edition. The sites and the calendars are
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
constexpr auto conference_cup_389_rounds = [] {
    std::array<CupRound, english_rules::conference_cup_389.rounds.size()> rounds{};
    for (unsigned n = 0; n < rounds.size(); ++n) rounds[n] = cup_round(english_rules::conference_cup_389.rounds[n], n);
    return rounds;
}();

const Rules* charity_select(const CompetitionRules& rules, bool) { return rules.english_cups.charity; }
const Rules* fa_trophy_select(const CompetitionRules& rules, bool alternate) {
    return alternate && rules.english_cups.conference_cup ? rules.english_cups.conference_cup : rules.english_cups.fa_trophy;
}
}

namespace england {
const Rules charity_rules{.rounds = charity_rounds, .entrants = 2, .entry = charity_entry, .prize = 300000, .bench = 7, .substitutes = 5};
const Rules fa_trophy_rules{.rounds = fa_trophy_rounds, .entrants = 32, .entry = fa_trophy_entry, .prize = 300000, .bench = 3,
                            .substitutes = 3};
const Rules fa_trophy_389_rules{.rounds = fa_trophy_rounds, .entrants = 32, .entry = fa_trophy_389_entry,
                                .failure = EntryFailure::release, .prize = 300000, .bench = 3, .substitutes = 3};
const Rules conference_cup_389_rules{.rounds = conference_cup_389_rounds, .entrants = std::uint16_t(english_rules::conference_cup_389.entrants),
                                     .entry = conference_cup_389_entry, .failure = EntryFailure::release, .sites = RuleSites::exit,
                                     .prize = 300000, .bench = 3, .substitutes = 3, .absent_from_old_saves = true};

const Profile charity{
    .binding = {.entries = {0x104c3280, 0x104c3560, 0x104c3a70, 0x104c3650, 0x104c3cc0, 0x104c37e0},
                .vtable_slot = -0x6120, .pool_slot = -0x4664, .text = {0, 0x10, 0x1d}, .sites = charity_sites,
                .setup_test = SetupTest::negative, .start_registers = {5, 7, 1, -1, 0},
                .calendar_registers = {6, 1, 0, leave, leave, leave, leave}, .level_cells = english_levels,
                .fa_cup_cell = fa_cup_cell, .alternate_record_cell = 0, .record_count_cell = record_count_cell, .exit = 0,
                .calendar_exit = 0},
    .competition = RuleCompetition::english_charity, .select = charity_select, .original = &charity_rules};
const Profile fa_trophy{
    .binding = {.entries = {0x104c6930, 0x104c6c00, 0x104c7480, 0x104c6cf0, 0x104c76d0, 0x104c7150},
                .vtable_slot = -0x6118, .pool_slot = -0x464c, .text = {0, 0x12, 0x1f}, .sites = fa_trophy_sites,
                .setup_test = SetupTest::zero, .start_registers = {3, 1, -1, 0, leave},
                .calendar_registers = {3, 1, 2, 6, 0, leave, leave}, .level_cells = english_levels,
                .fa_cup_cell = fa_cup_cell, .alternate_record_cell = conference_cup_cell, .record_count_cell = record_count_cell,
                .exit = 0x104c746c, .calendar_exit = 0x104c712c},
    .competition = RuleCompetition::fa_trophy, .select = fa_trophy_select, .original = &fa_trophy_rules};
}
}
