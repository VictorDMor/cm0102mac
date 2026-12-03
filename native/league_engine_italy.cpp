// The Italian series' profiles: ITA_SER_C1A/C1B/C2A/C2B/C2C.CPP as Binding (their routines, TOC slots, pools and
// assertion lines) and Rules (the football, as shipped). The five Serie C modules are clones: one calendar, one
// format and one pair of playoff stages. They differ in their preset fixture lists, in the C1 divisions' champion
// entering the cup of TOC cell -0x6ad4 (the Serie C Super Cup, inferred) with their own move places (+0xac), and in
// the links between the divisions. Read from the listing (.local/rewrites/ita_series/engine/*.py generated the
// calendar and the fixture lists).
#include "league_engine_detail.hpp"
#include "league_base_table_detail.hpp"

namespace cm::aot::league_engine {
namespace italy {
namespace {
// ---- Rules shared by the five Serie C divisions -------------------------------------------------------------------

// The 34 rounds (stage -1 of 0x1054f2f0): Saturday rounds (weekday rule 6, kind 1) and two midweek rounds (kind 2).
// Zero-based months; the second half falls in the season's second year.
constexpr LeagueRound serie_c_calendar[] = {
    {{5, 8, false, 6}, 1}, {{12, 8, false, 6}, 1}, {{19, 8, false, 6}, 1}, {{26, 8, false, 6}, 1},
    {{3, 9, false, 6}, 1}, {{10, 9, false, 6}, 1}, {{17, 9, false, 6}, 1}, {{24, 9, false, 6}, 1},
    {{31, 9, false, 6}, 1}, {{7, 10, false, 6}, 1}, {{14, 10, false, 6}, 1}, {{21, 10, false, 6}, 1},
    {{28, 10, false, 6}, 1}, {{5, 11, false, 6}, 1}, {{12, 11, false, 6}, 1}, {{19, 11, false, 6}, 1},
    {{6, 0, true, 3}, 2}, {{16, 0, true, 6}, 1}, {{23, 0, true, 6}, 1}, {{30, 0, true, 6}, 1}, {{13, 1, true, 6}, 1},
    {{20, 1, true, 6}, 1}, {{27, 1, true, 6}, 1}, {{5, 2, true, 6}, 1}, {{12, 2, true, 6}, 1}, {{19, 2, true, 6}, 1},
    {{26, 2, true, 6}, 1}, {{2, 3, true, 6}, 1}, {{5, 3, true, 2}, 2}, {{9, 3, true, 6}, 1}, {{16, 3, true, 6}, 1},
    {{23, 3, true, 6}, 1}, {{30, 3, true, 6}, 1}, {{7, 4, true, 6}, 1},
};
// The promotion playoff (stage 0): semi-finals and final over two legs, drawn on Mondays in May.
constexpr KnockoutRound promotion_rounds[] = {
    {{8, 4, true, 0}, {21, 4, true, 6}, 1, 0, {0x82, 0, 0, 0xa00, 0x802, 5, 4, 2, 4, 0, 0, 2, 7, {0, 0, 0}}},
    {{29, 4, true, 0}, {4, 5, true, 6}, 1, 0, {0x96, 1, 0, 0x800, 0x802, 5, 2, 1, 0, 0, 0, 2, 7, {0, 0, 0}}},
};
// The playout (stage 1): one two-legged round.
constexpr KnockoutRound playout_rounds[] = {
    {{8, 4, true, 0}, {21, 4, true, 6}, 1, 0, {0xbe, 0, 0, 0x200, 0x800, 5, 4, 2, 4, 0, 0, 2, 7, {0, 0, 0}}},
};
// 2nd-5th (rows 4, 1, 3, 2: 5th meets 2nd, 4th meets 3rd) for promotion; 17th-14th for the playout. The first
// stage's seed bytes are TOC data (-0x36e0 and its clones, all 04 01 03 02), the second's immediates.
constexpr PlayoffStage serie_c_playoffs[] = {
    {StagePurpose::promotion, 0xa0, promotion_rounds, {4, 1, 3, 2}, 0, 1, 0x14},
    {StagePurpose::relegation, 0, playout_rounds, {16, 13, 15, 14}, 1, 1, 0x14},
};
namespace tie_break = league_base::table::tie_break;
// configure (+0x94): two legs, 3 and 1 points, goal difference then goals scored; one club up and a four-club
// playoff, one club down and the playout; seven named substitutes, three used.
constexpr TableRules serie_c_table{2, 1, 3, 1, 2, {tie_break::goal_difference, tie_break::goals_scored, 0},
                                   1, 4, 4, 1, 7, 3, 0x40};
// result_points (+0x70): the promotion playoff's places 2-5 and the playout's 14-17 (inferred).
constexpr ResultMarks serie_c_marks{{{{2, 6}, {14, 18}}}, {14, 16}};

static_assert(std::size(serie_c_calendar) == 34 && std::size(serie_c_playoffs) == 2);

constexpr Rules serie_c(PresetFixtures presets, ChampionCup champion, MovePlaces moves) {
    return {18, serie_c_table, 0, serie_c_calendar, serie_c_playoffs, presets, champion, moves, serie_c_marks};
}

// ---- The preset fixture lists (each module's own) -----------------------------------------------------------------

// The club names of ITA_SER_C1A.CPP's string pool the preset fixtures pass (pool offsets).
constexpr PooledName c1a_names[] = {
    {"Albinoleffe", 0x81}, {"Carrarese", 0x8d}, {"Alzano", 0x97}, {"Arezzo", 0x9e}, {"Cesena", 0xa5},
    {"Livorno", 0xac}, {"Lumezzane", 0xb4}, {"Lecco", 0xbe}, {"Pisa", 0xc4}, {"Treviso", 0xc9}, {"Reggiana", 0xd1},
    {"Triestina", 0xda}, {"Spal", 0xe4}, {"Padova", 0xe9}, {"Spezia", 0xf0}, {"Monza", 0xf7}, {"Varese", 0xfd},
    {"Lucchese", 0x104},
};
// Serie C1A: the 2001/02 fixture list, nine matches a round (zero-based months, as DATE.CPP takes them).
constexpr PresetDate c1a_dates[] = {
    {2, 8, 2001}, {9, 8, 2001}, {16, 8, 2001}, {23, 8, 2001}, {30, 8, 2001}, {7, 9, 2001}, {14, 9, 2001},
    {21, 9, 2001}, {28, 9, 2001}, {4, 10, 2001}, {11, 10, 2001}, {18, 10, 2001}, {25, 10, 2001}, {2, 11, 2001},
    {9, 11, 2001}, {16, 11, 2001}, {23, 11, 2001}, {6, 0, 2002}, {13, 0, 2002}, {20, 0, 2002}, {27, 0, 2002},
    {3, 1, 2002}, {10, 1, 2002}, {17, 1, 2002}, {3, 2, 2002}, {10, 2, 2002}, {17, 2, 2002}, {24, 2, 2002},
    {30, 2, 2002}, {7, 3, 2002}, {14, 3, 2002}, {21, 3, 2002}, {28, 3, 2002}, {5, 4, 2002},
};
constexpr Pairing c1a_pairings[] = {
    // round 1: 2 Sep 2001
    {"Albinoleffe", "Carrarese"}, {"Alzano", "Arezzo"}, {"Cesena", "Livorno"}, {"Lumezzane", "Lecco"},
    {"Pisa", "Treviso"}, {"Reggiana", "Triestina"}, {"Spal", "Padova"}, {"Spezia", "Monza"}, {"Varese", "Lucchese"},
    // round 2: 9 Sep 2001
    {"Arezzo", "Pisa"}, {"Carrarese", "Spal"}, {"Lecco", "Albinoleffe"}, {"Livorno", "Varese"},
    {"Lucchese", "Lumezzane"}, {"Monza", "Cesena"}, {"Padova", "Reggiana"}, {"Treviso", "Spezia"},
    {"Triestina", "Alzano"},
    // round 3: 16 Sep 2001
    {"Albinoleffe", "Triestina"}, {"Alzano", "Spezia"}, {"Arezzo", "Livorno"}, {"Carrarese", "Padova"},
    {"Cesena", "Reggiana"}, {"Lumezzane", "Monza"}, {"Pisa", "Lucchese"}, {"Spal", "Lecco"}, {"Varese", "Treviso"},
    // round 4: 23 Sep 2001
    {"Lecco", "Cesena"}, {"Livorno", "Spal"}, {"Lucchese", "Carrarese"}, {"Monza", "Pisa"}, {"Padova", "Albinoleffe"},
    {"Reggiana", "Alzano"}, {"Spezia", "Varese"}, {"Treviso", "Lumezzane"}, {"Triestina", "Arezzo"},
    // round 5: 30 Sep 2001
    {"Albinoleffe", "Reggiana"}, {"Alzano", "Monza"}, {"Arezzo", "Padova"}, {"Carrarese", "Livorno"},
    {"Cesena", "Treviso"}, {"Lecco", "Triestina"}, {"Pisa", "Spezia"}, {"Spal", "Lucchese"}, {"Varese", "Lumezzane"},
    // round 6: 7 Oct 2001
    {"Alzano", "Varese"}, {"Lucchese", "Lecco"}, {"Lumezzane", "Cesena"}, {"Monza", "Arezzo"},
    {"Padova", "Triestina"}, {"Pisa", "Albinoleffe"}, {"Reggiana", "Livorno"}, {"Spezia", "Carrarese"},
    {"Treviso", "Spal"},
    // round 7: 14 Oct 2001
    {"Albinoleffe", "Lucchese"}, {"Arezzo", "Varese"}, {"Carrarese", "Reggiana"}, {"Cesena", "Spezia"},
    {"Lecco", "Alzano"}, {"Livorno", "Pisa"}, {"Padova", "Treviso"}, {"Spal", "Monza"}, {"Triestina", "Lumezzane"},
    // round 8: 21 Oct 2001
    {"Cesena", "Arezzo"}, {"Lumezzane", "Albinoleffe"}, {"Monza", "Padova"}, {"Pisa", "Alzano"},
    {"Reggiana", "Lucchese"}, {"Spezia", "Lecco"}, {"Treviso", "Carrarese"}, {"Triestina", "Livorno"},
    {"Varese", "Spal"},
    // round 9: 28 Oct 2001
    {"Albinoleffe", "Treviso"}, {"Alzano", "Cesena"}, {"Arezzo", "Lumezzane"}, {"Carrarese", "Monza"},
    {"Lecco", "Reggiana"}, {"Livorno", "Padova"}, {"Lucchese", "Triestina"}, {"Spal", "Spezia"}, {"Varese", "Pisa"},
    // round 10: 4 Nov 2001
    {"Cesena", "Varese"}, {"Livorno", "Lucchese"}, {"Lumezzane", "Pisa"}, {"Monza", "Albinoleffe"},
    {"Padova", "Lecco"}, {"Reggiana", "Spal"}, {"Spezia", "Arezzo"}, {"Treviso", "Alzano"},
    {"Triestina", "Carrarese"},
    // round 11: 11 Nov 2001
    {"Albinoleffe", "Livorno"}, {"Alzano", "Lumezzane"}, {"Arezzo", "Treviso"}, {"Lecco", "Carrarese"},
    {"Lucchese", "Padova"}, {"Pisa", "Cesena"}, {"Spal", "Triestina"}, {"Spezia", "Reggiana"}, {"Varese", "Monza"},
    // round 12: 18 Nov 2001
    {"Albinoleffe", "Spal"}, {"Carrarese", "Pisa"}, {"Livorno", "Lecco"}, {"Lucchese", "Arezzo"},
    {"Lumezzane", "Spezia"}, {"Padova", "Alzano"}, {"Reggiana", "Varese"}, {"Treviso", "Monza"},
    {"Triestina", "Cesena"},
    // round 13: 25 Nov 2001
    {"Alzano", "Albinoleffe"}, {"Arezzo", "Reggiana"}, {"Cesena", "Padova"}, {"Lumezzane", "Carrarese"},
    {"Monza", "Lucchese"}, {"Pisa", "Spal"}, {"Spezia", "Livorno"}, {"Treviso", "Triestina"}, {"Varese", "Lecco"},
    // round 14: 2 Dec 2001
    {"Albinoleffe", "Varese"}, {"Carrarese", "Alzano"}, {"Lecco", "Arezzo"}, {"Livorno", "Monza"},
    {"Lucchese", "Treviso"}, {"Padova", "Pisa"}, {"Reggiana", "Lumezzane"}, {"Spal", "Cesena"},
    {"Triestina", "Spezia"},
    // round 15: 9 Dec 2001
    {"Alzano", "Spal"}, {"Arezzo", "Albinoleffe"}, {"Cesena", "Carrarese"}, {"Lumezzane", "Livorno"},
    {"Monza", "Lecco"}, {"Pisa", "Triestina"}, {"Spezia", "Lucchese"}, {"Treviso", "Reggiana"}, {"Varese", "Padova"},
    // round 16: 16 Dec 2001
    {"Albinoleffe", "Cesena"}, {"Carrarese", "Arezzo"}, {"Lecco", "Pisa"}, {"Livorno", "Treviso"},
    {"Lucchese", "Alzano"}, {"Padova", "Spezia"}, {"Reggiana", "Monza"}, {"Spal", "Lumezzane"},
    {"Triestina", "Varese"},
    // round 17: 23 Dec 2001
    {"Alzano", "Livorno"}, {"Arezzo", "Spal"}, {"Cesena", "Lucchese"}, {"Lumezzane", "Padova"},
    {"Monza", "Triestina"}, {"Pisa", "Reggiana"}, {"Spezia", "Albinoleffe"}, {"Treviso", "Lecco"},
    {"Varese", "Carrarese"},
    // round 18: 6 Jan 2002
    {"Carrarese", "Albinoleffe"}, {"Arezzo", "Alzano"}, {"Livorno", "Cesena"}, {"Lecco", "Lumezzane"},
    {"Treviso", "Pisa"}, {"Triestina", "Reggiana"}, {"Padova", "Spal"}, {"Monza", "Spezia"}, {"Lucchese", "Varese"},
    // round 19: 13 Jan 2002
    {"Pisa", "Arezzo"}, {"Spal", "Carrarese"}, {"Albinoleffe", "Lecco"}, {"Varese", "Livorno"},
    {"Lumezzane", "Lucchese"}, {"Cesena", "Monza"}, {"Reggiana", "Padova"}, {"Spezia", "Treviso"},
    {"Alzano", "Triestina"},
    // round 20: 20 Jan 2002
    {"Triestina", "Albinoleffe"}, {"Spezia", "Alzano"}, {"Livorno", "Arezzo"}, {"Padova", "Carrarese"},
    {"Reggiana", "Cesena"}, {"Monza", "Lumezzane"}, {"Lucchese", "Pisa"}, {"Lecco", "Spal"}, {"Treviso", "Varese"},
    // round 21: 27 Jan 2002
    {"Cesena", "Lecco"}, {"Spal", "Livorno"}, {"Carrarese", "Lucchese"}, {"Pisa", "Monza"}, {"Albinoleffe", "Padova"},
    {"Alzano", "Reggiana"}, {"Varese", "Spezia"}, {"Lumezzane", "Treviso"}, {"Arezzo", "Triestina"},
    // round 22: 3 Feb 2002
    {"Reggiana", "Albinoleffe"}, {"Monza", "Alzano"}, {"Padova", "Arezzo"}, {"Livorno", "Carrarese"},
    {"Treviso", "Cesena"}, {"Triestina", "Lecco"}, {"Spezia", "Pisa"}, {"Lucchese", "Spal"}, {"Lumezzane", "Varese"},
    // round 23: 10 Feb 2002
    {"Varese", "Alzano"}, {"Lecco", "Lucchese"}, {"Cesena", "Lumezzane"}, {"Arezzo", "Monza"},
    {"Triestina", "Padova"}, {"Albinoleffe", "Pisa"}, {"Livorno", "Reggiana"}, {"Carrarese", "Spezia"},
    {"Spal", "Treviso"},
    // round 24: 17 Feb 2002
    {"Lucchese", "Albinoleffe"}, {"Varese", "Arezzo"}, {"Reggiana", "Carrarese"}, {"Spezia", "Cesena"},
    {"Alzano", "Lecco"}, {"Pisa", "Livorno"}, {"Treviso", "Padova"}, {"Monza", "Spal"}, {"Lumezzane", "Triestina"},
    // round 25: 3 Mar 2002
    {"Arezzo", "Cesena"}, {"Albinoleffe", "Lumezzane"}, {"Padova", "Monza"}, {"Alzano", "Pisa"},
    {"Lucchese", "Reggiana"}, {"Lecco", "Spezia"}, {"Carrarese", "Treviso"}, {"Livorno", "Triestina"},
    {"Spal", "Varese"},
    // round 26: 10 Mar 2002
    {"Treviso", "Albinoleffe"}, {"Cesena", "Alzano"}, {"Lumezzane", "Arezzo"}, {"Monza", "Carrarese"},
    {"Reggiana", "Lecco"}, {"Padova", "Livorno"}, {"Triestina", "Lucchese"}, {"Spezia", "Spal"}, {"Pisa", "Varese"},
    // round 27: 17 Mar 2002
    {"Varese", "Cesena"}, {"Lucchese", "Livorno"}, {"Pisa", "Lumezzane"}, {"Albinoleffe", "Monza"},
    {"Lecco", "Padova"}, {"Spal", "Reggiana"}, {"Arezzo", "Spezia"}, {"Alzano", "Treviso"},
    {"Carrarese", "Triestina"},
    // round 28: 24 Mar 2002
    {"Livorno", "Albinoleffe"}, {"Lumezzane", "Alzano"}, {"Treviso", "Arezzo"}, {"Carrarese", "Lecco"},
    {"Padova", "Lucchese"}, {"Cesena", "Pisa"}, {"Triestina", "Spal"}, {"Reggiana", "Spezia"}, {"Monza", "Varese"},
    // round 29: 30 Mar 2002
    {"Spal", "Albinoleffe"}, {"Pisa", "Carrarese"}, {"Lecco", "Livorno"}, {"Arezzo", "Lucchese"},
    {"Spezia", "Lumezzane"}, {"Alzano", "Padova"}, {"Varese", "Reggiana"}, {"Monza", "Treviso"},
    {"Cesena", "Triestina"},
    // round 30: 7 Apr 2002
    {"Albinoleffe", "Alzano"}, {"Reggiana", "Arezzo"}, {"Padova", "Cesena"}, {"Carrarese", "Lumezzane"},
    {"Lucchese", "Monza"}, {"Spal", "Pisa"}, {"Livorno", "Spezia"}, {"Triestina", "Treviso"}, {"Lecco", "Varese"},
    // round 31: 14 Apr 2002
    {"Varese", "Albinoleffe"}, {"Alzano", "Carrarese"}, {"Arezzo", "Lecco"}, {"Monza", "Livorno"},
    {"Treviso", "Lucchese"}, {"Pisa", "Padova"}, {"Lumezzane", "Reggiana"}, {"Cesena", "Spal"},
    {"Spezia", "Triestina"},
    // round 32: 21 Apr 2002
    {"Spal", "Alzano"}, {"Albinoleffe", "Arezzo"}, {"Carrarese", "Cesena"}, {"Livorno", "Lumezzane"},
    {"Lecco", "Monza"}, {"Triestina", "Pisa"}, {"Lucchese", "Spezia"}, {"Reggiana", "Treviso"}, {"Padova", "Varese"},
    // round 33: 28 Apr 2002
    {"Cesena", "Albinoleffe"}, {"Arezzo", "Carrarese"}, {"Pisa", "Lecco"}, {"Treviso", "Livorno"},
    {"Alzano", "Lucchese"}, {"Spezia", "Padova"}, {"Monza", "Reggiana"}, {"Lumezzane", "Spal"},
    {"Varese", "Triestina"},
    // round 34: 5 May 2002
    {"Livorno", "Alzano"}, {"Spal", "Arezzo"}, {"Lucchese", "Cesena"}, {"Padova", "Lumezzane"},
    {"Triestina", "Monza"}, {"Reggiana", "Pisa"}, {"Albinoleffe", "Spezia"}, {"Lecco", "Treviso"},
    {"Carrarese", "Varese"},
};
// The club names of ITA_SER_C1B.CPP's string pool the preset fixtures pass (pool offsets).
constexpr PooledName c1b_names[] = {
    {"Ascoli", 0x81}, {"Castel di Sangro", 0x88}, {"Avellino", 0x99}, {"L'Aquila", 0xa2}, {"Catania", 0xab},
    {"Benevento", 0xb3}, {"Giulianova", 0xbd}, {"Chieti", 0xc8}, {"Lodigiani", 0xcf}, {"Lanciano", 0xd9},
    {"Pescara", 0xe2}, {"Fermana", 0xea}, {"Sora", 0xf2}, {"Nocerina", 0xf7}, {"Taranto", 0x100},
    {"Vis Pesaro", 0x108}, {"Viterbese", 0x113}, {"Torres", 0x11d},
};
// Serie C1B: the 2001/02 fixture list, nine matches a round (zero-based months, as DATE.CPP takes them).
constexpr PresetDate c1b_dates[] = {
    {2, 8, 2001}, {9, 8, 2001}, {16, 8, 2001}, {23, 8, 2001}, {30, 8, 2001}, {7, 9, 2001}, {14, 9, 2001},
    {21, 9, 2001}, {28, 9, 2001}, {4, 10, 2001}, {11, 10, 2001}, {18, 10, 2001}, {25, 10, 2001}, {2, 11, 2001},
    {9, 11, 2001}, {16, 11, 2001}, {23, 11, 2001}, {6, 0, 2002}, {13, 0, 2002}, {20, 0, 2002}, {27, 0, 2002},
    {3, 1, 2002}, {10, 1, 2002}, {17, 1, 2002}, {3, 2, 2002}, {10, 2, 2002}, {17, 2, 2002}, {24, 2, 2002},
    {30, 2, 2002}, {7, 3, 2002}, {14, 3, 2002}, {21, 3, 2002}, {28, 3, 2002}, {5, 4, 2002},
};
constexpr Pairing c1b_pairings[] = {
    // round 1: 2 Sep 2001
    {"Ascoli", "Castel di Sangro"}, {"Avellino", "L'Aquila"}, {"Catania", "Benevento"}, {"Giulianova", "Chieti"},
    {"Lodigiani", "Lanciano"}, {"Pescara", "Fermana"}, {"Sora", "Nocerina"}, {"Taranto", "Vis Pesaro"},
    {"Viterbese", "Torres"},
    // round 2: 9 Sep 2001
    {"Benevento", "Viterbese"}, {"Castel di Sangro", "Giulianova"}, {"Chieti", "Pescara"}, {"Fermana", "Lodigiani"},
    {"L'Aquila", "Sora"}, {"Lanciano", "Taranto"}, {"Nocerina", "Avellino"}, {"Torres", "Catania"},
    {"Vis Pesaro", "Ascoli"},
    // round 3: 16 Sep 2001
    {"Ascoli", "Chieti"}, {"Avellino", "Torres"}, {"Catania", "Lanciano"}, {"Giulianova", "Viterbese"},
    {"Lodigiani", "Benevento"}, {"Pescara", "L'Aquila"}, {"Sora", "Fermana"}, {"Taranto", "Castel di Sangro"},
    {"Vis Pesaro", "Nocerina"},
    // round 4: 23 Sep 2001
    {"Benevento", "Pescara"}, {"Castel di Sangro", "Avellino"}, {"Chieti", "Taranto"}, {"Fermana", "Catania"},
    {"L'Aquila", "Giulianova"}, {"Lanciano", "Ascoli"}, {"Nocerina", "Lodigiani"}, {"Torres", "Vis Pesaro"},
    {"Viterbese", "Sora"},
    // round 5: 30 Sep 2001
    {"Ascoli", "Torres"}, {"Avellino", "Lanciano"}, {"Castel di Sangro", "Chieti"}, {"Giulianova", "Nocerina"},
    {"Lodigiani", "Viterbese"}, {"Pescara", "Catania"}, {"Sora", "Benevento"}, {"Taranto", "Fermana"},
    {"Vis Pesaro", "L'Aquila"},
    // round 6: 7 Oct 2001
    {"Avellino", "Sora"}, {"Benevento", "Giulianova"}, {"Catania", "Lodigiani"}, {"Chieti", "Nocerina"},
    {"Fermana", "Vis Pesaro"}, {"L'Aquila", "Ascoli"}, {"Lanciano", "Castel di Sangro"}, {"Torres", "Taranto"},
    {"Viterbese", "Pescara"},
    // round 7: 14 Oct 2001
    {"Ascoli", "Benevento"}, {"Castel di Sangro", "Torres"}, {"Giulianova", "Fermana"}, {"Lanciano", "Chieti"},
    {"Lodigiani", "Pescara"}, {"Nocerina", "Viterbese"}, {"Sora", "Catania"}, {"Taranto", "L'Aquila"},
    {"Vis Pesaro", "Avellino"},
    // round 8: 21 Oct 2001
    {"Avellino", "Chieti"}, {"Benevento", "Nocerina"}, {"Catania", "Vis Pesaro"}, {"Fermana", "Castel di Sangro"},
    {"L'Aquila", "Lodigiani"}, {"Pescara", "Giulianova"}, {"Torres", "Lanciano"}, {"Sora", "Ascoli"},
    {"Viterbese", "Taranto"},
    // round 9: 28 Oct 2001
    {"Ascoli", "Avellino"}, {"Castel di Sangro", "Lodigiani"}, {"Chieti", "Vis Pesaro"}, {"Giulianova", "Sora"},
    {"Lanciano", "L'Aquila"}, {"Nocerina", "Pescara"}, {"Torres", "Benevento"}, {"Taranto", "Catania"},
    {"Viterbese", "Fermana"},
    // round 10: 4 Nov 2001
    {"Avellino", "Taranto"}, {"Benevento", "Castel di Sangro"}, {"Catania", "Viterbese"}, {"Fermana", "Nocerina"},
    {"L'Aquila", "Chieti"}, {"Lodigiani", "Giulianova"}, {"Pescara", "Ascoli"}, {"Sora", "Torres"},
    {"Vis Pesaro", "Lanciano"},
    // round 11: 11 Nov 2001
    {"Ascoli", "Taranto"}, {"Benevento", "Fermana"}, {"Castel di Sangro", "Vis Pesaro"}, {"Chieti", "Lodigiani"},
    {"Giulianova", "Catania"}, {"Nocerina", "Lanciano"}, {"Pescara", "Sora"}, {"Torres", "L'Aquila"},
    {"Viterbese", "Avellino"},
    // round 12: 18 Nov 2001
    {"Avellino", "Benevento"}, {"Catania", "Nocerina"}, {"Chieti", "Torres"}, {"Fermana", "Ascoli"},
    {"L'Aquila", "Castel di Sangro"}, {"Lanciano", "Pescara"}, {"Lodigiani", "Sora"}, {"Taranto", "Giulianova"},
    {"Vis Pesaro", "Viterbese"},
    // round 13: 25 Nov 2001
    {"Benevento", "Taranto"}, {"Catania", "Ascoli"}, {"Fermana", "Chieti"}, {"Giulianova", "Torres"},
    {"Lodigiani", "Vis Pesaro"}, {"Nocerina", "L'Aquila"}, {"Pescara", "Avellino"}, {"Sora", "Lanciano"},
    {"Viterbese", "Castel di Sangro"},
    // round 14: 2 Dec 2001
    {"Ascoli", "Nocerina"}, {"Avellino", "Fermana"}, {"Castel di Sangro", "Sora"}, {"Chieti", "Catania"},
    {"L'Aquila", "Viterbese"}, {"Lanciano", "Benevento"}, {"Torres", "Lodigiani"}, {"Taranto", "Pescara"},
    {"Vis Pesaro", "Giulianova"},
    // round 15: 9 Dec 2001
    {"Benevento", "Vis Pesaro"}, {"Catania", "L'Aquila"}, {"Fermana", "Torres"}, {"Giulianova", "Avellino"},
    {"Lodigiani", "Ascoli"}, {"Nocerina", "Taranto"}, {"Pescara", "Castel di Sangro"}, {"Sora", "Chieti"},
    {"Viterbese", "Lanciano"},
    // round 16: 16 Dec 2001
    {"Ascoli", "Giulianova"}, {"Avellino", "Lodigiani"}, {"Castel di Sangro", "Catania"}, {"Chieti", "Viterbese"},
    {"L'Aquila", "Benevento"}, {"Lanciano", "Fermana"}, {"Torres", "Nocerina"}, {"Taranto", "Sora"},
    {"Vis Pesaro", "Pescara"},
    // round 17: 23 Dec 2001
    {"Benevento", "Chieti"}, {"Catania", "Avellino"}, {"Fermana", "L'Aquila"}, {"Giulianova", "Lanciano"},
    {"Lodigiani", "Taranto"}, {"Nocerina", "Castel di Sangro"}, {"Pescara", "Torres"}, {"Sora", "Vis Pesaro"},
    {"Viterbese", "Ascoli"},
    // round 18: 6 Jan 2002
    {"Castel di Sangro", "Ascoli"}, {"L'Aquila", "Avellino"}, {"Benevento", "Catania"}, {"Chieti", "Giulianova"},
    {"Lanciano", "Lodigiani"}, {"Fermana", "Pescara"}, {"Nocerina", "Sora"}, {"Vis Pesaro", "Taranto"},
    {"Torres", "Viterbese"},
    // round 19: 13 Jan 2002
    {"Viterbese", "Benevento"}, {"Giulianova", "Castel di Sangro"}, {"Pescara", "Chieti"}, {"Lodigiani", "Fermana"},
    {"Sora", "L'Aquila"}, {"Taranto", "Lanciano"}, {"Avellino", "Nocerina"}, {"Catania", "Torres"},
    {"Ascoli", "Vis Pesaro"},
    // round 20: 20 Jan 2002
    {"Chieti", "Ascoli"}, {"Torres", "Avellino"}, {"Lanciano", "Catania"}, {"Viterbese", "Giulianova"},
    {"Benevento", "Lodigiani"}, {"L'Aquila", "Pescara"}, {"Fermana", "Sora"}, {"Castel di Sangro", "Taranto"},
    {"Nocerina", "Vis Pesaro"},
    // round 21: 27 Jan 2002
    {"Pescara", "Benevento"}, {"Avellino", "Castel di Sangro"}, {"Taranto", "Chieti"}, {"Catania", "Fermana"},
    {"Giulianova", "L'Aquila"}, {"Ascoli", "Lanciano"}, {"Lodigiani", "Nocerina"}, {"Vis Pesaro", "Torres"},
    {"Sora", "Viterbese"},
    // round 22: 3 Feb 2002
    {"Torres", "Ascoli"}, {"Lanciano", "Avellino"}, {"Chieti", "Castel di Sangro"}, {"Nocerina", "Giulianova"},
    {"Viterbese", "Lodigiani"}, {"Catania", "Pescara"}, {"Benevento", "Sora"}, {"Fermana", "Taranto"},
    {"L'Aquila", "Vis Pesaro"},
    // round 23: 10 Feb 2002
    {"Sora", "Avellino"}, {"Giulianova", "Benevento"}, {"Lodigiani", "Catania"}, {"Nocerina", "Chieti"},
    {"Vis Pesaro", "Fermana"}, {"Ascoli", "L'Aquila"}, {"Castel di Sangro", "Lanciano"}, {"Taranto", "Torres"},
    {"Pescara", "Viterbese"},
    // round 24: 17 Feb 2002
    {"Benevento", "Ascoli"}, {"Torres", "Castel di Sangro"}, {"Fermana", "Giulianova"}, {"Chieti", "Lanciano"},
    {"Pescara", "Lodigiani"}, {"Viterbese", "Nocerina"}, {"Catania", "Sora"}, {"L'Aquila", "Taranto"},
    {"Avellino", "Vis Pesaro"},
    // round 25: 3 Mar 2002
    {"Chieti", "Avellino"}, {"Nocerina", "Benevento"}, {"Vis Pesaro", "Catania"}, {"Castel di Sangro", "Fermana"},
    {"Lodigiani", "L'Aquila"}, {"Giulianova", "Pescara"}, {"Lanciano", "Torres"}, {"Ascoli", "Sora"},
    {"Taranto", "Viterbese"},
    // round 26: 10 Mar 2002
    {"Avellino", "Ascoli"}, {"Lodigiani", "Castel di Sangro"}, {"Vis Pesaro", "Chieti"}, {"Sora", "Giulianova"},
    {"L'Aquila", "Lanciano"}, {"Pescara", "Nocerina"}, {"Benevento", "Torres"}, {"Catania", "Taranto"},
    {"Fermana", "Viterbese"},
    // round 27: 17 Mar 2002
    {"Taranto", "Avellino"}, {"Castel di Sangro", "Benevento"}, {"Viterbese", "Catania"}, {"Nocerina", "Fermana"},
    {"Chieti", "L'Aquila"}, {"Giulianova", "Lodigiani"}, {"Ascoli", "Pescara"}, {"Torres", "Sora"},
    {"Lanciano", "Vis Pesaro"},
    // round 28: 24 Mar 2002
    {"Taranto", "Ascoli"}, {"Fermana", "Benevento"}, {"Vis Pesaro", "Castel di Sangro"}, {"Lodigiani", "Chieti"},
    {"Catania", "Giulianova"}, {"Lanciano", "Nocerina"}, {"Sora", "Pescara"}, {"L'Aquila", "Torres"},
    {"Avellino", "Viterbese"},
    // round 29: 30 Mar 2002
    {"Benevento", "Avellino"}, {"Nocerina", "Catania"}, {"Torres", "Chieti"}, {"Ascoli", "Fermana"},
    {"Castel di Sangro", "L'Aquila"}, {"Pescara", "Lanciano"}, {"Sora", "Lodigiani"}, {"Giulianova", "Taranto"},
    {"Viterbese", "Vis Pesaro"},
    // round 30: 7 Apr 2002
    {"Taranto", "Benevento"}, {"Ascoli", "Catania"}, {"Chieti", "Fermana"}, {"Torres", "Giulianova"},
    {"Vis Pesaro", "Lodigiani"}, {"L'Aquila", "Nocerina"}, {"Avellino", "Pescara"}, {"Lanciano", "Sora"},
    {"Castel di Sangro", "Viterbese"},
    // round 31: 14 Apr 2002
    {"Nocerina", "Ascoli"}, {"Fermana", "Avellino"}, {"Sora", "Castel di Sangro"}, {"Catania", "Chieti"},
    {"Viterbese", "L'Aquila"}, {"Benevento", "Lanciano"}, {"Lodigiani", "Torres"}, {"Pescara", "Taranto"},
    {"Giulianova", "Vis Pesaro"},
    // round 32: 21 Apr 2002
    {"Vis Pesaro", "Benevento"}, {"L'Aquila", "Catania"}, {"Torres", "Fermana"}, {"Avellino", "Giulianova"},
    {"Ascoli", "Lodigiani"}, {"Taranto", "Nocerina"}, {"Castel di Sangro", "Pescara"}, {"Chieti", "Sora"},
    {"Lanciano", "Viterbese"},
    // round 33: 28 Apr 2002
    {"Giulianova", "Ascoli"}, {"Lodigiani", "Avellino"}, {"Catania", "Castel di Sangro"}, {"Viterbese", "Chieti"},
    {"Benevento", "L'Aquila"}, {"Fermana", "Lanciano"}, {"Nocerina", "Torres"}, {"Sora", "Taranto"},
    {"Pescara", "Vis Pesaro"},
    // round 34: 5 May 2002
    {"Chieti", "Benevento"}, {"Avellino", "Catania"}, {"L'Aquila", "Fermana"}, {"Lanciano", "Giulianova"},
    {"Taranto", "Lodigiani"}, {"Castel di Sangro", "Nocerina"}, {"Torres", "Pescara"}, {"Vis Pesaro", "Sora"},
    {"Ascoli", "Viterbese"},
};
// The club names of ITA_SER_C2A.CPP's string pool the preset fixtures pass (pool offsets).
constexpr PooledName c2a_names[] = {
    {"Cremonese", 0x81}, {"Poggibonsi", 0x8b}, {"Legnano", 0x96}, {"Alessandria", 0x9e}, {"Meda", 0xaa},
    {"Viareggio", 0xaf}, {"Montevarchi", 0xb9}, {"Castelnuovo", 0xc5}, {"Pavia", 0xd1}, {"Prato", 0xd7},
    {"Pro Sesto", 0xdd}, {"Biellese", 0xe7}, {"Pro Vercelli", 0xf0}, {"Sangiovannese", 0xfd}, {"Rondinella", 0x10b},
    {"Novara", 0x116}, {"Valenzana", 0x11d}, {"Pro Patria", 0x127},
};
// Serie C2A: the 2001/02 fixture list, nine matches a round (zero-based months, as DATE.CPP takes them).
constexpr PresetDate c2a_dates[] = {
    {2, 8, 2001}, {9, 8, 2001}, {16, 8, 2001}, {23, 8, 2001}, {30, 8, 2001}, {7, 9, 2001}, {14, 9, 2001},
    {21, 9, 2001}, {28, 9, 2001}, {4, 10, 2001}, {11, 10, 2001}, {18, 10, 2001}, {25, 10, 2001}, {2, 11, 2001},
    {9, 11, 2001}, {16, 11, 2001}, {23, 11, 2001}, {6, 0, 2002}, {13, 0, 2002}, {20, 0, 2002}, {27, 0, 2002},
    {3, 1, 2002}, {10, 1, 2002}, {17, 1, 2002}, {24, 1, 2002}, {3, 2, 2002}, {10, 2, 2002}, {24, 2, 2002},
    {30, 2, 2002}, {7, 3, 2002}, {14, 3, 2002}, {21, 3, 2002}, {28, 3, 2002}, {5, 4, 2002},
};
constexpr Pairing c2a_pairings[] = {
    // round 1: 2 Sep 2001
    {"Cremonese", "Poggibonsi"}, {"Legnano", "Alessandria"}, {"Meda", "Viareggio"}, {"Montevarchi", "Castelnuovo"},
    {"Pavia", "Prato"}, {"Pro Sesto", "Biellese"}, {"Pro Vercelli", "Sangiovannese"}, {"Rondinella", "Novara"},
    {"Valenzana", "Pro Patria"},
    // round 2: 9 Sep 2001
    {"Alessandria", "Pro Vercelli"}, {"Biellese", "Meda"}, {"Castelnuovo", "Rondinella"}, {"Novara", "Cremonese"},
    {"Poggibonsi", "Legnano"}, {"Prato", "Pro Sesto"}, {"Pro Patria", "Montevarchi"}, {"Sangiovannese", "Pavia"},
    {"Viareggio", "Valenzana"},
    // round 3: 16 Sep 2001
    {"Castelnuovo", "Pro Patria"}, {"Cremonese", "Pro Sesto"}, {"Legnano", "Sangiovannese"}, {"Meda", "Alessandria"},
    {"Montevarchi", "Poggibonsi"}, {"Pavia", "Biellese"}, {"Pro Vercelli", "Prato"}, {"Rondinella", "Viareggio"},
    {"Valenzana", "Novara"},
    // round 4: 23 Sep 2001
    {"Alessandria", "Rondinella"}, {"Biellese", "Valenzana"}, {"Novara", "Castelnuovo"},
    {"Poggibonsi", "Pro Vercelli"}, {"Prato", "Legnano"}, {"Pro Patria", "Meda"}, {"Pro Sesto", "Pavia"},
    {"Sangiovannese", "Cremonese"}, {"Viareggio", "Montevarchi"},
    // round 5: 30 Sep 2001
    {"Castelnuovo", "Meda"}, {"Cremonese", "Viareggio"}, {"Legnano", "Biellese"}, {"Montevarchi", "Novara"},
    {"Pavia", "Poggibonsi"}, {"Prato", "Sangiovannese"}, {"Pro Vercelli", "Pro Patria"}, {"Rondinella", "Pro Sesto"},
    {"Valenzana", "Alessandria"},
    // round 6: 7 Oct 2001
    {"Alessandria", "Castelnuovo"}, {"Biellese", "Rondinella"}, {"Meda", "Montevarchi"}, {"Pavia", "Legnano"},
    {"Poggibonsi", "Prato"}, {"Pro Patria", "Cremonese"}, {"Pro Sesto", "Pro Vercelli"},
    {"Sangiovannese", "Valenzana"}, {"Viareggio", "Novara"},
    // round 7: 14 Oct 2001
    {"Castelnuovo", "Pro Sesto"}, {"Cremonese", "Meda"}, {"Legnano", "Viareggio"}, {"Montevarchi", "Rondinella"},
    {"Novara", "Pro Patria"}, {"Poggibonsi", "Sangiovannese"}, {"Prato", "Alessandria"}, {"Pro Vercelli", "Biellese"},
    {"Valenzana", "Pavia"},
    // round 8: 21 Oct 2001
    {"Biellese", "Poggibonsi"}, {"Meda", "Novara"}, {"Pavia", "Pro Vercelli"}, {"Pro Patria", "Prato"},
    {"Pro Sesto", "Alessandria"}, {"Rondinella", "Legnano"}, {"Sangiovannese", "Montevarchi"},
    {"Valenzana", "Cremonese"}, {"Viareggio", "Castelnuovo"},
    // round 9: 28 Oct 2001
    {"Alessandria", "Biellese"}, {"Castelnuovo", "Valenzana"}, {"Cremonese", "Rondinella"},
    {"Legnano", "Montevarchi"}, {"Meda", "Pavia"}, {"Novara", "Prato"}, {"Poggibonsi", "Pro Patria"},
    {"Sangiovannese", "Pro Sesto"}, {"Viareggio", "Pro Vercelli"},
    // round 10: 4 Nov 2001
    {"Biellese", "Sangiovannese"}, {"Montevarchi", "Cremonese"}, {"Pavia", "Viareggio"}, {"Prato", "Castelnuovo"},
    {"Pro Patria", "Alessandria"}, {"Pro Sesto", "Poggibonsi"}, {"Pro Vercelli", "Novara"}, {"Rondinella", "Meda"},
    {"Valenzana", "Legnano"},
    // round 11: 11 Nov 2001
    {"Alessandria", "Poggibonsi"}, {"Castelnuovo", "Sangiovannese"}, {"Cremonese", "Pavia"},
    {"Legnano", "Pro Vercelli"}, {"Meda", "Prato"}, {"Montevarchi", "Valenzana"}, {"Novara", "Pro Sesto"},
    {"Rondinella", "Pro Patria"}, {"Viareggio", "Biellese"},
    // round 12: 18 Nov 2001
    {"Cremonese", "Castelnuovo"}, {"Pavia", "Montevarchi"}, {"Poggibonsi", "Novara"}, {"Prato", "Biellese"},
    {"Pro Patria", "Viareggio"}, {"Pro Sesto", "Legnano"}, {"Pro Vercelli", "Meda"}, {"Sangiovannese", "Alessandria"},
    {"Valenzana", "Rondinella"},
    // round 13: 25 Nov 2001
    {"Alessandria", "Pavia"}, {"Biellese", "Pro Patria"}, {"Castelnuovo", "Poggibonsi"}, {"Legnano", "Cremonese"},
    {"Meda", "Valenzana"}, {"Montevarchi", "Pro Vercelli"}, {"Novara", "Sangiovannese"}, {"Rondinella", "Prato"},
    {"Viareggio", "Pro Sesto"},
    // round 14: 2 Dec 2001
    {"Alessandria", "Viareggio"}, {"Biellese", "Novara"}, {"Legnano", "Pro Patria"}, {"Pavia", "Castelnuovo"},
    {"Poggibonsi", "Rondinella"}, {"Prato", "Montevarchi"}, {"Pro Sesto", "Valenzana"}, {"Pro Vercelli", "Cremonese"},
    {"Sangiovannese", "Meda"},
    // round 15: 9 Dec 2001
    {"Castelnuovo", "Legnano"}, {"Cremonese", "Biellese"}, {"Meda", "Poggibonsi"}, {"Montevarchi", "Pro Sesto"},
    {"Novara", "Alessandria"}, {"Pro Patria", "Pavia"}, {"Rondinella", "Pro Vercelli"}, {"Valenzana", "Prato"},
    {"Viareggio", "Sangiovannese"},
    // round 16: 16 Dec 2001
    {"Alessandria", "Montevarchi"}, {"Biellese", "Castelnuovo"}, {"Legnano", "Meda"}, {"Pavia", "Novara"},
    {"Poggibonsi", "Viareggio"}, {"Prato", "Cremonese"}, {"Pro Sesto", "Pro Patria"}, {"Pro Vercelli", "Valenzana"},
    {"Sangiovannese", "Rondinella"},
    // round 17: 23 Dec 2001
    {"Castelnuovo", "Pro Vercelli"}, {"Cremonese", "Alessandria"}, {"Meda", "Pro Sesto"}, {"Montevarchi", "Biellese"},
    {"Novara", "Legnano"}, {"Pro Patria", "Sangiovannese"}, {"Rondinella", "Pavia"}, {"Valenzana", "Poggibonsi"},
    {"Viareggio", "Prato"},
    // round 18: 6 Jan 2002
    {"Poggibonsi", "Cremonese"}, {"Alessandria", "Legnano"}, {"Viareggio", "Meda"}, {"Castelnuovo", "Montevarchi"},
    {"Prato", "Pavia"}, {"Biellese", "Pro Sesto"}, {"Sangiovannese", "Pro Vercelli"}, {"Novara", "Rondinella"},
    {"Pro Patria", "Valenzana"},
    // round 19: 13 Jan 2002
    {"Pro Vercelli", "Alessandria"}, {"Meda", "Biellese"}, {"Rondinella", "Castelnuovo"}, {"Cremonese", "Novara"},
    {"Legnano", "Poggibonsi"}, {"Pro Sesto", "Prato"}, {"Montevarchi", "Pro Patria"}, {"Pavia", "Sangiovannese"},
    {"Valenzana", "Viareggio"},
    // round 20: 20 Jan 2002
    {"Pro Patria", "Castelnuovo"}, {"Pro Sesto", "Cremonese"}, {"Sangiovannese", "Legnano"}, {"Alessandria", "Meda"},
    {"Poggibonsi", "Montevarchi"}, {"Biellese", "Pavia"}, {"Prato", "Pro Vercelli"}, {"Viareggio", "Rondinella"},
    {"Novara", "Valenzana"},
    // round 21: 27 Jan 2002
    {"Rondinella", "Alessandria"}, {"Valenzana", "Biellese"}, {"Castelnuovo", "Novara"},
    {"Pro Vercelli", "Poggibonsi"}, {"Legnano", "Prato"}, {"Meda", "Pro Patria"}, {"Pavia", "Pro Sesto"},
    {"Cremonese", "Sangiovannese"}, {"Montevarchi", "Viareggio"},
    // round 22: 3 Feb 2002
    {"Meda", "Castelnuovo"}, {"Viareggio", "Cremonese"}, {"Biellese", "Legnano"}, {"Novara", "Montevarchi"},
    {"Poggibonsi", "Pavia"}, {"Sangiovannese", "Prato"}, {"Pro Patria", "Pro Vercelli"}, {"Pro Sesto", "Rondinella"},
    {"Alessandria", "Valenzana"},
    // round 23: 10 Feb 2002
    {"Castelnuovo", "Alessandria"}, {"Rondinella", "Biellese"}, {"Montevarchi", "Meda"}, {"Legnano", "Pavia"},
    {"Prato", "Poggibonsi"}, {"Cremonese", "Pro Patria"}, {"Pro Vercelli", "Pro Sesto"},
    {"Valenzana", "Sangiovannese"}, {"Novara", "Viareggio"},
    // round 24: 17 Feb 2002
    {"Pro Sesto", "Castelnuovo"}, {"Meda", "Cremonese"}, {"Viareggio", "Legnano"}, {"Rondinella", "Montevarchi"},
    {"Pro Patria", "Novara"}, {"Sangiovannese", "Poggibonsi"}, {"Alessandria", "Prato"}, {"Biellese", "Pro Vercelli"},
    {"Pavia", "Valenzana"},
    // round 25: 24 Feb 2002
    {"Poggibonsi", "Biellese"}, {"Novara", "Meda"}, {"Pro Vercelli", "Pavia"}, {"Prato", "Pro Patria"},
    {"Alessandria", "Pro Sesto"}, {"Legnano", "Rondinella"}, {"Montevarchi", "Sangiovannese"},
    {"Cremonese", "Valenzana"}, {"Castelnuovo", "Viareggio"},
    // round 26: 3 Mar 2002
    {"Biellese", "Alessandria"}, {"Valenzana", "Castelnuovo"}, {"Rondinella", "Cremonese"},
    {"Montevarchi", "Legnano"}, {"Pavia", "Meda"}, {"Prato", "Novara"}, {"Pro Patria", "Poggibonsi"},
    {"Pro Sesto", "Sangiovannese"}, {"Pro Vercelli", "Viareggio"},
    // round 27: 10 Mar 2002
    {"Sangiovannese", "Biellese"}, {"Cremonese", "Montevarchi"}, {"Viareggio", "Pavia"}, {"Castelnuovo", "Prato"},
    {"Alessandria", "Pro Patria"}, {"Poggibonsi", "Pro Sesto"}, {"Novara", "Pro Vercelli"}, {"Meda", "Rondinella"},
    {"Legnano", "Valenzana"},
    // round 28: 24 Mar 2002
    {"Poggibonsi", "Alessandria"}, {"Sangiovannese", "Castelnuovo"}, {"Pavia", "Cremonese"},
    {"Pro Vercelli", "Legnano"}, {"Prato", "Meda"}, {"Valenzana", "Montevarchi"}, {"Pro Sesto", "Novara"},
    {"Pro Patria", "Rondinella"}, {"Biellese", "Viareggio"},
    // round 29: 30 Mar 2002
    {"Castelnuovo", "Cremonese"}, {"Montevarchi", "Pavia"}, {"Novara", "Poggibonsi"}, {"Biellese", "Prato"},
    {"Viareggio", "Pro Patria"}, {"Legnano", "Pro Sesto"}, {"Meda", "Pro Vercelli"}, {"Alessandria", "Sangiovannese"},
    {"Rondinella", "Valenzana"},
    // round 30: 7 Apr 2002
    {"Pavia", "Alessandria"}, {"Pro Patria", "Biellese"}, {"Poggibonsi", "Castelnuovo"}, {"Cremonese", "Legnano"},
    {"Valenzana", "Meda"}, {"Pro Vercelli", "Montevarchi"}, {"Sangiovannese", "Novara"}, {"Prato", "Rondinella"},
    {"Pro Sesto", "Viareggio"},
    // round 31: 14 Apr 2002
    {"Viareggio", "Alessandria"}, {"Novara", "Biellese"}, {"Pro Patria", "Legnano"}, {"Castelnuovo", "Pavia"},
    {"Rondinella", "Poggibonsi"}, {"Montevarchi", "Prato"}, {"Valenzana", "Pro Sesto"}, {"Cremonese", "Pro Vercelli"},
    {"Meda", "Sangiovannese"},
    // round 32: 21 Apr 2002
    {"Legnano", "Castelnuovo"}, {"Biellese", "Cremonese"}, {"Poggibonsi", "Meda"}, {"Pro Sesto", "Montevarchi"},
    {"Alessandria", "Novara"}, {"Pavia", "Pro Patria"}, {"Pro Vercelli", "Rondinella"}, {"Prato", "Valenzana"},
    {"Sangiovannese", "Viareggio"},
    // round 33: 28 Apr 2002
    {"Montevarchi", "Alessandria"}, {"Castelnuovo", "Biellese"}, {"Meda", "Legnano"}, {"Novara", "Pavia"},
    {"Viareggio", "Poggibonsi"}, {"Cremonese", "Prato"}, {"Pro Patria", "Pro Sesto"}, {"Valenzana", "Pro Vercelli"},
    {"Rondinella", "Sangiovannese"},
    // round 34: 5 May 2002
    {"Pro Vercelli", "Castelnuovo"}, {"Alessandria", "Cremonese"}, {"Pro Sesto", "Meda"}, {"Biellese", "Montevarchi"},
    {"Legnano", "Novara"}, {"Sangiovannese", "Pro Patria"}, {"Pavia", "Rondinella"}, {"Poggibonsi", "Valenzana"},
    {"Prato", "Viareggio"},
};
// The club names of ITA_SER_C2B.CPP's string pool the preset fixtures pass (pool offsets).
constexpr PooledName c2b_names[] = {
    {"Gubbio", 0x81}, {"Trento", 0x88}, {"Imolese", 0x8f}, {"Fiorenzuola", 0x97}, {"Mantova", 0xa3},
    {"Brescello", 0xab}, {"Mestre", 0xb5}, {"San Marino", 0xbc}, {"Rimini", 0xc7}, {"Gualdo", 0xce},
    {"Sambenedettese", 0xd5}, {"Teramo", 0xe4}, {"Sassuolo", 0xeb}, {"Montichiari", 0xf4}, {"Alto Adige", 0x100},
    {"Poggese", 0x10b}, {"Thiene", 0x113}, {"Faenza", 0x11a},
};
// Serie C2B: the 2001/02 fixture list, nine matches a round (zero-based months, as DATE.CPP takes them).
constexpr PresetDate c2b_dates[] = {
    {2, 8, 2001}, {9, 8, 2001}, {16, 8, 2001}, {23, 8, 2001}, {30, 8, 2001}, {7, 9, 2001}, {14, 9, 2001},
    {21, 9, 2001}, {28, 9, 2001}, {4, 10, 2001}, {11, 10, 2001}, {18, 10, 2001}, {25, 10, 2001}, {2, 11, 2001},
    {9, 11, 2001}, {16, 11, 2001}, {23, 11, 2001}, {6, 0, 2002}, {13, 0, 2002}, {20, 0, 2002}, {27, 0, 2002},
    {3, 1, 2002}, {10, 1, 2002}, {17, 1, 2002}, {24, 1, 2002}, {3, 2, 2002}, {10, 2, 2002}, {24, 2, 2002},
    {30, 2, 2002}, {7, 3, 2002}, {14, 3, 2002}, {21, 3, 2002}, {28, 3, 2002}, {5, 4, 2002},
};
constexpr Pairing c2b_pairings[] = {
    // round 1: 2 Sep 2001
    {"Gubbio", "Trento"}, {"Imolese", "Fiorenzuola"}, {"Mantova", "Brescello"}, {"Mestre", "San Marino"},
    {"Rimini", "Gualdo"}, {"Sambenedettese", "Teramo"}, {"Sassuolo", "Montichiari"}, {"Alto Adige", "Poggese"},
    {"Thiene", "Faenza"},
    // round 2: 9 Sep 2001
    {"Brescello", "Sambenedettese"}, {"Faenza", "Mantova"}, {"Fiorenzuola", "Rimini"}, {"Gualdo", "Gubbio"},
    {"Montichiari", "Mestre"}, {"Poggese", "Imolese"}, {"San Marino", "Sassuolo"}, {"Teramo", "Thiene"},
    {"Trento", "Alto Adige"},
    // round 3: 16 Sep 2001
    {"Gubbio", "Faenza"}, {"Imolese", "Rimini"}, {"Mantova", "Teramo"}, {"Mestre", "Brescello"},
    {"Sambenedettese", "Poggese"}, {"San Marino", "Gualdo"}, {"Sassuolo", "Fiorenzuola"},
    {"Alto Adige", "Montichiari"}, {"Thiene", "Trento"},
    // round 4: 23 Sep 2001
    {"Brescello", "Thiene"}, {"Faenza", "San Marino"}, {"Fiorenzuola", "Alto Adige"}, {"Gualdo", "Sambenedettese"},
    {"Montichiari", "Mantova"}, {"Poggese", "Gubbio"}, {"Rimini", "Sassuolo"}, {"Teramo", "Mestre"},
    {"Trento", "Imolese"},
    // round 5: 30 Sep 2001
    {"Faenza", "Gualdo"}, {"Fiorenzuola", "Teramo"}, {"Gubbio", "Montichiari"}, {"Poggese", "Brescello"},
    {"San Marino", "Sambenedettese"}, {"Sassuolo", "Imolese"}, {"Alto Adige", "Rimini"}, {"Thiene", "Mantova"},
    {"Trento", "Mestre"},
    // round 6: 7 Oct 2001
    {"Brescello", "Faenza"}, {"Gualdo", "Trento"}, {"Imolese", "Alto Adige"}, {"Mantova", "San Marino"},
    {"Mestre", "Gubbio"}, {"Montichiari", "Fiorenzuola"}, {"Rimini", "Poggese"}, {"Sambenedettese", "Thiene"},
    {"Teramo", "Sassuolo"},
    // round 7: 14 Oct 2001
    {"Faenza", "Sambenedettese"}, {"Fiorenzuola", "Mantova"}, {"Gualdo", "Mestre"}, {"Gubbio", "Rimini"},
    {"Poggese", "Sassuolo"}, {"San Marino", "Brescello"}, {"Alto Adige", "Teramo"}, {"Thiene", "Imolese"},
    {"Trento", "Montichiari"},
    // round 8: 21 Oct 2001
    {"Brescello", "Montichiari"}, {"Imolese", "Gubbio"}, {"Mantova", "Gualdo"}, {"Mestre", "Faenza"},
    {"Rimini", "San Marino"}, {"Sambenedettese", "Alto Adige"}, {"Sassuolo", "Trento"}, {"Teramo", "Poggese"},
    {"Thiene", "Fiorenzuola"},
    // round 9: 28 Oct 2001
    {"Faenza", "Rimini"}, {"Gualdo", "Brescello"}, {"Gubbio", "Sassuolo"}, {"Montichiari", "Teramo"},
    {"Poggese", "Mantova"}, {"Sambenedettese", "Imolese"}, {"San Marino", "Thiene"}, {"Alto Adige", "Mestre"},
    {"Trento", "Fiorenzuola"},
    // round 10: 4 Nov 2001
    {"Brescello", "Alto Adige"}, {"Fiorenzuola", "Poggese"}, {"Imolese", "Montichiari"}, {"Mantova", "Gubbio"},
    {"Mestre", "Sambenedettese"}, {"Rimini", "Trento"}, {"Sassuolo", "Faenza"}, {"Teramo", "San Marino"},
    {"Thiene", "Gualdo"},
    // round 11: 11 Nov 2001
    {"Faenza", "Teramo"}, {"Gualdo", "Fiorenzuola"}, {"Gubbio", "Brescello"}, {"Mestre", "Rimini"},
    {"Montichiari", "Thiene"}, {"Poggese", "Trento"}, {"Sambenedettese", "Mantova"}, {"San Marino", "Imolese"},
    {"Alto Adige", "Sassuolo"},
    // round 12: 18 Nov 2001
    {"Fiorenzuola", "Sambenedettese"}, {"Imolese", "Faenza"}, {"Mantova", "Mestre"}, {"Rimini", "Montichiari"},
    {"Sassuolo", "Gualdo"}, {"Alto Adige", "Gubbio"}, {"Teramo", "Brescello"}, {"Thiene", "Poggese"},
    {"Trento", "San Marino"},
    // round 13: 25 Nov 2001
    {"Brescello", "Sassuolo"}, {"Faenza", "Trento"}, {"Gualdo", "Teramo"}, {"Gubbio", "Fiorenzuola"},
    {"Mantova", "Imolese"}, {"Mestre", "Thiene"}, {"Montichiari", "Poggese"}, {"Sambenedettese", "Rimini"},
    {"San Marino", "Alto Adige"},
    // round 14: 2 Dec 2001
    {"Fiorenzuola", "Brescello"}, {"Gubbio", "Teramo"}, {"Imolese", "Mestre"}, {"Montichiari", "Faenza"},
    {"Poggese", "San Marino"}, {"Rimini", "Thiene"}, {"Sassuolo", "Mantova"}, {"Alto Adige", "Gualdo"},
    {"Trento", "Sambenedettese"},
    // round 15: 9 Dec 2001
    {"Brescello", "Trento"}, {"Faenza", "Alto Adige"}, {"Gualdo", "Montichiari"}, {"Mantova", "Rimini"},
    {"Mestre", "Poggese"}, {"Sambenedettese", "Gubbio"}, {"San Marino", "Fiorenzuola"}, {"Teramo", "Imolese"},
    {"Thiene", "Sassuolo"},
    // round 16: 16 Dec 2001
    {"Fiorenzuola", "Faenza"}, {"Gubbio", "San Marino"}, {"Imolese", "Brescello"}, {"Montichiari", "Sambenedettese"},
    {"Poggese", "Gualdo"}, {"Rimini", "Teramo"}, {"Sassuolo", "Mestre"}, {"Alto Adige", "Thiene"},
    {"Trento", "Mantova"},
    // round 17: 23 Dec 2001
    {"Brescello", "Rimini"}, {"Faenza", "Poggese"}, {"Gualdo", "Imolese"}, {"Mantova", "Alto Adige"},
    {"Mestre", "Fiorenzuola"}, {"Sambenedettese", "Sassuolo"}, {"San Marino", "Montichiari"}, {"Teramo", "Trento"},
    {"Thiene", "Gubbio"},
    // round 18: 6 Jan 2002
    {"Trento", "Gubbio"}, {"Fiorenzuola", "Imolese"}, {"Brescello", "Mantova"}, {"San Marino", "Mestre"},
    {"Gualdo", "Rimini"}, {"Teramo", "Sambenedettese"}, {"Montichiari", "Sassuolo"}, {"Poggese", "Alto Adige"},
    {"Faenza", "Thiene"},
    // round 19: 13 Jan 2002
    {"Sambenedettese", "Brescello"}, {"Mantova", "Faenza"}, {"Rimini", "Fiorenzuola"}, {"Gubbio", "Gualdo"},
    {"Mestre", "Montichiari"}, {"Imolese", "Poggese"}, {"Sassuolo", "San Marino"}, {"Thiene", "Teramo"},
    {"Alto Adige", "Trento"},
    // round 20: 20 Jan 2002
    {"Faenza", "Gubbio"}, {"Rimini", "Imolese"}, {"Teramo", "Mantova"}, {"Brescello", "Mestre"},
    {"Poggese", "Sambenedettese"}, {"Gualdo", "San Marino"}, {"Fiorenzuola", "Sassuolo"},
    {"Montichiari", "Alto Adige"}, {"Trento", "Thiene"},
    // round 21: 27 Jan 2002
    {"Thiene", "Brescello"}, {"San Marino", "Faenza"}, {"Alto Adige", "Fiorenzuola"}, {"Sambenedettese", "Gualdo"},
    {"Mantova", "Montichiari"}, {"Gubbio", "Poggese"}, {"Sassuolo", "Rimini"}, {"Mestre", "Teramo"},
    {"Imolese", "Trento"},
    // round 22: 3 Feb 2002
    {"Gualdo", "Faenza"}, {"Teramo", "Fiorenzuola"}, {"Montichiari", "Gubbio"}, {"Brescello", "Poggese"},
    {"Sambenedettese", "San Marino"}, {"Imolese", "Sassuolo"}, {"Rimini", "Alto Adige"}, {"Mantova", "Thiene"},
    {"Mestre", "Trento"},
    // round 23: 10 Feb 2002
    {"Faenza", "Brescello"}, {"Trento", "Gualdo"}, {"Alto Adige", "Imolese"}, {"San Marino", "Mantova"},
    {"Gubbio", "Mestre"}, {"Fiorenzuola", "Montichiari"}, {"Poggese", "Rimini"}, {"Thiene", "Sambenedettese"},
    {"Sassuolo", "Teramo"},
    // round 24: 17 Feb 2002
    {"Sambenedettese", "Faenza"}, {"Mantova", "Fiorenzuola"}, {"Mestre", "Gualdo"}, {"Rimini", "Gubbio"},
    {"Sassuolo", "Poggese"}, {"Brescello", "San Marino"}, {"Teramo", "Alto Adige"}, {"Imolese", "Thiene"},
    {"Montichiari", "Trento"},
    // round 25: 24 Feb 2002
    {"Montichiari", "Brescello"}, {"Gubbio", "Imolese"}, {"Gualdo", "Mantova"}, {"Faenza", "Mestre"},
    {"San Marino", "Rimini"}, {"Alto Adige", "Sambenedettese"}, {"Trento", "Sassuolo"}, {"Poggese", "Teramo"},
    {"Fiorenzuola", "Thiene"},
    // round 26: 3 Mar 2002
    {"Rimini", "Faenza"}, {"Brescello", "Gualdo"}, {"Sassuolo", "Gubbio"}, {"Teramo", "Montichiari"},
    {"Mantova", "Poggese"}, {"Imolese", "Sambenedettese"}, {"Thiene", "San Marino"}, {"Mestre", "Alto Adige"},
    {"Fiorenzuola", "Trento"},
    // round 27: 10 Mar 2002
    {"Alto Adige", "Brescello"}, {"Poggese", "Fiorenzuola"}, {"Montichiari", "Imolese"}, {"Gubbio", "Mantova"},
    {"Sambenedettese", "Mestre"}, {"Trento", "Rimini"}, {"Faenza", "Sassuolo"}, {"San Marino", "Teramo"},
    {"Gualdo", "Thiene"},
    // round 28: 24 Mar 2002
    {"Teramo", "Faenza"}, {"Fiorenzuola", "Gualdo"}, {"Brescello", "Gubbio"}, {"Rimini", "Mestre"},
    {"Thiene", "Montichiari"}, {"Trento", "Poggese"}, {"Mantova", "Sambenedettese"}, {"Imolese", "San Marino"},
    {"Sassuolo", "Alto Adige"},
    // round 29: 30 Mar 2002
    {"Sambenedettese", "Fiorenzuola"}, {"Faenza", "Imolese"}, {"Mestre", "Mantova"}, {"Montichiari", "Rimini"},
    {"Gualdo", "Sassuolo"}, {"Gubbio", "Alto Adige"}, {"Brescello", "Teramo"}, {"Poggese", "Thiene"},
    {"San Marino", "Trento"},
    // round 30: 7 Apr 2002
    {"Sassuolo", "Brescello"}, {"Trento", "Faenza"}, {"Teramo", "Gualdo"}, {"Fiorenzuola", "Gubbio"},
    {"Imolese", "Mantova"}, {"Thiene", "Mestre"}, {"Poggese", "Montichiari"}, {"Rimini", "Sambenedettese"},
    {"Alto Adige", "San Marino"},
    // round 31: 14 Apr 2002
    {"Brescello", "Fiorenzuola"}, {"Teramo", "Gubbio"}, {"Mestre", "Imolese"}, {"Faenza", "Montichiari"},
    {"San Marino", "Poggese"}, {"Thiene", "Rimini"}, {"Mantova", "Sassuolo"}, {"Gualdo", "Alto Adige"},
    {"Sambenedettese", "Trento"},
    // round 32: 21 Apr 2002
    {"Trento", "Brescello"}, {"Alto Adige", "Faenza"}, {"Montichiari", "Gualdo"}, {"Rimini", "Mantova"},
    {"Poggese", "Mestre"}, {"Gubbio", "Sambenedettese"}, {"Fiorenzuola", "San Marino"}, {"Imolese", "Teramo"},
    {"Sassuolo", "Thiene"},
    // round 33: 28 Apr 2002
    {"Faenza", "Fiorenzuola"}, {"San Marino", "Gubbio"}, {"Brescello", "Imolese"}, {"Sambenedettese", "Montichiari"},
    {"Gualdo", "Poggese"}, {"Teramo", "Rimini"}, {"Mestre", "Sassuolo"}, {"Thiene", "Alto Adige"},
    {"Mantova", "Trento"},
    // round 34: 5 May 2002
    {"Rimini", "Brescello"}, {"Poggese", "Faenza"}, {"Imolese", "Gualdo"}, {"Alto Adige", "Mantova"},
    {"Fiorenzuola", "Mestre"}, {"Sassuolo", "Sambenedettese"}, {"Montichiari", "San Marino"}, {"Trento", "Teramo"},
    {"Gubbio", "Thiene"},
};
// The club names of ITA_SER_C2C.CPP's string pool the preset fixtures pass (pool offsets).
constexpr PooledName c2c_names[] = {
    {"Acireale", 0x81}, {"Fidelis Andria", 0x8a}, {"Campobasso", 0x99}, {"Igea Virtus", 0xa4}, {"Catanzaro", 0xb0},
    {"Giugliano", 0xba}, {"Cavese", 0xc4}, {"Martina", 0xcb}, {"Foggia", 0xd3}, {"Puteolana", 0xda},
    {"Frosinone", 0xe4}, {"PaternÚ", 0xee}, {"Gela", 0xf6}, {"Fasano", 0xfb}, {"NardÚ", 0x102}, {"Palmese", 0x108},
    {"Tricase", 0x110}, {"Sant'Anastasia", 0x118},
};
// Serie C2C: the 2001/02 fixture list, nine matches a round (zero-based months, as DATE.CPP takes them).
constexpr PresetDate c2c_dates[] = {
    {2, 8, 2001}, {9, 8, 2001}, {16, 8, 2001}, {23, 8, 2001}, {30, 8, 2001}, {7, 9, 2001}, {14, 9, 2001},
    {21, 9, 2001}, {28, 9, 2001}, {4, 10, 2001}, {11, 10, 2001}, {18, 10, 2001}, {25, 10, 2001}, {2, 11, 2001},
    {9, 11, 2001}, {16, 11, 2001}, {23, 11, 2001}, {6, 0, 2002}, {13, 0, 2002}, {20, 0, 2002}, {27, 0, 2002},
    {3, 1, 2002}, {10, 1, 2002}, {17, 1, 2002}, {24, 1, 2002}, {3, 2, 2002}, {10, 2, 2002}, {24, 2, 2002},
    {30, 2, 2002}, {7, 3, 2002}, {14, 3, 2002}, {21, 3, 2002}, {28, 3, 2002}, {5, 4, 2002},
};
constexpr Pairing c2c_pairings[] = {
    // round 1: 2 Sep 2001
    {"Acireale", "Fidelis Andria"}, {"Campobasso", "Igea Virtus"}, {"Catanzaro", "Giugliano"}, {"Cavese", "Martina"},
    {"Foggia", "Puteolana"}, {"Frosinone", "PaternÚ"}, {"Gela", "Fasano"}, {"NardÚ", "Palmese"},
    {"Tricase", "Sant'Anastasia"},
    // round 2: 9 Sep 2001
    {"Fasano", "NardÚ"}, {"Fidelis Andria", "Frosinone"}, {"Giugliano", "Acireale"}, {"Igea Virtus", "Foggia"},
    {"Martina", "Gela"}, {"Palmese", "Catanzaro"}, {"PaternÚ", "Campobasso"}, {"Puteolana", "Tricase"},
    {"Sant'Anastasia", "Cavese"},
    // round 3: 16 Sep 2001
    {"Acireale", "PaternÚ"}, {"Campobasso", "Puteolana"}, {"Catanzaro", "Fasano"}, {"Fidelis Andria", "Martina"},
    {"Foggia", "Giugliano"}, {"Frosinone", "Igea Virtus"}, {"Gela", "Sant'Anastasia"}, {"NardÚ", "Cavese"},
    {"Tricase", "Palmese"},
    // round 4: 23 Sep 2001
    {"Cavese", "Gela"}, {"Fasano", "Tricase"}, {"Giugliano", "Frosinone"}, {"Igea Virtus", "Fidelis Andria"},
    {"Martina", "Catanzaro"}, {"Palmese", "Campobasso"}, {"PaternÚ", "Foggia"}, {"Puteolana", "Acireale"},
    {"Sant'Anastasia", "NardÚ"},
    // round 5: 30 Sep 2001
    {"Acireale", "Sant'Anastasia"}, {"Campobasso", "Fasano"}, {"Catanzaro", "Gela"}, {"Fidelis Andria", "Giugliano"},
    {"Foggia", "Palmese"}, {"Frosinone", "Tricase"}, {"NardÚ", "Martina"}, {"PaternÚ", "Igea Virtus"},
    {"Puteolana", "Cavese"},
    // round 6: 7 Oct 2001
    {"Cavese", "Campobasso"}, {"Fasano", "Frosinone"}, {"Gela", "Foggia"}, {"Igea Virtus", "Giugliano"},
    {"Martina", "PaternÚ"}, {"NardÚ", "Catanzaro"}, {"Palmese", "Fidelis Andria"}, {"Sant'Anastasia", "Puteolana"},
    {"Tricase", "Acireale"},
    // round 7: 14 Oct 2001
    {"Acireale", "Gela"}, {"Campobasso", "NardÚ"}, {"Fidelis Andria", "Foggia"}, {"Frosinone", "Catanzaro"},
    {"Giugliano", "Puteolana"}, {"Igea Virtus", "Sant'Anastasia"}, {"Palmese", "Cavese"}, {"PaternÚ", "Fasano"},
    {"Tricase", "Martina"},
    // round 8: 21 Oct 2001
    {"Catanzaro", "Acireale"}, {"Cavese", "Tricase"}, {"Fasano", "Giugliano"}, {"Foggia", "Campobasso"},
    {"Gela", "PaternÚ"}, {"Martina", "Igea Virtus"}, {"NardÚ", "Fidelis Andria"}, {"Puteolana", "Frosinone"},
    {"Sant'Anastasia", "Palmese"},
    // round 9: 28 Oct 2001
    {"Acireale", "Foggia"}, {"Fidelis Andria", "Campobasso"}, {"Frosinone", "NardÚ"}, {"Giugliano", "Gela"},
    {"Igea Virtus", "Cavese"}, {"Palmese", "Fasano"}, {"PaternÚ", "Puteolana"}, {"Sant'Anastasia", "Martina"},
    {"Tricase", "Catanzaro"},
    // round 10: 4 Nov 2001
    {"Campobasso", "Acireale"}, {"Catanzaro", "PaternÚ"}, {"Cavese", "Giugliano"}, {"Fasano", "Sant'Anastasia"},
    {"Foggia", "Frosinone"}, {"Gela", "Tricase"}, {"Martina", "Palmese"}, {"NardÚ", "Igea Virtus"},
    {"Puteolana", "Fidelis Andria"},
    // round 11: 11 Nov 2001
    {"Cavese", "Fasano"}, {"Frosinone", "Acireale"}, {"Giugliano", "Campobasso"}, {"Igea Virtus", "Puteolana"},
    {"Martina", "Foggia"}, {"Palmese", "Gela"}, {"PaternÚ", "Fidelis Andria"}, {"Sant'Anastasia", "Catanzaro"},
    {"Tricase", "NardÚ"},
    // round 12: 18 Nov 2001
    {"Acireale", "Igea Virtus"}, {"Campobasso", "Frosinone"}, {"Catanzaro", "Cavese"}, {"Fasano", "Martina"},
    {"Fidelis Andria", "Sant'Anastasia"}, {"Foggia", "Tricase"}, {"Gela", "NardÚ"}, {"Giugliano", "PaternÚ"},
    {"Puteolana", "Palmese"},
    // round 13: 25 Nov 2001
    {"Catanzaro", "Campobasso"}, {"Cavese", "PaternÚ"}, {"Fasano", "Acireale"}, {"Gela", "Frosinone"},
    {"Martina", "Puteolana"}, {"NardÚ", "Foggia"}, {"Palmese", "Igea Virtus"}, {"Sant'Anastasia", "Giugliano"},
    {"Tricase", "Fidelis Andria"},
    // round 14: 2 Dec 2001
    {"Acireale", "Martina"}, {"Campobasso", "Gela"}, {"Fidelis Andria", "Fasano"}, {"Foggia", "Catanzaro"},
    {"Frosinone", "Cavese"}, {"Giugliano", "Palmese"}, {"Igea Virtus", "Tricase"}, {"PaternÚ", "Sant'Anastasia"},
    {"Puteolana", "NardÚ"},
    // round 15: 9 Dec 2001
    {"Catanzaro", "Puteolana"}, {"Cavese", "Fidelis Andria"}, {"Fasano", "Foggia"}, {"Gela", "Igea Virtus"},
    {"Martina", "Frosinone"}, {"NardÚ", "Acireale"}, {"Palmese", "PaternÚ"}, {"Sant'Anastasia", "Campobasso"},
    {"Tricase", "Giugliano"},
    // round 16: 16 Dec 2001
    {"Acireale", "Palmese"}, {"Campobasso", "Tricase"}, {"Fidelis Andria", "Catanzaro"}, {"Foggia", "Cavese"},
    {"Frosinone", "Sant'Anastasia"}, {"Giugliano", "Martina"}, {"Igea Virtus", "Fasano"}, {"PaternÚ", "NardÚ"},
    {"Puteolana", "Gela"},
    // round 17: 23 Dec 2001
    {"Catanzaro", "Igea Virtus"}, {"Cavese", "Acireale"}, {"Fasano", "Puteolana"}, {"Gela", "Fidelis Andria"},
    {"Martina", "Campobasso"}, {"NardÚ", "Giugliano"}, {"Palmese", "Frosinone"}, {"Sant'Anastasia", "Foggia"},
    {"Tricase", "PaternÚ"},
    // round 18: 6 Jan 2002
    {"Fidelis Andria", "Acireale"}, {"Igea Virtus", "Campobasso"}, {"Giugliano", "Catanzaro"}, {"Martina", "Cavese"},
    {"Puteolana", "Foggia"}, {"PaternÚ", "Frosinone"}, {"Fasano", "Gela"}, {"Palmese", "NardÚ"},
    {"Sant'Anastasia", "Tricase"},
    // round 19: 13 Jan 2002
    {"NardÚ", "Fasano"}, {"Frosinone", "Fidelis Andria"}, {"Acireale", "Giugliano"}, {"Foggia", "Igea Virtus"},
    {"Gela", "Martina"}, {"Catanzaro", "Palmese"}, {"Campobasso", "PaternÚ"}, {"Tricase", "Puteolana"},
    {"Cavese", "Sant'Anastasia"},
    // round 20: 20 Jan 2002
    {"PaternÚ", "Acireale"}, {"Puteolana", "Campobasso"}, {"Fasano", "Catanzaro"}, {"Martina", "Fidelis Andria"},
    {"Giugliano", "Foggia"}, {"Igea Virtus", "Frosinone"}, {"Sant'Anastasia", "Gela"}, {"Cavese", "NardÚ"},
    {"Palmese", "Tricase"},
    // round 21: 27 Jan 2002
    {"Gela", "Cavese"}, {"Tricase", "Fasano"}, {"Frosinone", "Giugliano"}, {"Fidelis Andria", "Igea Virtus"},
    {"Catanzaro", "Martina"}, {"Campobasso", "Palmese"}, {"Foggia", "PaternÚ"}, {"Acireale", "Puteolana"},
    {"NardÚ", "Sant'Anastasia"},
    // round 22: 3 Feb 2002
    {"Sant'Anastasia", "Acireale"}, {"Fasano", "Campobasso"}, {"Gela", "Catanzaro"}, {"Giugliano", "Fidelis Andria"},
    {"Palmese", "Foggia"}, {"Tricase", "Frosinone"}, {"Martina", "NardÚ"}, {"Igea Virtus", "PaternÚ"},
    {"Cavese", "Puteolana"},
    // round 23: 10 Feb 2002
    {"Campobasso", "Cavese"}, {"Frosinone", "Fasano"}, {"Foggia", "Gela"}, {"Giugliano", "Igea Virtus"},
    {"PaternÚ", "Martina"}, {"Catanzaro", "NardÚ"}, {"Fidelis Andria", "Palmese"}, {"Puteolana", "Sant'Anastasia"},
    {"Acireale", "Tricase"},
    // round 24: 17 Feb 2002
    {"Gela", "Acireale"}, {"NardÚ", "Campobasso"}, {"Foggia", "Fidelis Andria"}, {"Catanzaro", "Frosinone"},
    {"Puteolana", "Giugliano"}, {"Sant'Anastasia", "Igea Virtus"}, {"Cavese", "Palmese"}, {"Fasano", "PaternÚ"},
    {"Martina", "Tricase"},
    // round 25: 24 Feb 2002
    {"Acireale", "Catanzaro"}, {"Tricase", "Cavese"}, {"Giugliano", "Fasano"}, {"Campobasso", "Foggia"},
    {"PaternÚ", "Gela"}, {"Igea Virtus", "Martina"}, {"Fidelis Andria", "NardÚ"}, {"Frosinone", "Puteolana"},
    {"Palmese", "Sant'Anastasia"},
    // round 26: 3 Mar 2002
    {"Foggia", "Acireale"}, {"Campobasso", "Fidelis Andria"}, {"NardÚ", "Frosinone"}, {"Gela", "Giugliano"},
    {"Cavese", "Igea Virtus"}, {"Fasano", "Palmese"}, {"Puteolana", "PaternÚ"}, {"Martina", "Sant'Anastasia"},
    {"Catanzaro", "Tricase"},
    // round 27: 10 Mar 2002
    {"Acireale", "Campobasso"}, {"PaternÚ", "Catanzaro"}, {"Giugliano", "Cavese"}, {"Sant'Anastasia", "Fasano"},
    {"Frosinone", "Foggia"}, {"Tricase", "Gela"}, {"Palmese", "Martina"}, {"Igea Virtus", "NardÚ"},
    {"Fidelis Andria", "Puteolana"},
    // round 28: 24 Mar 2002
    {"Fasano", "Cavese"}, {"Acireale", "Frosinone"}, {"Campobasso", "Giugliano"}, {"Puteolana", "Igea Virtus"},
    {"Foggia", "Martina"}, {"Gela", "Palmese"}, {"Fidelis Andria", "PaternÚ"}, {"Catanzaro", "Sant'Anastasia"},
    {"NardÚ", "Tricase"},
    // round 29: 30 Mar 2002
    {"Igea Virtus", "Acireale"}, {"Frosinone", "Campobasso"}, {"Cavese", "Catanzaro"}, {"Martina", "Fasano"},
    {"Sant'Anastasia", "Fidelis Andria"}, {"Tricase", "Foggia"}, {"NardÚ", "Gela"}, {"PaternÚ", "Giugliano"},
    {"Palmese", "Puteolana"},
    // round 30: 7 Apr 2002
    {"Campobasso", "Catanzaro"}, {"PaternÚ", "Cavese"}, {"Acireale", "Fasano"}, {"Frosinone", "Gela"},
    {"Puteolana", "Martina"}, {"Foggia", "NardÚ"}, {"Igea Virtus", "Palmese"}, {"Giugliano", "Sant'Anastasia"},
    {"Fidelis Andria", "Tricase"},
    // round 31: 14 Apr 2002
    {"Martina", "Acireale"}, {"Gela", "Campobasso"}, {"Fasano", "Fidelis Andria"}, {"Catanzaro", "Foggia"},
    {"Cavese", "Frosinone"}, {"Palmese", "Giugliano"}, {"Tricase", "Igea Virtus"}, {"Sant'Anastasia", "PaternÚ"},
    {"NardÚ", "Puteolana"},
    // round 32: 21 Apr 2002
    {"Puteolana", "Catanzaro"}, {"Fidelis Andria", "Cavese"}, {"Foggia", "Fasano"}, {"Igea Virtus", "Gela"},
    {"Frosinone", "Martina"}, {"Acireale", "NardÚ"}, {"PaternÚ", "Palmese"}, {"Campobasso", "Sant'Anastasia"},
    {"Giugliano", "Tricase"},
    // round 33: 28 Apr 2002
    {"Palmese", "Acireale"}, {"Tricase", "Campobasso"}, {"Catanzaro", "Fidelis Andria"}, {"Cavese", "Foggia"},
    {"Sant'Anastasia", "Frosinone"}, {"Martina", "Giugliano"}, {"Fasano", "Igea Virtus"}, {"NardÚ", "PaternÚ"},
    {"Gela", "Puteolana"},
    // round 34: 5 May 2002
    {"Igea Virtus", "Catanzaro"}, {"Acireale", "Cavese"}, {"Puteolana", "Fasano"}, {"Fidelis Andria", "Gela"},
    {"Campobasso", "Martina"}, {"Giugliano", "NardÚ"}, {"Frosinone", "Palmese"}, {"Foggia", "Sant'Anastasia"},
    {"PaternÚ", "Tricase"},
};

constexpr AssertionLines c_lines(std::array<std::uint16_t, 5> construct, std::array<std::uint16_t, 3> calendar,
                                 std::uint16_t collect, std::array<std::uint16_t, 4> new_season, std::uint16_t advance,
                                 std::array<std::uint16_t, 3> playoff, std::uint16_t preset_allocation,
                                 std::uint16_t preset_count) {
    return {construct, calendar, collect, new_season, advance, playoff, preset_allocation, preset_count};
}
constexpr std::array<std::uint16_t, 5> c1a_construct{0x49, 0x50, 0x5a, 0x63, 0x6a};
constexpr std::array<std::uint16_t, 3> c1a_calendar{0xab, 0x155, 0x18f};
constexpr std::array<std::uint16_t, 4> c1a_new_season{0x220, 0x227, 0x22d, 0x234};
// The pools' texts: every Serie C pool starts with its 15-character file name.
constexpr PoolText pool_text(std::uint16_t preset_count) { return {0, 0x10, 0x1d, 0x23, 0x54, preset_count}; }
// The champion's cup (the cell of its competition id).
constexpr std::int32_t champion_cup = -0x6ad4;
// The C2 playoff routines lack the 17-instruction champion step before their first call.
constexpr std::int32_t no_champion_step = -0x44;

// Role order: construct, destroy, new_season, advance_stage, create_playoff_stages, stage_calendar, club_event,
// describe_fixture, result_points, configure, prepare_moves, collect_clubs, preset_fixtures.
constexpr Binding c1a_binding{
    {0x1054eeb0, 0x1054f1f0, 0x10550340, 0x105505e0, 0x105506a0, 0x1054f2f0, 0x10550a40, 0x10550c70, 0x10550dd0,
     0x10550260, 0x10550f00, 0x10550110, 0x10550fd0},
    -0x5fe4, -0x44d0, -0x6760, {-0x675c}, {-0x6764}, champion_cup, 0, 0xb4, true, -0x36e0, false, pool_text(0x10d), c1a_names,
    c_lines(c1a_construct, c1a_calendar, 0x1bd, c1a_new_season, 0x250, {0x27c, 0x290, 0x2b3}, 0x3fd, 0x536)};
// C1B links on to C2A only when the nation has its fourth level (bit 4 of the nation's byte +0x120).
constexpr Binding c1b_binding{
    {0x105545f0, 0x10554930, 0x10555aa0, 0x10555d40, 0x10555e00, 0x10554a30, 0x105561a0, 0x105563d0, 0x10556530,
     0x105559a0, 0x10556660, 0x10555850, 0x10556730},
    -0x5fe0, -0x44cc, -0x6764, {-0x6760}, {-0x6768, 4}, champion_cup, 0, 0xd4, false, -0x36dc, true, pool_text(0x124), c1b_names,
    c_lines({0x4a, 0x51, 0x5b, 0x64, 0x6b}, {0xac, 0x156, 0x190}, 0x1be, {0x224, 0x22b, 0x231, 0x238}, 0x255,
            {0x281, 0x295, 0x2b8}, 0x404, 0x53d)};
constexpr Binding c2a_binding{
    {0x10559d50, 0x1055a090, 0x1055b1e0, 0x1055b480, 0x1055b540, 0x1055a190, 0x1055b8a0, 0x1055bad0, 0x1055bc30,
     0x1055b100, 0, 0x1055afb0, 0x1055bd60},
    -0x5fdc, -0x44c8, -0x6768, {-0x6764}, {-0x676c}, 0, no_champion_step, 0xb4, true, -0x36d8, false, pool_text(0x132), c2a_names,
    c_lines(c1a_construct, c1a_calendar, 0x1bd, c1a_new_season, 0x251, {0x276, 0x28a, 0x2ad}, 0x3ce, 0x508)};
constexpr Binding c2b_binding{
    {0x1055f380, 0x1055f6c0, 0x10560810, 0x10560ab0, 0x10560b70, 0x1055f7c0, 0x10560ed0, 0x10561100, 0x10561260,
     0x10560730, 0, 0x105605e0, 0x10561390},
    -0x5fd8, -0x44c4, -0x676c, {-0x6768}, {-0x6770}, 0, no_champion_step, 0xb4, true, -0x36d4, false, pool_text(0x121), c2b_names,
    c_lines(c1a_construct, c1a_calendar, 0x1bd, {0x226, 0x22d, 0x233, 0x23a}, 0x256, {0x27b, 0x28f, 0x2b2}, 0x3d3,
            0x50d)};
// C2C is the last division: no next link.
constexpr Binding c2c_binding{
    {0x105649b0, 0x10564cf0, 0x10565e40, 0x105660e0, 0x105661a0, 0x10564df0, 0x10566500, 0x10566730, 0x10566890,
     0x10565d60, 0, 0x10565c10, 0x105669c0},
    -0x5fd4, -0x44c0, -0x6770, {-0x676c}, {0}, 0, no_champion_step, 0xb0, true, -0x36d0, false, pool_text(0x127), c2c_names,
    c_lines(c1a_construct, c1a_calendar, 0x1bd, c1a_new_season, 0x250, {0x275, 0x289, 0x2ac}, 0x3cd, 0x507)};

// Every pairing names a club its binding's pool has.
constexpr bool names_pooled(std::span<const Pairing> pairings, std::span<const PooledName> names) {
    const auto pooled = [&](std::string_view name) {
        for (const auto& entry : names)
            if (entry.name == name) return true;
        return false;
    };
    for (const auto& pairing : pairings)
        if (!pooled(pairing.home) || !pooled(pairing.away)) return false;
    return true;
}
static_assert(names_pooled(c1a_pairings, c1a_names) && names_pooled(c1b_pairings, c1b_names) &&
              names_pooled(c2a_pairings, c2a_names) && names_pooled(c2b_pairings, c2b_names) &&
              names_pooled(c2c_pairings, c2c_names));
static_assert(std::size(c1a_pairings) == 34 * 9 && std::size(c1b_pairings) == 34 * 9 &&
              std::size(c2a_pairings) == 34 * 9 && std::size(c2b_pairings) == 34 * 9 &&
              std::size(c2c_pairings) == 34 * 9);
}

constexpr Rules serie_c1a_rules = serie_c({c1a_dates, c1a_pairings}, ChampionCup::enters, MovePlaces::promotion_playoff);
constexpr Rules serie_c1b_rules = serie_c({c1b_dates, c1b_pairings}, ChampionCup::enters, MovePlaces::promotion_playoff);
constexpr Rules serie_c2a_rules = serie_c({c2a_dates, c2a_pairings}, ChampionCup::none, MovePlaces::table);
constexpr Rules serie_c2b_rules = serie_c({c2b_dates, c2b_pairings}, ChampionCup::none, MovePlaces::table);
constexpr Rules serie_c2c_rules = serie_c({c2c_dates, c2c_pairings}, ChampionCup::none, MovePlaces::table);

static_assert(valid(serie_c1a_rules) && valid(serie_c1b_rules) && valid(serie_c2a_rules) && valid(serie_c2b_rules) &&
              valid(serie_c2c_rules));

constexpr Profile serie_c1a{c1a_binding, RuleCompetition::italian_serie_c1a, &serie_c1a_rules,
                            [](const CompetitionRules& rules) { return rules.italy.serie_c1a; }};
constexpr Profile serie_c1b{c1b_binding, RuleCompetition::italian_serie_c1b, &serie_c1b_rules,
                            [](const CompetitionRules& rules) { return rules.italy.serie_c1b; }};
constexpr Profile serie_c2a{c2a_binding, RuleCompetition::italian_serie_c2a, &serie_c2a_rules,
                            [](const CompetitionRules& rules) { return rules.italy.serie_c2a; }};
constexpr Profile serie_c2b{c2b_binding, RuleCompetition::italian_serie_c2b, &serie_c2b_rules,
                            [](const CompetitionRules& rules) { return rules.italy.serie_c2b; }};
constexpr Profile serie_c2c{c2c_binding, RuleCompetition::italian_serie_c2c, &serie_c2c_rules,
                            [](const CompetitionRules& rules) { return rules.italy.serie_c2c; }};
}
}
