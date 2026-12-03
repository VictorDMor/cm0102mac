// The English leagues' profiles: ENG_PRM.CPP, ENG_FIRST.CPP, ENG_SECOND.CPP, ENG_THIRD.CPP and ENG_CONF.CPP as Binding (their routines, TOC slots, pools, register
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
constexpr PrizeNews second_later[] = {{2500000}}, second_earlier[] = {{300000}}, third_later[] = {{1000000}}, third_earlier[] = {{200000}};
constexpr DatedPrizeNews second_news{1999, second_later, second_earlier}, third_news{1999, third_later, third_earlier};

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

// ---- The First Division (ENG_FIRST.CPP) and the Conference (ENG_CONF.CPP) ---------------------------------------------------------
#include "league_engine_england_calendar_first_conference.inc"

// The First Division's playoff: the semi-finals as the lower divisions', the final on 28 May (weekday rule 0, a final: kind 2) at a
// neutral ground.
constexpr KnockoutRound first_playoff_rounds[] = {
    playoff_rounds(28, 0, 0),
    {{17, 4, true, 3}, {28, 4, true, 0}, 2, 4, {150, 1, 0, 3, 0, 5, 2, 1, 0, 0, 0, 1, 0, {0, 0, 0}}}};
constexpr PlayoffStage first_playoff[] = {
    {StagePurpose::promotion, 160, first_playoff_rounds, {5, 2, 4, 3}, 0, 1, 20, 160, false}};
// The withdrawn `expanded` preset (english_rules::expanded: three up, an eight-club playoff), for a season configured with it
// (its stored bytes +0xc0 3 and +0xc1 8): three single-leg rounds in May, the higher seed at home until the neutral final, places
// 4th-11th drawn in a fixed bracket (4/11 v 7/8, 5/10 v 6/9; english_rules::playoff_places), seeds 12 - place. The port's format,
// with no original code: its calendar zeroes the rows and leaves the registers to its last call.
constexpr KnockoutRound expanded_rounds[] = {
    {{7, 4, true, 0}, {12, 4, true, 5}, 1, 0, {120, 0, 8, 0x203, 0, 5, 8, 4, 8, 0, 0, 1, 0, {0, 0, 0}}},
    {{14, 4, true, 0}, {19, 4, true, 5}, 1, 0, {130, 1, 8, 0x203, 0, 5, 4, 2, 0, 0, 0, 1, 0, {0, 0, 0}}},
    {{21, 4, true, 0}, {28, 4, true, 0}, 2, 4, {150, 2, 0, 0x203, 0, 5, 2, 1, 0, 0, 0, 1, 0, {0, 0, 0}}}};
constexpr std::uint8_t expanded_seeds[] = {8, 1, 5, 4, 7, 2, 6, 3};
constexpr PlayoffStage expanded_playoff[] = {
    {StagePurpose::promotion, 160, expanded_rounds, {3, 10, 6, 7, 4, 9, 5, 8}, 0, 1, 20, 160, true, 8, expanded_seeds, 0x60, 1, true,
     false}};
constexpr ResultMarks expanded_marks{{{{4, 12}, {0, 0}}}, {0, 0}, PlayoffMarks::offset, 1, 8, 3};
// The prizes' news: from 2000, the Premier League's clubs, this division's and the Second Division's; before, one amount for all.
constexpr PrizeNews first_later[] = {{5877777, PrizeNews::Record::cell, -0x67a0}, {4100000, PrizeNews::Record::own},
                                     {4100000, PrizeNews::Record::cell, -0x67a8}},
                    first_earlier[] = {{1000000}};
constexpr DatedPrizeNews first_news{1999, first_later, first_earlier};

constexpr Rules first_rules(std::span<const PlayoffStage> stages, ResultMarks result, const StoredFormat* stored) {
    auto rules = lower_rules(table(2, 3, PromotionField::shipped), stages, result, 70000, &first_news, 0, 0);
    rules.table.promotion_source = {PromotionField::automatic, PromotionField::playoff_clubs, PromotionField::shipped,
                                    PromotionField::shipped};
    rules.calendar = first_opening;
    rules.december = &first_december;
    rules.stored = stored;
    return rules;
}
constexpr Rules first_expanded_rules = first_rules(expanded_playoff, expanded_marks, nullptr);
constexpr StoredFormat first_expanded{3, 8, &first_expanded_rules};

// The Conference: 22 clubs, one up (the registry's conference_promoted) and three down, no +0x4c; its knockout calendar (stage 0:
// three rounds, the final on 26 May) is there but no stage is made (stage count 0). Prizes 5,000; each club's payment of 100,000
// (none in the 2000/01 data, which also has no TV kickoff slots and no knockout calendar).
constexpr KnockoutRound conference_rounds[] = {
    {{7, 4, true, 0}, {12, 4, true, 5}, 1, 0, {130, 0, 0, 0x204, 3, 5, 4, 2, 4, 0, 0, 2, 4, {0, 0, 0}}},
    {{17, 4, true, 3}, {19, 4, true, 5}, 1, 0, {150, 1, 0, 0x204, 3, 5, 2, 1, 0, 0, 0, 2, 4, {0, 0, 0}}},
    {{24, 4, true, 3}, {26, 4, true, 5}, 1, 4, {360, 2, 0, 3, 0, 5, 2, 1, 1, 4, 0, 1, 0, {0, 0, 0}}}};
constexpr PlayoffStage conference_knockout[] = {{StagePurpose::promotion, 160, conference_rounds, {}, 0, 1, 20, 160, false}};
constexpr Rules conference_format(bool tv_slots, std::span<const PlayoffStage> stages, std::uint32_t payment) {
    auto format = table(1, 3, PromotionField::shipped);
    format.playoff_clubs = 0;
    format.byte_4c = -1;
    format.promotion_source = {PromotionField::conference_promoted, PromotionField::shipped, PromotionField::shipped,
                               PromotionField::shipped};
    Rules rules{22, format, 0, conference_opening, stages, {}, ChampionCup::none, MovePlaces::table, marks(1)};
    rules.prize_pool = 5000;
    rules.prize_news = payment;
    rules.december = &conference_december;
    rules.stage_count = 0;
    rules.tv_kickoff_slots = tv_slots;
    rules.ground_capacity = 1000;
    rules.ground_seats = 600;
    return rules;
}

// ---- The Premier League (ENG_PRM.CPP): the season driver of the English divisions ----------------------------------------------
#include "league_engine_england_calendar_premier.inc"

// The rollover it drives (PyramidExchange::english_conference): link_divisions prepares itself and the three divisions below
// (+0xac), joins each pair with r7 its mode, then with the Conference in the game prepares it and promotes its champion behind the
// ground test; the exchanges with the Conference's side (rank_pass_1 without it, rank_pass_2 with it); after its own set-up and
// +0x64, the club-byte limits on the Third (1, 3, -3, 1) and the Conference (2, 0, -3, 1) and the lower seasons.
constexpr std::uint8_t premier_prepared[] = {0, 1, 2, 3}, premier_prepared_optional[] = {4};
constexpr Exchange premier_exchanges[] = {{0, 1, 1, 0xffffffffu, 0xffffffffu, true},
                                         {1, 2, 1, 0xffffffffu, 0xffffffffu, true},
                                         {2, 3, 1, 0xffffffffu, 0xffffffffu, true}};
constexpr LevelLimit premier_limits[] = {{3, 1, 3, 0xfffffffdu, 1}, {4, 2, 0, 0xfffffffdu, 1, true}};
constexpr std::uint8_t premier_seasons[] = {1, 2, 3}, premier_seasons_optional[] = {4};
constexpr Pyramid english_pyramid{
    .optional_level = 4, .prepared = premier_prepared, .prepared_optional = premier_prepared_optional,
    .exchanges = premier_exchanges, .exchanges_optional = {}, .unplayed = {}, .unplayed_optional = {}, .groups = {},
    .groups_optional = {}, .limited = {}, .limited_optional = {}, .limit = {}, .seasons = premier_seasons,
    .seasons_optional = premier_seasons_optional, .exchange = PyramidExchange::english_conference,
    .level_limits = premier_limits, .refresh_before_seasons = true};
// The levels' id cells: the Premier League, the First, Second and Third Divisions, the Conference.
constexpr std::int32_t english_level_cells[] = {-0x67a0, -0x67a4, -0x67a8, -0x67ac, -0x6874};
constexpr PyramidBinding english_levels{english_level_cells, -0x7a10, 0, {}, {}, {}, {}};

// configure: two legs, 3 and 1 points, goal difference, goals scored, wins; three down (the registry's premier_relegated),
// +0x4c 2; no bench bytes (the registry's named reserves instead).
constexpr TableRules premier_table{2, 1, 3, 1, 2, {tie_break::goal_difference, tie_break::goals_scored, tie_break::wins, 0}, 3, 0, 0, 0,
                                   3, 0, 0, 0, 2, -1, true,
                                   {PromotionField::shipped, PromotionField::shipped, PromotionField::shipped, PromotionField::premier_relegated}};
constexpr PrizeNews premier_later[] = {{12000000}}, premier_earlier[] = {{5000000}};
constexpr DatedPrizeNews premier_news{1999, premier_later, premier_earlier};
constexpr Rules premier_rules() {
    Rules rules{20, premier_table, 0, premier_opening, {}, {}, ChampionCup::none, MovePlaces::table, marks(0)};
    rules.playoff_format = PlayoffFormat::none;
    rules.prize_pool = 250000;
    rules.dated_news = &premier_news;
    rules.pyramid = &english_pyramid;
    rules.december = &premier_december;
    rules.premier_named_reserves = true;
    rules.ground_capacity = 10000;
    rules.ground_seats = 10000;
    return rules;
}

#include "league_engine_england_sites.inc"

// The pools: "ENG_SECOND.CPP" (15 bytes) and "ENG_THIRD.CPP" (14), then the format, "Error" and the promotion text.
constexpr PoolText second_text{0, 0xf, 0x1c, 0x22, 0, 0}, third_text{0, 0xe, 0x1b, 0x21, 0, 0};
constexpr StageRegisters playoff_registers[] = {{5, 3, 0, 1, natural, natural}};
constexpr StageRegisters conference_registers[] = {{1, 5, 3, 0, 2, natural}};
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
constexpr Binding first_binding{
    .entries = {0x105267c0, 0x10526af0, 0x10528f20, 0x105291c0, 0x10529280, 0x10526c00, 0x10529470, 0x105295f0, 0x105296d0,
                0x10528e50, 0, 0x10528c60, 0},
    .vtable_slot = -0x6024, .pool_slot = -0x4528, .division_slot = -0x67a4,
    .parent = {-0x67a0}, .next = {-0x67a8}, .champion_cup_slot = 0,
    .configure_link_registers = true, .first_seeds = 0, .schedule_freed_first = false, .text = {0, 0xe, 0x1b, 0x21, 0, 0}, .names = {},
    .sites = english_first_sites, .stage_registers = playoff_registers,
    .ruling_body = 9, .stages_cleared = true, .configure_r10 = 0, .playoffs_set_last_stage = false, .result_r4_kind = false,
    .describe_registers = describe_allocation};
// The Premier League: r5 9 and the vtable in r6 at the start-up call; r8 the First Division's id cell, r9 0, r10 1 at its
// calendar call; its first two lower seasons have the competition table in r4.
constexpr Binding premier_binding{
    .entries = {0x10529840, 0x10529b80, 0x1052be10, 0, 0, 0x10529c20, 0, 0, 0, 0x1052bd60, 0, 0x1052bbc0, 0, 0, 0, 0, 0x1052c770,
                0x1052c190, 0x1052c420, 0, 0, 0},
    .vtable_slot = -0x6020, .pool_slot = -0x451c, .division_slot = -0x67a0,
    .parent = {0}, .next = {-0x67a4}, .champion_cup_slot = 0,
    .configure_link_registers = false, .first_seeds = 0, .schedule_freed_first = false, .text = {0, 0xc, 0x19, 0, 0, 0}, .names = {},
    .sites = english_premier_sites, .stage_registers = {}, .pyramid = &english_levels, .season_r4_table = true,
    .ruling_body = 9, .start_registers = {9, start_vtable, start_caller}, .configure_r10 = 1, .configure_next_cell = true,
    .configure_bench = false, .season_r4_levels = 2, .link_r4_level = 3, .result_r4_kind = false};
// The Conference writes its ground halfwords after the start-up call; configure holds the Third Division's id in r9, -1 in r8 and 0
// in r10 at its calendar call.
constexpr Binding conference_binding{
    .entries = {0x10524600, 0x10524940, 0x10526520, 0, 0, 0x10524a50, 0, 0, 0, 0x10526460, 0, 0x105262f0, 0},
    .vtable_slot = -0x6028, .pool_slot = -0x4530, .division_slot = -0x6874,
    .parent = {-0x67ac}, .next = {0}, .champion_cup_slot = 0,
    .configure_link_registers = true, .first_seeds = 0, .schedule_freed_first = false, .text = {0, 0xd, 0x1a, 0, 0, 0}, .names = {},
    .sites = english_conference_sites, .stage_registers = conference_registers,
    .ruling_body = 9, .stages_cleared = true, .configure_r10 = 0, .playoffs_set_last_stage = false, .ground_after_start = true, .configure_call_r5 = 600,
    .result_r4_kind = false};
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
constexpr Rules first_division_rules = first_rules(first_playoff, marks(2), &first_expanded);
constexpr Rules conference_rules = conference_format(true, conference_knockout, 100000);
constexpr Rules conference_389_rules = conference_format(false, {}, 0);
constexpr Rules premier_league_rules = premier_rules();
static_assert(valid(second_division_rules) && valid(third_division_rules) && valid(first_division_rules) &&
              valid(first_expanded_rules) && valid(conference_rules) && valid(conference_389_rules) && valid(premier_league_rules));

constexpr Profile second_division{second_binding, RuleCompetition::english_leagues, &second_division_rules,
                                  [](const CompetitionRules& rules) { return rules.english_leagues.second_division; }};
constexpr Profile third_division{third_binding, RuleCompetition::english_leagues, &third_division_rules,
                                 [](const CompetitionRules& rules) { return rules.english_leagues.third_division; }};
constexpr Profile first_division{first_binding, RuleCompetition::english_leagues, &first_division_rules,
                                 [](const CompetitionRules& rules) { return rules.english_leagues.first_division; }};
constexpr Profile premier_league{premier_binding, RuleCompetition::english_leagues, &premier_league_rules,
                                 [](const CompetitionRules& rules) { return rules.english_leagues.premier_league; }};
constexpr Profile conference{conference_binding, RuleCompetition::english_leagues, &conference_rules,
                             [](const CompetitionRules& rules) { return rules.english_leagues.conference; }};
}
}
