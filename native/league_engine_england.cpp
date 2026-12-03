// The English leagues' profiles: ENG_SECOND.CPP and ENG_THIRD.CPP as Binding (their routines, TOC slots, pools, register
// allocation) and Rules (the football, as shipped). The two modules are clones: one calendar (46 rounds with seven December
// variants by the date, league_engine_england_calendar.inc), one two-round promotion playoff of four clubs, the same events. They
// differ in their promotion places (Second: two up, the playoff 3rd-6th, four down; Third: three up, the playoff 4th-7th, one down
// as shipped), the final's date, prizes, the Third's ground requirements and its next link (the Conference, when the nation has that
// level). The Third's relegation places are the registry's (EnglandRules::promotion.third_relegated, resolved for the season as
// english_rules::new_season does): CM_ENGLISH_RULES_ORIGINAL restores the shipped one, the cm0102 edition sets three. Read from the
// listing (.local/rewrites/eng_leagues/engine/*.py).
#include "league_engine_detail.hpp"
#include "league_base_table_detail.hpp"

namespace cm::aot::league_engine {
namespace england {
namespace {
namespace tie_break = league_base::table::tie_break;
#include "league_engine_england_calendar.inc"

// The table's December: the pivot is round 22 (16 December's round); its day counted from 1 December picks the block (13..19).
// Every part's round and call sites follow on from the previous part's (one match slot per round).
constexpr CalendarPart december_part(std::span<const LeagueRound> rounds, std::uint16_t site) { return {rounds, 23, site, site}; }
constexpr DecemberRounds lower_december{
    22, 13,
    {december_part(lower_december_0, 23), december_part(lower_december_1, 27), december_part(lower_december_2, 31),
     december_part(lower_december_3, 35), december_part(lower_december_4, 39), december_part(lower_december_5, 43),
     december_part(lower_december_6, 47)},
    december_part(lower_fallback, 51), {lower_closing, 27, 55, 55}};
static_assert(std::size(lower_opening) == 23 && std::size(lower_closing) == 19 && std::size(lower_fallback) == 4);

// The promotion playoff (stage 0, code 160): semi-finals over two legs drawn on 7 May, the final at a neutral ground (the fixture
// word 4) at the end of May. The format rows as the original's stores (CUP.CPP's field names).
constexpr KnockoutRound playoff_rounds(std::uint8_t final_day, std::int8_t final_weekday, std::size_t round) {
    return round == 0 ? KnockoutRound{{7, 4, true, 0}, {12, 4, true, 5}, 1, 0, {130, 0, 0, 0x204, 3, 5, 4, 2, 4, 0, 0, 2, 4, {0, 0, 0}}}
                      : KnockoutRound{{17, 4, true, 3}, {final_day, 4, true, final_weekday}, 1, 4,
                                      {150, 1, 0, 3, 0, 5, 2, 1, 0, 0, 0, 1, 0, {0, 0, 0}}};
}
constexpr KnockoutRound second_playoff_rounds[] = {playoff_rounds(27, 6, 0), playoff_rounds(27, 6, 1)};
constexpr KnockoutRound third_playoff_rounds[] = {playoff_rounds(26, 5, 0), playoff_rounds(26, 5, 1)};
// The entrants (standings rows, entry order: the lowest place first, then the highest, then the two between) and the stage's
// constant stack arguments: type 0, `extra` 1, region 20, the code 160, no seed bytes.
constexpr PlayoffStage second_playoff[] = {
    {StagePurpose::promotion, 160, second_playoff_rounds, {5, 2, 4, 3}, 0, 1, 20, 160, false}};
constexpr PlayoffStage third_playoff[] = {
    {StagePurpose::promotion, 160, third_playoff_rounds, {6, 3, 5, 4}, 0, 1, 20, 160, false}};

// configure (+0x94): two legs, three and one points, goal difference, goals scored, wins; five named substitutes, three used;
// +0x4c 2; +0xa8/+0xde left alone.
constexpr TableRules table(std::uint8_t automatic, std::uint8_t relegation, PromotionField relegation_source) {
    return {2, 1, 3, 1, 2, {tie_break::goal_difference, tie_break::goals_scored, tie_break::wins, 0}, 3, automatic, 4, 0, relegation,
            5, 3, 0, 2, -1, false, {PromotionField::shipped, PromotionField::shipped, PromotionField::shipped, relegation_source}};
}
// result_points (+0x70): the playoff places (2nd to 5th of the table, then 3rd to 6th: [first, first + 4)), the stage's places
// 1-3 moved after the automatic ones.
constexpr ResultMarks marks(std::uint8_t automatic) {
    return {{{{std::uint8_t(automatic + 1), std::uint8_t(automatic + 5)}, {0, 0}}}, {0, 0}, PlayoffMarks::offset, 1, 3, automatic};
}
constexpr DatedPrizeNews second_news{1999, 2500000, 300000}, third_news{1999, 1000000, 200000};

constexpr Rules lower_rules(TableRules format, std::span<const PlayoffStage> stages, ResultMarks result, std::uint32_t pool,
                            const DatedPrizeNews* news, std::uint16_t capacity, std::uint16_t seats) {
    Rules rules{24, format, 0, lower_opening, stages, {}, ChampionCup::none, MovePlaces::table, result};
    rules.prize_pool = pool;
    rules.dated_news = news;
    rules.december = &lower_december;
    rules.playoff_events = PlayoffEvents::english;
    rules.table_honour = {160, 130, 30};
    rules.playoff_honour = {160, 150, 15};
    rules.clubs_per_playoff_club = true;
    rules.ground_capacity = capacity;
    rules.ground_seats = seats;
    return rules;
}

#include "league_engine_england_sites.inc"

// The pools: "ENG_SECOND.CPP" (15 bytes) and "ENG_THIRD.CPP" (14), then the format, "Error" and the promotion text.
constexpr PoolText second_text{0, 0xf, 0x1c, 0x22, 0, 0}, third_text{0, 0xe, 0x1b, 0x21, 0, 0};
constexpr StageRegisters playoff_registers[] = {{5, 3, 0, 1, natural, natural}};
using Held = Binding::DescribeHeld;
constexpr Binding::DescribeRegisters describe_allocation{{Held::buffer, Held::clubs, Held::output}, 10, 11, false};

constexpr Binding second_binding{
    .entries = {0x1052c9d0, 0x1052cd00, 0x1052e9e0, 0x1052ec80, 0x1052ed40, 0x1052ce10, 0x1052ef30, 0x1052f0b0, 0x1052f190,
                0x1052e910, 0, 0x1052e770, 0},
    .vtable_slot = -0x601c, .pool_slot = -0x4514, .division_slot = -0x67a8,
    .parent = {-0x67a4}, .next = {-0x67ac}, .champion_cup_slot = 0,
    // configure holds the links in r8 (next) and r9 (parent) and 0 in r10 at its calendar call.
    .configure_link_registers = true, .first_seeds = 0, .schedule_freed_first = false, .text = second_text, .names = {},
    .sites = english_second_sites, .stage_registers = playoff_registers,
    .ruling_body = 9, .stages_cleared = true, .configure_r10 = 0, .playoffs_set_last_stage = false, .result_r4_kind = false, .describe_registers = describe_allocation};
// The Third links on to the Conference only when the nation has that level (bit 4 of the nation's byte +0x120); its constructor
// leaves its ground halfwords in r5 and r6 and the vtable in r7 at the start-up call.
constexpr Binding third_binding{
    .entries = {0x1052f300, 0x1052f650, 0x10531350, 0x105315f0, 0x105316b0, 0x1052f760, 0x105318a0, 0x10531a20, 0x10531b00,
                0x10531260, 0, 0x105310c0, 0},
    .vtable_slot = -0x6018, .pool_slot = -0x450c, .division_slot = -0x67ac,
    .parent = {-0x67a8}, .next = {-0x6874, 4}, .champion_cup_slot = 0,
    .configure_link_registers = false, .first_seeds = 0, .schedule_freed_first = false, .text = third_text, .names = {},
    .sites = english_third_sites, .stage_registers = playoff_registers,
    .ruling_body = 9, .start_registers = {1000, 6000, start_vtable}, .stages_cleared = true, .playoffs_set_last_stage = false,
    .result_r4_kind = false,
    .describe_registers = describe_allocation};
}

// Second Division: prizes 20,000 (news 2,500,000 from 2000, 300,000 before). Third Division: prizes 10,000 (news 1,000,000 /
// 200,000), grounds of 6,000 places with 1,000 seats.
constexpr Rules second_division_rules = lower_rules(table(2, 4, PromotionField::shipped), second_playoff, marks(2), 20000, &second_news, 0, 0);
constexpr Rules third_division_rules = lower_rules(table(3, 1, PromotionField::third_relegated), third_playoff, marks(3), 10000, &third_news,
                                                   6000, 1000);
static_assert(valid(second_division_rules) && valid(third_division_rules));

constexpr Profile second_division{second_binding, RuleCompetition::english_leagues, &second_division_rules,
                                  [](const CompetitionRules& rules) { return rules.english_leagues.second_division; }};
constexpr Profile third_division{third_binding, RuleCompetition::english_leagues, &third_division_rules,
                                 [](const CompetitionRules& rules) { return rules.english_leagues.third_division; }};
}
}
