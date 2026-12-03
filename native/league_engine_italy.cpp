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
constexpr TableRules serie_c_table{2, 1, 3, 1, 2, {tie_break::goal_difference, tie_break::goals_scored, 0, 0}, 3,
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

// ---- Serie A and B -------------------------------------------------------------------------------------------------

// The televised rounds' match slots (0x104a9890: three signed bytes and a word); the other rounds have one, unscheduled.
constexpr MatchSlot serie_a_tv_slots[] = {{6, 2, 2, 0}, {5, 2, 2, 0}, {-1, -1, -1, 0}};
constexpr LeagueRound serie_a_calendar[] = {
    {{28, 7, false, 6}, 1, serie_a_tv_slots}, {{9, 8, false, 6}, 1, serie_a_tv_slots},
    {{16, 8, false, 6}, 1, serie_a_tv_slots}, {{23, 8, false, 6}, 1, serie_a_tv_slots},
    {{30, 8, false, 6}, 1, serie_a_tv_slots}, {{10, 9, false, 6}, 1, serie_a_tv_slots},
    {{14, 9, false, 6}, 1, serie_a_tv_slots}, {{21, 9, false, 6}, 1, serie_a_tv_slots},
    {{28, 9, false, 6}, 1, serie_a_tv_slots}, {{4, 10, false, 6}, 1, serie_a_tv_slots},
    {{18, 10, false, 6}, 1, serie_a_tv_slots}, {{25, 10, false, 6}, 1, serie_a_tv_slots},
    {{2, 11, false, 6}, 1, serie_a_tv_slots}, {{9, 11, false, 6}, 1, serie_a_tv_slots},
    {{16, 11, false, 6}, 1, serie_a_tv_slots}, {{6, 0, true, 2}, 2}, {{13, 0, true, 6}, 1, serie_a_tv_slots},
    {{20, 0, true, 6}, 1, serie_a_tv_slots}, {{27, 0, true, 6}, 1, serie_a_tv_slots},
    {{3, 1, true, 6}, 1, serie_a_tv_slots}, {{10, 1, true, 6}, 1, serie_a_tv_slots},
    {{17, 1, true, 6}, 1, serie_a_tv_slots}, {{24, 1, true, 6}, 1, serie_a_tv_slots},
    {{3, 2, true, 6}, 1, serie_a_tv_slots}, {{10, 2, true, 6}, 1, serie_a_tv_slots},
    {{17, 2, true, 6}, 1, serie_a_tv_slots}, {{24, 2, true, 6}, 1, serie_a_tv_slots}, {{30, 2, true, 5}, 1},
    {{7, 3, true, 6}, 1, serie_a_tv_slots}, {{14, 3, true, 6}, 1, serie_a_tv_slots}, {{21, 3, true, 6}, 1},
    {{28, 3, true, 6}, 1}, {{5, 4, true, 6}, 1}, {{12, 4, true, 6}, 1},
};
// The club names of ITA_SER_A.CPP's string pool the preset fixtures pass (pool offsets).
constexpr PooledName a_names[] = {
    {"Bologna", 0x21}, {"Atalanta", 0x29}, {"Brescia", 0x32}, {"Milan", 0x3a}, {"Fiorentina", 0x40}, {"Chievo", 0x4b},
    {"Inter", 0x52}, {"Perugia", 0x58}, {"Juventus", 0x60}, {"Venezia", 0x69}, {"Lazio", 0x71}, {"Piacenza", 0x77},
    {"Lecce", 0x80}, {"Parma", 0x86}, {"Udinese", 0x8c}, {"Torino", 0x94}, {"Verona", 0x9b}, {"Roma", 0xa2},
};
// Serie A: the 2001/02 fixture list, 9 matches a round (zero-based months, as DATE.CPP takes them).
constexpr PresetDate a_dates[] = {
    {28, 7, 2001}, {9, 8, 2001}, {16, 8, 2001}, {23, 8, 2001}, {30, 8, 2001}, {10, 9, 2001}, {14, 9, 2001},
    {21, 9, 2001}, {28, 9, 2001}, {4, 10, 2001}, {18, 10, 2001}, {25, 10, 2001}, {2, 11, 2001}, {9, 11, 2001},
    {16, 11, 2001}, {6, 0, 2002}, {13, 0, 2002}, {20, 0, 2002}, {27, 0, 2002}, {3, 1, 2002}, {10, 1, 2002},
    {17, 1, 2002}, {24, 1, 2002}, {3, 2, 2002}, {10, 2, 2002}, {17, 2, 2002}, {24, 2, 2002}, {30, 2, 2002},
    {7, 3, 2002}, {14, 3, 2002}, {21, 3, 2002}, {28, 3, 2002}, {5, 4, 2002}, {12, 4, 2002},
};
constexpr Pairing a_pairings[] = {
    // round 1: 28 Aug 2001
    {"Bologna", "Atalanta"}, {"Brescia", "Milan"}, {"Fiorentina", "Chievo"}, {"Inter", "Perugia"},
    {"Juventus", "Venezia"}, {"Lazio", "Piacenza"}, {"Lecce", "Parma"}, {"Udinese", "Torino"}, {"Verona", "Roma"},
    // round 2: 9 Sep 2001
    {"Atalanta", "Juventus"}, {"Chievo", "Bologna"}, {"Milan", "Fiorentina"}, {"Parma", "Inter"},
    {"Perugia", "Lazio"}, {"Piacenza", "Lecce"}, {"Roma", "Udinese"}, {"Torino", "Brescia"}, {"Venezia", "Verona"},
    // round 3: 16 Sep 2001
    {"Bologna", "Parma"}, {"Brescia", "Lecce"}, {"Fiorentina", "Atalanta"}, {"Inter", "Venezia"},
    {"Juventus", "Chievo"}, {"Lazio", "Torino"}, {"Piacenza", "Roma"}, {"Udinese", "Milan"}, {"Verona", "Perugia"},
    // round 4: 23 Sep 2001
    {"Atalanta", "Verona"}, {"Chievo", "Piacenza"}, {"Lecce", "Juventus"}, {"Milan", "Lazio"}, {"Parma", "Brescia"},
    {"Perugia", "Udinese"}, {"Roma", "Fiorentina"}, {"Torino", "Inter"}, {"Venezia", "Bologna"},
    // round 5: 30 Sep 2001
    {"Brescia", "Atalanta"}, {"Fiorentina", "Venezia"}, {"Inter", "Bologna"}, {"Juventus", "Roma"},
    {"Lazio", "Parma"}, {"Perugia", "Milan"}, {"Piacenza", "Torino"}, {"Udinese", "Chievo"}, {"Verona", "Lecce"},
    // round 6: 10 Oct 2001
    {"Atalanta", "Milan"}, {"Bologna", "Udinese"}, {"Chievo", "Lazio"}, {"Fiorentina", "Juventus"},
    {"Inter", "Verona"}, {"Lecce", "Perugia"}, {"Roma", "Brescia"}, {"Torino", "Parma"}, {"Venezia", "Piacenza"},
    // round 7: 14 Oct 2001
    {"Brescia", "Chievo"}, {"Juventus", "Torino"}, {"Lazio", "Atalanta"}, {"Lecce", "Fiorentina"},
    {"Milan", "Venezia"}, {"Parma", "Piacenza"}, {"Perugia", "Roma"}, {"Udinese", "Inter"}, {"Verona", "Bologna"},
    // round 8: 21 Oct 2001
    {"Atalanta", "Udinese"}, {"Bologna", "Juventus"}, {"Chievo", "Parma"}, {"Fiorentina", "Verona"},
    {"Inter", "Milan"}, {"Piacenza", "Brescia"}, {"Roma", "Lecce"}, {"Torino", "Perugia"}, {"Venezia", "Lazio"},
    // round 9: 28 Oct 2001
    {"Brescia", "Venezia"}, {"Chievo", "Torino"}, {"Juventus", "Inter"}, {"Lecce", "Atalanta"}, {"Milan", "Bologna"},
    {"Parma", "Verona"}, {"Perugia", "Piacenza"}, {"Roma", "Lazio"}, {"Udinese", "Fiorentina"},
    // round 10: 4 Nov 2001
    {"Atalanta", "Roma"}, {"Bologna", "Fiorentina"}, {"Inter", "Lecce"}, {"Lazio", "Brescia"}, {"Parma", "Perugia"},
    {"Piacenza", "Udinese"}, {"Torino", "Milan"}, {"Venezia", "Chievo"}, {"Verona", "Juventus"},
    // round 11: 18 Nov 2001
    {"Atalanta", "Venezia"}, {"Fiorentina", "Torino"}, {"Juventus", "Parma"}, {"Lecce", "Bologna"},
    {"Milan", "Piacenza"}, {"Perugia", "Brescia"}, {"Roma", "Inter"}, {"Udinese", "Lazio"}, {"Verona", "Chievo"},
    // round 12: 25 Nov 2001
    {"Bologna", "Roma"}, {"Brescia", "Udinese"}, {"Chievo", "Perugia"}, {"Inter", "Fiorentina"},
    {"Lazio", "Juventus"}, {"Parma", "Milan"}, {"Piacenza", "Atalanta"}, {"Torino", "Verona"}, {"Venezia", "Lecce"},
    // round 13: 2 Dec 2001
    {"Atalanta", "Inter"}, {"Bologna", "Torino"}, {"Fiorentina", "Piacenza"}, {"Juventus", "Perugia"},
    {"Lecce", "Lazio"}, {"Milan", "Chievo"}, {"Roma", "Venezia"}, {"Udinese", "Parma"}, {"Verona", "Brescia"},
    // round 14: 9 Dec 2001
    {"Brescia", "Inter"}, {"Chievo", "Lecce"}, {"Lazio", "Fiorentina"}, {"Milan", "Juventus"}, {"Parma", "Roma"},
    {"Perugia", "Venezia"}, {"Piacenza", "Bologna"}, {"Torino", "Atalanta"}, {"Udinese", "Verona"},
    // round 15: 16 Dec 2001
    {"Atalanta", "Parma"}, {"Bologna", "Perugia"}, {"Fiorentina", "Brescia"}, {"Inter", "Chievo"},
    {"Juventus", "Piacenza"}, {"Lecce", "Torino"}, {"Roma", "Milan"}, {"Venezia", "Udinese"}, {"Verona", "Lazio"},
    // round 16: 6 Jan 2002
    {"Brescia", "Juventus"}, {"Chievo", "Roma"}, {"Lazio", "Bologna"}, {"Milan", "Verona"}, {"Parma", "Fiorentina"},
    {"Perugia", "Atalanta"}, {"Piacenza", "Inter"}, {"Torino", "Venezia"}, {"Udinese", "Lecce"},
    // round 17: 13 Jan 2002
    {"Atalanta", "Chievo"}, {"Bologna", "Brescia"}, {"Fiorentina", "Perugia"}, {"Inter", "Lazio"},
    {"Juventus", "Udinese"}, {"Lecce", "Milan"}, {"Roma", "Torino"}, {"Venezia", "Parma"}, {"Verona", "Piacenza"},
    // round 18: 20 Jan 2002
    {"Atalanta", "Bologna"}, {"Milan", "Brescia"}, {"Chievo", "Fiorentina"}, {"Perugia", "Inter"},
    {"Venezia", "Juventus"}, {"Piacenza", "Lazio"}, {"Parma", "Lecce"}, {"Torino", "Udinese"}, {"Roma", "Verona"},
    // round 19: 27 Jan 2002
    {"Juventus", "Atalanta"}, {"Bologna", "Chievo"}, {"Fiorentina", "Milan"}, {"Inter", "Parma"},
    {"Lazio", "Perugia"}, {"Lecce", "Piacenza"}, {"Udinese", "Roma"}, {"Brescia", "Torino"}, {"Verona", "Venezia"},
    // round 20: 3 Feb 2002
    {"Parma", "Bologna"}, {"Lecce", "Brescia"}, {"Atalanta", "Fiorentina"}, {"Venezia", "Inter"},
    {"Chievo", "Juventus"}, {"Torino", "Lazio"}, {"Roma", "Piacenza"}, {"Milan", "Udinese"}, {"Perugia", "Verona"},
    // round 21: 10 Feb 2002
    {"Verona", "Atalanta"}, {"Piacenza", "Chievo"}, {"Juventus", "Lecce"}, {"Lazio", "Milan"}, {"Brescia", "Parma"},
    {"Udinese", "Perugia"}, {"Fiorentina", "Roma"}, {"Inter", "Torino"}, {"Bologna", "Venezia"},
    // round 22: 17 Feb 2002
    {"Atalanta", "Brescia"}, {"Venezia", "Fiorentina"}, {"Bologna", "Inter"}, {"Roma", "Juventus"},
    {"Parma", "Lazio"}, {"Milan", "Perugia"}, {"Torino", "Piacenza"}, {"Chievo", "Udinese"}, {"Lecce", "Verona"},
    // round 23: 24 Feb 2002
    {"Milan", "Atalanta"}, {"Udinese", "Bologna"}, {"Lazio", "Chievo"}, {"Juventus", "Fiorentina"},
    {"Verona", "Inter"}, {"Perugia", "Lecce"}, {"Brescia", "Roma"}, {"Parma", "Torino"}, {"Piacenza", "Venezia"},
    // round 24: 3 Mar 2002
    {"Chievo", "Brescia"}, {"Torino", "Juventus"}, {"Atalanta", "Lazio"}, {"Fiorentina", "Lecce"},
    {"Venezia", "Milan"}, {"Piacenza", "Parma"}, {"Roma", "Perugia"}, {"Inter", "Udinese"}, {"Bologna", "Verona"},
    // round 25: 10 Mar 2002
    {"Udinese", "Atalanta"}, {"Juventus", "Bologna"}, {"Parma", "Chievo"}, {"Verona", "Fiorentina"},
    {"Milan", "Inter"}, {"Brescia", "Piacenza"}, {"Lecce", "Roma"}, {"Perugia", "Torino"}, {"Lazio", "Venezia"},
    // round 26: 17 Mar 2002
    {"Venezia", "Brescia"}, {"Torino", "Chievo"}, {"Inter", "Juventus"}, {"Atalanta", "Lecce"}, {"Bologna", "Milan"},
    {"Verona", "Parma"}, {"Piacenza", "Perugia"}, {"Lazio", "Roma"}, {"Fiorentina", "Udinese"},
    // round 27: 24 Mar 2002
    {"Roma", "Atalanta"}, {"Fiorentina", "Bologna"}, {"Lecce", "Inter"}, {"Brescia", "Lazio"}, {"Perugia", "Parma"},
    {"Udinese", "Piacenza"}, {"Milan", "Torino"}, {"Chievo", "Venezia"}, {"Juventus", "Verona"},
    // round 28: 30 Mar 2002
    {"Venezia", "Atalanta"}, {"Torino", "Fiorentina"}, {"Parma", "Juventus"}, {"Bologna", "Lecce"},
    {"Piacenza", "Milan"}, {"Brescia", "Perugia"}, {"Inter", "Roma"}, {"Lazio", "Udinese"}, {"Chievo", "Verona"},
    // round 29: 7 Apr 2002
    {"Roma", "Bologna"}, {"Udinese", "Brescia"}, {"Perugia", "Chievo"}, {"Fiorentina", "Inter"},
    {"Juventus", "Lazio"}, {"Milan", "Parma"}, {"Atalanta", "Piacenza"}, {"Verona", "Torino"}, {"Lecce", "Venezia"},
    // round 30: 14 Apr 2002
    {"Inter", "Atalanta"}, {"Torino", "Bologna"}, {"Piacenza", "Fiorentina"}, {"Perugia", "Juventus"},
    {"Lazio", "Lecce"}, {"Chievo", "Milan"}, {"Venezia", "Roma"}, {"Parma", "Udinese"}, {"Brescia", "Verona"},
    // round 31: 21 Apr 2002
    {"Inter", "Brescia"}, {"Lecce", "Chievo"}, {"Fiorentina", "Lazio"}, {"Juventus", "Milan"}, {"Roma", "Parma"},
    {"Venezia", "Perugia"}, {"Bologna", "Piacenza"}, {"Atalanta", "Torino"}, {"Verona", "Udinese"},
    // round 32: 28 Apr 2002
    {"Parma", "Atalanta"}, {"Perugia", "Bologna"}, {"Brescia", "Fiorentina"}, {"Chievo", "Inter"},
    {"Piacenza", "Juventus"}, {"Torino", "Lecce"}, {"Milan", "Roma"}, {"Udinese", "Venezia"}, {"Lazio", "Verona"},
    // round 33: 5 May 2002
    {"Juventus", "Brescia"}, {"Roma", "Chievo"}, {"Bologna", "Lazio"}, {"Verona", "Milan"}, {"Fiorentina", "Parma"},
    {"Atalanta", "Perugia"}, {"Inter", "Piacenza"}, {"Venezia", "Torino"}, {"Lecce", "Udinese"},
    // round 34: 12 May 2002
    {"Chievo", "Atalanta"}, {"Brescia", "Bologna"}, {"Perugia", "Fiorentina"}, {"Lazio", "Inter"},
    {"Udinese", "Juventus"}, {"Milan", "Lecce"}, {"Torino", "Roma"}, {"Parma", "Venezia"}, {"Piacenza", "Verona"},
};
// The televised rounds' match slots (0x104a9890: three signed bytes and a word); the other rounds have one, unscheduled.
constexpr MatchSlot serie_b_tv_slots[] = {{4, 2, 2, 0}, {0, 2, 2, 0}, {-1, -1, -1, 0}};
constexpr LeagueRound serie_b_calendar[] = {
    {{29, 7, false, 6}, 1, serie_b_tv_slots}, {{5, 8, false, 6}, 1, serie_b_tv_slots},
    {{12, 8, false, 6}, 1, serie_b_tv_slots}, {{19, 8, false, 6}, 1, serie_b_tv_slots},
    {{26, 8, false, 6}, 1, serie_b_tv_slots}, {{3, 9, false, 6}, 1, serie_b_tv_slots},
    {{10, 9, false, 6}, 1, serie_b_tv_slots}, {{17, 9, false, 6}, 1, serie_b_tv_slots},
    {{24, 9, false, 6}, 1, serie_b_tv_slots}, {{31, 9, false, 6}, 1, serie_b_tv_slots},
    {{7, 10, false, 6}, 1, serie_b_tv_slots}, {{14, 10, false, 6}, 1, serie_b_tv_slots},
    {{21, 10, false, 6}, 1, serie_b_tv_slots}, {{28, 10, false, 6}, 1, serie_b_tv_slots},
    {{5, 11, false, 6}, 1, serie_b_tv_slots}, {{12, 11, false, 6}, 1, serie_b_tv_slots},
    {{19, 11, false, 6}, 1, serie_b_tv_slots}, {{6, 0, true, 3}, 2}, {{9, 0, true, 6}, 1, serie_b_tv_slots},
    {{16, 0, true, 6}, 1, serie_b_tv_slots}, {{19, 0, true, 6}, 1}, {{23, 0, true, 6}, 1, serie_b_tv_slots},
    {{30, 0, true, 6}, 1, serie_b_tv_slots}, {{6, 1, true, 6}, 1, serie_b_tv_slots},
    {{13, 1, true, 6}, 1, serie_b_tv_slots}, {{20, 1, true, 6}, 1, serie_b_tv_slots},
    {{27, 1, true, 6}, 1, serie_b_tv_slots}, {{5, 2, true, 6}, 1, serie_b_tv_slots},
    {{12, 2, true, 6}, 1, serie_b_tv_slots}, {{19, 2, true, 6}, 1, serie_b_tv_slots},
    {{26, 2, true, 6}, 1, serie_b_tv_slots}, {{2, 3, true, 6}, 1, serie_b_tv_slots},
    {{9, 3, true, 6}, 1, serie_b_tv_slots}, {{16, 3, true, 6}, 1, serie_b_tv_slots},
    {{23, 3, true, 6}, 1, serie_b_tv_slots}, {{30, 3, true, 6}, 1}, {{7, 4, true, 6}, 1}, {{14, 4, true, 6}, 1},
};
// The club names of ITA_SER_B.CPP's string pool the preset fixtures pass (pool offsets).
constexpr PooledName b_names[] = {
    {"Ancona", 0x21}, {"Reggina", 0x28}, {"Cagliari", 0x30}, {"Messina", 0x39}, {"Como", 0x41}, {"Crotone", 0x46},
    {"Cosenza", 0x4e}, {"Cittadella", 0x56}, {"Empoli", 0x61}, {"Palermo", 0x68}, {"Genoa", 0x70}, {"Napoli", 0x76},
    {"Modena", 0x7d}, {"Bari", 0x84}, {"Salernitana", 0x89}, {"Sampdoria", 0x95}, {"Ternana", 0x9f}, {"Siena", 0xa7},
    {"Vicenza", 0xad}, {"Pistoiese", 0xb5},
};
// Serie B: the 2001/02 fixture list, 10 matches a round (zero-based months, as DATE.CPP takes them).
constexpr PresetDate b_dates[] = {
    {26, 7, 2001}, {2, 8, 2001}, {9, 8, 2001}, {16, 8, 2001}, {23, 8, 2001}, {30, 8, 2001}, {7, 9, 2001},
    {10, 9, 2001}, {14, 9, 2001}, {28, 9, 2001}, {4, 10, 2001}, {11, 10, 2001}, {18, 10, 2001}, {25, 10, 2001},
    {2, 11, 2001}, {9, 11, 2001}, {16, 11, 2001}, {23, 11, 2001}, {6, 0, 2002}, {13, 0, 2002}, {20, 0, 2002},
    {3, 1, 2002}, {10, 1, 2002}, {17, 1, 2002}, {24, 1, 2002}, {3, 2, 2002}, {10, 2, 2002}, {17, 2, 2002},
    {30, 2, 2002}, {7, 3, 2002}, {14, 3, 2002}, {21, 3, 2002}, {28, 3, 2002}, {5, 4, 2002}, {12, 4, 2002},
    {19, 4, 2002}, {26, 4, 2002}, {2, 5, 2002},
};
constexpr Pairing b_pairings[] = {
    // round 1: 26 Aug 2001
    {"Ancona", "Reggina"}, {"Cagliari", "Messina"}, {"Como", "Crotone"}, {"Cosenza", "Cittadella"},
    {"Empoli", "Palermo"}, {"Genoa", "Napoli"}, {"Modena", "Bari"}, {"Salernitana", "Sampdoria"},
    {"Ternana", "Siena"}, {"Vicenza", "Pistoiese"},
    // round 2: 2 Sep 2001
    {"Bari", "Empoli"}, {"Cittadella", "Salernitana"}, {"Crotone", "Modena"}, {"Messina", "Ternana"},
    {"Napoli", "Ancona"}, {"Palermo", "Cagliari"}, {"Pistoiese", "Genoa"}, {"Reggina", "Como"},
    {"Sampdoria", "Cosenza"}, {"Siena", "Vicenza"},
    // round 3: 9 Sep 2001
    {"Ancona", "Siena"}, {"Cagliari", "Bari"}, {"Cosenza", "Ternana"}, {"Empoli", "Messina"}, {"Genoa", "Como"},
    {"Modena", "Napoli"}, {"Palermo", "Pistoiese"}, {"Reggina", "Sampdoria"}, {"Salernitana", "Crotone"},
    {"Vicenza", "Cittadella"},
    // round 4: 16 Sep 2001
    {"Bari", "Palermo"}, {"Cittadella", "Reggina"}, {"Como", "Salernitana"}, {"Crotone", "Cagliari"},
    {"Messina", "Ancona"}, {"Napoli", "Vicenza"}, {"Pistoiese", "Cosenza"}, {"Sampdoria", "Empoli"},
    {"Siena", "Genoa"}, {"Ternana", "Modena"},
    // round 5: 23 Sep 2001
    {"Ancona", "Crotone"}, {"Cagliari", "Sampdoria"}, {"Cosenza", "Como"}, {"Empoli", "Napoli"}, {"Genoa", "Messina"},
    {"Modena", "Siena"}, {"Palermo", "Cittadella"}, {"Reggina", "Bari"}, {"Salernitana", "Pistoiese"},
    {"Vicenza", "Ternana"},
    // round 6: 30 Sep 2001
    {"Bari", "Crotone"}, {"Cittadella", "Empoli"}, {"Como", "Ancona"}, {"Cosenza", "Reggina"}, {"Messina", "Vicenza"},
    {"Napoli", "Cagliari"}, {"Pistoiese", "Modena"}, {"Sampdoria", "Palermo"}, {"Siena", "Salernitana"},
    {"Ternana", "Genoa"},
    // round 7: 7 Oct 2001
    {"Ancona", "Genoa"}, {"Cagliari", "Siena"}, {"Crotone", "Cittadella"}, {"Empoli", "Pistoiese"},
    {"Modena", "Como"}, {"Reggina", "Palermo"}, {"Salernitana", "Messina"}, {"Sampdoria", "Bari"},
    {"Ternana", "Napoli"}, {"Vicenza", "Cosenza"},
    // round 8: 10 Oct 2001
    {"Ancona", "Sampdoria"}, {"Como", "Ternana"}, {"Cosenza", "Modena"}, {"Empoli", "Cagliari"},
    {"Genoa", "Cittadella"}, {"Messina", "Siena"}, {"Napoli", "Salernitana"}, {"Palermo", "Crotone"},
    {"Pistoiese", "Reggina"}, {"Vicenza", "Bari"},
    // round 9: 14 Oct 2001
    {"Bari", "Genoa"}, {"Cittadella", "Napoli"}, {"Crotone", "Vicenza"}, {"Messina", "Palermo"},
    {"Modena", "Cagliari"}, {"Reggina", "Empoli"}, {"Salernitana", "Cosenza"}, {"Sampdoria", "Pistoiese"},
    {"Siena", "Como"}, {"Ternana", "Ancona"},
    // round 10: 28 Oct 2001
    {"Ancona", "Cittadella"}, {"Cagliari", "Reggina"}, {"Como", "Messina"}, {"Cosenza", "Siena"},
    {"Empoli", "Crotone"}, {"Genoa", "Salernitana"}, {"Napoli", "Sampdoria"}, {"Palermo", "Ternana"},
    {"Pistoiese", "Bari"}, {"Vicenza", "Modena"},
    // round 11: 4 Nov 2001
    {"Bari", "Napoli"}, {"Cittadella", "Cagliari"}, {"Como", "Vicenza"}, {"Crotone", "Reggina"},
    {"Genoa", "Sampdoria"}, {"Messina", "Cosenza"}, {"Modena", "Empoli"}, {"Salernitana", "Ancona"},
    {"Siena", "Palermo"}, {"Ternana", "Pistoiese"},
    // round 12: 11 Nov 2001
    {"Bari", "Siena"}, {"Cagliari", "Ternana"}, {"Cosenza", "Genoa"}, {"Empoli", "Salernitana"},
    {"Napoli", "Crotone"}, {"Palermo", "Modena"}, {"Pistoiese", "Como"}, {"Reggina", "Messina"},
    {"Sampdoria", "Cittadella"}, {"Vicenza", "Ancona"},
    // round 13: 18 Nov 2001
    {"Ancona", "Cosenza"}, {"Cittadella", "Bari"}, {"Como", "Palermo"}, {"Crotone", "Sampdoria"},
    {"Genoa", "Vicenza"}, {"Messina", "Napoli"}, {"Modena", "Reggina"}, {"Salernitana", "Cagliari"},
    {"Siena", "Pistoiese"}, {"Ternana", "Empoli"},
    // round 14: 25 Nov 2001
    {"Bari", "Como"}, {"Cagliari", "Ancona"}, {"Cittadella", "Ternana"}, {"Crotone", "Cosenza"}, {"Empoli", "Siena"},
    {"Palermo", "Genoa"}, {"Pistoiese", "Messina"}, {"Reggina", "Napoli"}, {"Salernitana", "Vicenza"},
    {"Sampdoria", "Modena"},
    // round 15: 2 Dec 2001
    {"Ancona", "Pistoiese"}, {"Como", "Cagliari"}, {"Cosenza", "Bari"}, {"Genoa", "Crotone"},
    {"Messina", "Sampdoria"}, {"Modena", "Cittadella"}, {"Napoli", "Palermo"}, {"Siena", "Reggina"},
    {"Ternana", "Salernitana"}, {"Vicenza", "Empoli"},
    // round 16: 9 Dec 2001
    {"Bari", "Ancona"}, {"Cagliari", "Pistoiese"}, {"Cittadella", "Messina"}, {"Crotone", "Siena"},
    {"Empoli", "Como"}, {"Modena", "Genoa"}, {"Napoli", "Cosenza"}, {"Palermo", "Vicenza"},
    {"Reggina", "Salernitana"}, {"Sampdoria", "Ternana"},
    // round 17: 16 Dec 2001
    {"Ancona", "Modena"}, {"Como", "Sampdoria"}, {"Cosenza", "Cagliari"}, {"Genoa", "Empoli"}, {"Messina", "Bari"},
    {"Pistoiese", "Napoli"}, {"Salernitana", "Palermo"}, {"Siena", "Cittadella"}, {"Ternana", "Crotone"},
    {"Vicenza", "Reggina"},
    // round 18: 23 Dec 2001
    {"Bari", "Salernitana"}, {"Cagliari", "Genoa"}, {"Cittadella", "Como"}, {"Crotone", "Pistoiese"},
    {"Empoli", "Ancona"}, {"Modena", "Messina"}, {"Napoli", "Siena"}, {"Palermo", "Cosenza"}, {"Reggina", "Ternana"},
    {"Sampdoria", "Vicenza"},
    // round 19: 6 Jan 2002
    {"Ancona", "Palermo"}, {"Como", "Napoli"}, {"Cosenza", "Empoli"}, {"Genoa", "Reggina"}, {"Messina", "Crotone"},
    {"Pistoiese", "Cittadella"}, {"Salernitana", "Modena"}, {"Siena", "Sampdoria"}, {"Ternana", "Bari"},
    {"Vicenza", "Cagliari"},
    // round 20: 13 Jan 2002
    {"Reggina", "Ancona"}, {"Messina", "Cagliari"}, {"Crotone", "Como"}, {"Cittadella", "Cosenza"},
    {"Palermo", "Empoli"}, {"Napoli", "Genoa"}, {"Bari", "Modena"}, {"Sampdoria", "Salernitana"},
    {"Siena", "Ternana"}, {"Pistoiese", "Vicenza"},
    // round 21: 20 Jan 2002
    {"Empoli", "Bari"}, {"Salernitana", "Cittadella"}, {"Modena", "Crotone"}, {"Ternana", "Messina"},
    {"Ancona", "Napoli"}, {"Cagliari", "Palermo"}, {"Genoa", "Pistoiese"}, {"Como", "Reggina"},
    {"Cosenza", "Sampdoria"}, {"Vicenza", "Siena"},
    // round 22: 3 Feb 2002
    {"Siena", "Ancona"}, {"Bari", "Cagliari"}, {"Ternana", "Cosenza"}, {"Messina", "Empoli"}, {"Como", "Genoa"},
    {"Napoli", "Modena"}, {"Pistoiese", "Palermo"}, {"Sampdoria", "Reggina"}, {"Crotone", "Salernitana"},
    {"Cittadella", "Vicenza"},
    // round 23: 10 Feb 2002
    {"Palermo", "Bari"}, {"Reggina", "Cittadella"}, {"Salernitana", "Como"}, {"Cagliari", "Crotone"},
    {"Ancona", "Messina"}, {"Vicenza", "Napoli"}, {"Cosenza", "Pistoiese"}, {"Empoli", "Sampdoria"},
    {"Genoa", "Siena"}, {"Modena", "Ternana"},
    // round 24: 17 Feb 2002
    {"Crotone", "Ancona"}, {"Sampdoria", "Cagliari"}, {"Como", "Cosenza"}, {"Napoli", "Empoli"}, {"Messina", "Genoa"},
    {"Siena", "Modena"}, {"Cittadella", "Palermo"}, {"Bari", "Reggina"}, {"Pistoiese", "Salernitana"},
    {"Ternana", "Vicenza"},
    // round 25: 24 Feb 2002
    {"Crotone", "Bari"}, {"Empoli", "Cittadella"}, {"Ancona", "Como"}, {"Reggina", "Cosenza"}, {"Vicenza", "Messina"},
    {"Cagliari", "Napoli"}, {"Modena", "Pistoiese"}, {"Palermo", "Sampdoria"}, {"Salernitana", "Siena"},
    {"Genoa", "Ternana"},
    // round 26: 3 Mar 2002
    {"Genoa", "Ancona"}, {"Siena", "Cagliari"}, {"Cittadella", "Crotone"}, {"Pistoiese", "Empoli"},
    {"Como", "Modena"}, {"Palermo", "Reggina"}, {"Messina", "Salernitana"}, {"Bari", "Sampdoria"},
    {"Napoli", "Ternana"}, {"Cosenza", "Vicenza"},
    // round 27: 10 Mar 2002
    {"Sampdoria", "Ancona"}, {"Ternana", "Como"}, {"Modena", "Cosenza"}, {"Cagliari", "Empoli"},
    {"Cittadella", "Genoa"}, {"Siena", "Messina"}, {"Salernitana", "Napoli"}, {"Crotone", "Palermo"},
    {"Reggina", "Pistoiese"}, {"Bari", "Vicenza"},
    // round 28: 17 Mar 2002
    {"Genoa", "Bari"}, {"Napoli", "Cittadella"}, {"Vicenza", "Crotone"}, {"Palermo", "Messina"},
    {"Cagliari", "Modena"}, {"Empoli", "Reggina"}, {"Cosenza", "Salernitana"}, {"Pistoiese", "Sampdoria"},
    {"Como", "Siena"}, {"Ancona", "Ternana"},
    // round 29: 30 Mar 2002
    {"Cittadella", "Ancona"}, {"Reggina", "Cagliari"}, {"Messina", "Como"}, {"Siena", "Cosenza"},
    {"Crotone", "Empoli"}, {"Salernitana", "Genoa"}, {"Sampdoria", "Napoli"}, {"Ternana", "Palermo"},
    {"Bari", "Pistoiese"}, {"Modena", "Vicenza"},
    // round 30: 7 Apr 2002
    {"Napoli", "Bari"}, {"Cagliari", "Cittadella"}, {"Vicenza", "Como"}, {"Reggina", "Crotone"},
    {"Sampdoria", "Genoa"}, {"Cosenza", "Messina"}, {"Empoli", "Modena"}, {"Ancona", "Salernitana"},
    {"Palermo", "Siena"}, {"Pistoiese", "Ternana"},
    // round 31: 14 Apr 2002
    {"Siena", "Bari"}, {"Ternana", "Cagliari"}, {"Genoa", "Cosenza"}, {"Salernitana", "Empoli"},
    {"Crotone", "Napoli"}, {"Modena", "Palermo"}, {"Como", "Pistoiese"}, {"Messina", "Reggina"},
    {"Cittadella", "Sampdoria"}, {"Ancona", "Vicenza"},
    // round 32: 21 Apr 2002
    {"Cosenza", "Ancona"}, {"Bari", "Cittadella"}, {"Palermo", "Como"}, {"Sampdoria", "Crotone"},
    {"Vicenza", "Genoa"}, {"Napoli", "Messina"}, {"Reggina", "Modena"}, {"Cagliari", "Salernitana"},
    {"Pistoiese", "Siena"}, {"Empoli", "Ternana"},
    // round 33: 28 Apr 2002
    {"Como", "Bari"}, {"Ancona", "Cagliari"}, {"Ternana", "Cittadella"}, {"Cosenza", "Crotone"}, {"Siena", "Empoli"},
    {"Genoa", "Palermo"}, {"Messina", "Pistoiese"}, {"Napoli", "Reggina"}, {"Vicenza", "Salernitana"},
    {"Modena", "Sampdoria"},
    // round 34: 5 May 2002
    {"Pistoiese", "Ancona"}, {"Cagliari", "Como"}, {"Bari", "Cosenza"}, {"Crotone", "Genoa"},
    {"Sampdoria", "Messina"}, {"Cittadella", "Modena"}, {"Palermo", "Napoli"}, {"Reggina", "Siena"},
    {"Salernitana", "Ternana"}, {"Empoli", "Vicenza"},
    // round 35: 12 May 2002
    {"Ancona", "Bari"}, {"Pistoiese", "Cagliari"}, {"Messina", "Cittadella"}, {"Siena", "Crotone"},
    {"Como", "Empoli"}, {"Genoa", "Modena"}, {"Cosenza", "Napoli"}, {"Vicenza", "Palermo"},
    {"Salernitana", "Reggina"}, {"Ternana", "Sampdoria"},
    // round 36: 19 May 2002
    {"Modena", "Ancona"}, {"Sampdoria", "Como"}, {"Cagliari", "Cosenza"}, {"Empoli", "Genoa"}, {"Bari", "Messina"},
    {"Napoli", "Pistoiese"}, {"Palermo", "Salernitana"}, {"Cittadella", "Siena"}, {"Crotone", "Ternana"},
    {"Reggina", "Vicenza"},
    // round 37: 26 May 2002
    {"Salernitana", "Bari"}, {"Genoa", "Cagliari"}, {"Como", "Cittadella"}, {"Pistoiese", "Crotone"},
    {"Ancona", "Empoli"}, {"Messina", "Modena"}, {"Siena", "Napoli"}, {"Cosenza", "Palermo"}, {"Ternana", "Reggina"},
    {"Vicenza", "Sampdoria"},
    // round 38: 2 Jun 2002
    {"Palermo", "Ancona"}, {"Napoli", "Como"}, {"Empoli", "Cosenza"}, {"Reggina", "Genoa"}, {"Crotone", "Messina"},
    {"Cittadella", "Pistoiese"}, {"Modena", "Salernitana"}, {"Sampdoria", "Siena"}, {"Bari", "Ternana"},
    {"Cagliari", "Vicenza"},
};

// The tie-break play-off round (calendar stage 0), sized by the tie count; Serie A's a week earlier than B's.
constexpr KnockoutRound serie_a_tie_round[] = {
    {{13, 4, true, 0}, {19, 4, true, 6}, 1, 0, {0xa0, 0, 0, 0x200, 3, 5, 0, 0, 0, 0, 0, 2, 3, {0, 0, 0}, true}},
};
constexpr KnockoutRound serie_b_tie_round[] = {
    {{15, 4, true, 0}, {21, 4, true, 6}, 1, 0, {0xa0, 0, 0, 0x200, 3, 5, 0, 0, 0, 0, 0, 2, 3, {0, 0, 0}, true}},
};
constexpr PlayoffStage serie_a_tie_stage[] = {{StagePurpose::tie_break, 0, serie_a_tie_round, {}, 0, 1, 0x14}};
constexpr PlayoffStage serie_b_tie_stage[] = {{StagePurpose::tie_break, 0, serie_b_tie_round, {}, 0, 1, 0x14}};
// The zones (the modules' TOC data -0x44e8/-0x44e4 and -0x44dc/-0x44d8): Serie A the champion's place alone (the
// European places and the four relegation places are refilled each time); Serie B the champion, the two other promoted
// places and the four relegated.
constexpr std::uint8_t serie_a_zones[] = {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
constexpr std::uint8_t serie_b_zones[] = {1, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 3};
constexpr TieBreaks serie_a_ties{serie_a_zones, true, 17, true, true, true};
constexpr TieBreaks serie_b_ties{serie_b_zones, false, 17, false, false, false};
// configure: two legs, 3 and 1 points, goal difference, goals scored, then code 4 (head-to-head: competition_overrides.hpp); Serie A four down, Serie B four up
// and four down; seven named substitutes, three used.
constexpr TableRules serie_a_table{2, 1, 3, 1, 2, {tie_break::goal_difference, tie_break::goals_scored, tie_break::position, 0},
                                   4, 0, 0, 0, 4, 7, 3, 0x40, 2, 1};
constexpr TableRules serie_b_table{2, 1, 3, 1, 2, {tie_break::goal_difference, tie_break::goals_scored, tie_break::position, 0},
                                   4, 4, 0, 0, 4, 7, 3, 0x40, 2, 1};

// The Italian pyramid Serie A drives. Levels: 0 A, 1 B, 2 C1A, 3 C1B, 4 C2A, 5 C2B, 6 C2C, 7 the amateur level below
// (TOC cell -0x6774, never played). Serie C2 is the optional level: present when C2A has an object.
constexpr std::uint8_t top_levels[] = {0, 1, 2, 3}, c1_levels[] = {2, 3}, c2_levels[] = {4, 5, 6}, lower_levels[] = {1, 2, 3};
constexpr Exchange top_exchanges[] = {{0, 1, 1, 4, 4}, {1, 2, 1, 0xffffffffu, 0xffffffffu}, {1, 3, 1, 0xffffffffu, 0xffffffffu}};
constexpr Exchange c2_exchanges[] = {
    {2, 4, 1, 0xffffffffu, 0xffffffffu}, {3, 4, 0, 0xffffffffu, 0xffffffffu}, {2, 5, 1, 0xffffffffu, 0xffffffffu},
    {3, 5, 0, 0xffffffffu, 0xffffffffu}, {2, 6, 1, 0xffffffffu, 0xffffffffu}, {3, 6, 0, 0xffffffffu, 0xffffffffu},
};
constexpr Pyramid italian_pyramid{
    4, top_levels, c2_levels, top_exchanges, c2_exchanges,
    // Without C2: six clubs of the C2 divisions up to C1A, C1's relegated down to C2A. With C2: nine Italian clubs of
    // the amateur level up to C2A, C2's relegated down to it.
    {{4, 5, 6}, 3, false, 2, 6, {2, 3, 0}, 2, 4},
    {{7, 0, 0}, 1, true, 4, 9, {4, 5, 6}, 3, 7},
    // C1 into C1B and C1A (with news), C2 into C2C, C2B and C2A, eighteen each by the regional order.
    {{3, 2, 0}, 2, 18, true},
    {{6, 5, 4}, 3, 18, false},
    c1_levels, c2_levels, {1, 3, 0xfffffffdu, 1},
    lower_levels, c2_levels,
};
constexpr std::int32_t italian_level_cells[] = {-0x7488, -0x675c, -0x6760, -0x6764, -0x6768, -0x676c, -0x6770, -0x6774};
// rank_pass_1's and rank_pass_2's registers (their prologues and loops).
constexpr HeldRegister cell(std::int32_t slot) { return {Held::cell, Held::cell, Held::cell, slot}; }
constexpr HeldRegister all(Held held) { return {held, held, held}; }
constexpr PassRegisters rank_pass_1_registers{0xa0, {{
    {Held::cell, Held::index, Held::promoted, -0x7ba8}, cell(-0x44e0), all(Held::object), all(Held::lowest_1),
    all(Held::lowest_0), {Held::found, Held::cursor, Held::rows}, all(Held::list), cell(-0x7bbc),
    {Held::cell, Held::cell, Held::row, -0x6760}, cell(-0x6770), cell(-0x676c), cell(-0x6768), cell(-0x7b50),
}}};
constexpr PassRegisters rank_pass_2_registers{0xa0, {{
    all(Held::object), all(Held::lowest_2), all(Held::lowest_1), all(Held::lowest_0),
    {Held::found, Held::cursor, Held::rows}, all(Held::list), {Held::cell, Held::index, Held::row, -0x7a14},
    cell(-0x6774), cell(-0x7bbc), cell(-0x6768), cell(-0x7b50), cell(-0x7ba8), cell(-0x44e0),
}}};
// news_report's and sort_pass's frames, buffers and r26-r31.
constexpr RegroupRegisters news_report_registers{
    0x1d0, 26, 0x11c, 0x38,
    {GroupHeld::record, GroupHeld::index, GroupHeld::cursor, GroupHeld::group_0, GroupHeld::group_1, GroupHeld::cell},
    -0x7bf0,
    {RegroupRegisters::Left::records, RegroupRegisters::Left::club_count, RegroupRegisters::Left::found,
     RegroupRegisters::Left::index}};
constexpr RegroupRegisters sort_pass_registers{
    0x120, 28, 0x38, 0,
    {GroupHeld::caller, GroupHeld::caller, GroupHeld::group_0, GroupHeld::group_1, GroupHeld::group_2, GroupHeld::found},
    0,
    {RegroupRegisters::Left::records, RegroupRegisters::Left::club_count, RegroupRegisters::Left::index,
     RegroupRegisters::Left::club}};
constexpr PyramidBinding italian_levels{italian_level_cells, -0x7a14, -0x6130, rank_pass_1_registers, rank_pass_2_registers,
                                        news_report_registers, sort_pass_registers};

#include "league_engine_italy_sites.inc"

// The pools' texts: every Serie C pool starts with its 15-character file name, Serie A's and B's with 13.
constexpr PoolText pool_text(std::uint16_t preset_count) { return {0, 0x10, 0x1d, 0x23, 0x54, preset_count}; }
constexpr PoolText pool_text_ab(std::uint16_t preset_count) { return {0, 0xe, 0x1b, 0, 0, preset_count}; }
// The champion's cup (the cell of its competition id).
constexpr std::int32_t champion_cup = -0x6ad4;
// r4-r9 after the Serie C playoff stages' calendars (the original's register allocation of the format stores).
constexpr StageRegisters serie_c_stage_registers[] = {{0x802, 2, 5, 0x800, 0, 1}, {0x800, 2, 4, 5, 0x200, 0}};
constexpr StageRegisters tie_stage_registers[] = {{3, twice_ties, 0x200, 0, natural, natural}};

// Serie A's and B's tie result: r13-r31 by path at its final virtual calls (the original's register allocation).
using K = Binding::KeptRegister;
using Kt = Binding::Kept;
constexpr Binding::EventPaths serie_a_event_kept{
    {{K{Kt::half, 0x1c}, K{Kt::minus_1}, K{Kt::index}, K{Kt::index_less_1}, K{Kt::offset}, K{Kt::half, 0x1a}, K{Kt::row},
      K{Kt::byte, 0x43}, K{Kt::byte, 0x42}, K{Kt::byte, 0x41}, K{Kt::byte, 0x40}, K{Kt::half, 0x3c}, K{Kt::half, 0x3a},
      K{Kt::half, 0x38}, K{Kt::byte, 0x37}, K{Kt::byte, 0x36}, K{Kt::byte, 0x35}, K{}, K{}}},
    {{K{}, K{}, K{Kt::index}}},
    {{K{}, K{}, K{Kt::count}}},
};
constexpr Binding::EventPaths serie_b_event_kept{
    {{K{Kt::half, 0x1c}, K{Kt::minus_1}, K{Kt::index_less_1}, K{Kt::offset}, K{Kt::half, 0x1a}, K{Kt::row}, K{Kt::byte, 0x43},
      K{Kt::byte, 0x42}, K{Kt::byte, 0x41}, K{Kt::byte, 0x40}, K{Kt::half, 0x3c}, K{Kt::half, 0x3a}, K{Kt::half, 0x38},
      K{Kt::byte, 0x37}, K{Kt::byte, 0x36}, K{Kt::byte, 0x35}, K{Kt::byte, 0x34}, K{Kt::word, 0x30}, K{}}},
    {},
    {},
};
using Lp = Binding::Loop;
// Role order: construct, destroy, new_season, advance_stage, create_playoff_stages, stage_calendar, club_event,
// describe_fixture, result_points, configure, prepare_moves, collect_clubs, preset_fixtures, daily_update,
// load_extra, save_extra, link_divisions, rank_pass_1, rank_pass_2, news_report, sort_pass, sort_clubs.
constexpr Binding a_binding{
    {0x105413d0, 0x10541720, 0x10542d70, 0x105431e0, 0x105432a0, 0x105417c0, 0x10543780, 0, 0, 0x10542c80, 0,
     0x10542b00, 0x10544bf0, 0x10544710, 0x10544b80, 0x10544bc0, 0x10544120, 0x10543c10, 0x10543e70, 0x10544430,
     0x105445a0, 0x10544a90},
    -0x5fec, -0x44e0, -0x7488, {0}, {-0x675c}, 0, true, 0, false, pool_text_ab(0xa7), a_names, serie_a_sites, tie_stage_registers, false,
    -0x44e8, -0x44e4, -0x7a48, {0x60, 28, 0x3c, 0x38, 0, 0, 0}, {0x100, 26, 0x88, 0x58, 0x9c, 0x5c, 0x5a}, {3, 2, 1, 0, 5},
    {30, 14, 31, 13},
    {{{Binding::Left::count_offset, Binding::Left::count_offset, Binding::Left::count_offset},
      {Binding::Left::count, Binding::Left::count, Binding::Left::count},
      {Binding::Left::one, Binding::Left::one, Binding::Left::one},
      {Binding::Left::row_byte, Binding::Left::row_offset, Binding::Left::count, 0x27},
      {Binding::Left::row_half, Binding::Left::natural, Binding::Left::natural, 0x28},
      {Binding::Left::row_half, Binding::Left::natural, Binding::Left::natural, 0x2a},
      {Binding::Left::row_half, Binding::Left::natural, Binding::Left::natural, 0x2c}}},
    ConstructRegisters::one_zero, &italian_levels, &serie_a_event_kept,
    {Lp::zones, Lp::offset, Lp::offset, Lp::standings, Lp::index, Lp::equal_or_uefa, Lp::index},
    {Lp::zero, Lp::index, Lp::points_before, Lp::standings, Lp::row_before, Lp::offset_before, Lp::refill}, true};
constexpr Binding b_binding{
    {0x10548240, 0x10548590, 0x10549e30, 0x1054a0c0, 0x1054a180, 0x10548630, 0x1054a470, 0, 0, 0x10549d40, 0,
     0x10549be0, 0x1054abd0, 0x1054a8f0, 0x1054ab60, 0x1054aba0, 0, 0, 0, 0, 0, 0x1054aa70},
    -0x5fe8, -0x44d4, -0x675c, {-0x7488}, {-0x6760}, 0, true, 0, false, pool_text_ab(0xbf), b_names, serie_b_sites, tie_stage_registers, false,
    -0x44dc, -0x44d8, 0, {0x70, 26, 0x38, 0, 0, 0, 0}, {0x100, 26, 0x84, 0, 0x98, 0x5a, 0x58}, {4, 3, 2, 1, 0},
    {31, 0, 0, 0},
    {{{Binding::Left::count_offset, Binding::Left::count_offset, Binding::Left::count_offset},
      {Binding::Left::event, Binding::Left::event, Binding::Left::event},
      {Binding::Left::count, Binding::Left::count, Binding::Left::count},
      {Binding::Left::one, Binding::Left::one, Binding::Left::one},
      {Binding::Left::row_byte, Binding::Left::row_offset, Binding::Left::fixture, 0x26},
      {Binding::Left::row_byte, Binding::Left::row_offset, Binding::Left::row_offset, 0x27},
      {Binding::Left::row_half, Binding::Left::standings, Binding::Left::standings, 0x28}}},
    ConstructRegisters::zero, nullptr, &serie_b_event_kept,
    {Lp::points_before, Lp::standings_or_zones, Lp::index, Lp::natural, Lp::natural, Lp::natural, Lp::natural}, {}, false};
constexpr Binding c1a_binding{
    {0x1054eeb0, 0x1054f1f0, 0x10550340, 0x105505e0, 0x105506a0, 0x1054f2f0, 0x10550a40, 0x10550c70, 0x10550dd0,
     0x10550260, 0x10550f00, 0x10550110, 0x10550fd0},
    -0x5fe4, -0x44d0, -0x6760, {-0x675c}, {-0x6764}, champion_cup, true, -0x36e0, false, pool_text(0x10d), c1a_names,
    serie_c1a_sites, serie_c_stage_registers, true};
// C1B links on to C2A only when the nation has its fourth level (bit 4 of the nation's byte +0x120).
constexpr Binding c1b_binding{
    {0x105545f0, 0x10554930, 0x10555aa0, 0x10555d40, 0x10555e00, 0x10554a30, 0x105561a0, 0x105563d0, 0x10556530,
     0x105559a0, 0x10556660, 0x10555850, 0x10556730},
    -0x5fe0, -0x44cc, -0x6764, {-0x6760}, {-0x6768, 4}, champion_cup, false, -0x36dc, true, pool_text(0x124), c1b_names,
    serie_c1b_sites, serie_c_stage_registers, true};
constexpr Binding c2a_binding{
    {0x10559d50, 0x1055a090, 0x1055b1e0, 0x1055b480, 0x1055b540, 0x1055a190, 0x1055b8a0, 0x1055bad0, 0x1055bc30,
     0x1055b100, 0, 0x1055afb0, 0x1055bd60},
    -0x5fdc, -0x44c8, -0x6768, {-0x6764}, {-0x676c}, 0, true, -0x36d8, false, pool_text(0x132), c2a_names,
    serie_c2a_sites, serie_c_stage_registers, true};
constexpr Binding c2b_binding{
    {0x1055f380, 0x1055f6c0, 0x10560810, 0x10560ab0, 0x10560b70, 0x1055f7c0, 0x10560ed0, 0x10561100, 0x10561260,
     0x10560730, 0, 0x105605e0, 0x10561390},
    -0x5fd8, -0x44c4, -0x676c, {-0x6768}, {-0x6770}, 0, true, -0x36d4, false, pool_text(0x121), c2b_names,
    serie_c2b_sites, serie_c_stage_registers, true};
// C2C is the last division: no next link.
constexpr Binding c2c_binding{
    {0x105649b0, 0x10564cf0, 0x10565e40, 0x105660e0, 0x105661a0, 0x10564df0, 0x10566500, 0x10566730, 0x10566890,
     0x10565d60, 0, 0x10565c10, 0x105669c0},
    -0x5fd4, -0x44c0, -0x6770, {-0x676c}, {0}, 0, true, -0x36d0, false, pool_text(0x127), c2c_names,
    serie_c2c_sites, serie_c_stage_registers, true};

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
static_assert(names_pooled(a_pairings, a_names));
static_assert(names_pooled(b_pairings, b_names));
static_assert(names_pooled(c1a_pairings, c1a_names));
static_assert(names_pooled(c1b_pairings, c1b_names));
static_assert(names_pooled(c2a_pairings, c2a_names));
static_assert(names_pooled(c2b_pairings, c2b_names));
static_assert(names_pooled(c2c_pairings, c2c_names));
static_assert(std::size(a_pairings) == 34 * 9 && std::size(b_pairings) == 38 * 10 && std::size(c1a_pairings) == 34 * 9 && std::size(c1b_pairings) == 34 * 9 &&
              std::size(c2a_pairings) == 34 * 9 && std::size(c2b_pairings) == 34 * 9 &&
              std::size(c2c_pairings) == 34 * 9);
}

// Serie A: the season driver, its tie-break play-offs refilled from the European places; prizes 250,000 (news from
// 5,000,000). Serie B: tie-break play-offs on its fixed zones; prizes 70,000.
constexpr Rules serie_a_rules{18, serie_a_table, 0, serie_a_calendar, serie_a_tie_stage, {a_dates, a_pairings},
                              ChampionCup::none, MovePlaces::table, serie_c_marks, PlayoffFormat::tie_breaks,
                              &serie_a_ties, 250000, 5000000, &italian_pyramid};
constexpr Rules serie_b_rules{20, serie_b_table, 0, serie_b_calendar, serie_b_tie_stage, {b_dates, b_pairings},
                              ChampionCup::none, MovePlaces::table, serie_c_marks, PlayoffFormat::tie_breaks,
                              &serie_b_ties, 70000, 0, nullptr};
constexpr Rules serie_c1a_rules = serie_c({c1a_dates, c1a_pairings}, ChampionCup::enters, MovePlaces::promotion_playoff);
constexpr Rules serie_c1b_rules = serie_c({c1b_dates, c1b_pairings}, ChampionCup::enters, MovePlaces::promotion_playoff);
constexpr Rules serie_c2a_rules = serie_c({c2a_dates, c2a_pairings}, ChampionCup::none, MovePlaces::table);
constexpr Rules serie_c2b_rules = serie_c({c2b_dates, c2b_pairings}, ChampionCup::none, MovePlaces::table);
constexpr Rules serie_c2c_rules = serie_c({c2c_dates, c2c_pairings}, ChampionCup::none, MovePlaces::table);

static_assert(valid(serie_a_rules) && valid(serie_b_rules) && valid(serie_c1a_rules) && valid(serie_c1b_rules) && valid(serie_c2a_rules) && valid(serie_c2b_rules) &&
              valid(serie_c2c_rules));

constexpr Profile serie_a{a_binding, RuleCompetition::italian_serie_a, &serie_a_rules,
                          [](const CompetitionRules& rules) { return rules.italy.serie_a; }};
constexpr Profile serie_b{b_binding, RuleCompetition::italian_serie_b, &serie_b_rules,
                          [](const CompetitionRules& rules) { return rules.italy.serie_b; }};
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
