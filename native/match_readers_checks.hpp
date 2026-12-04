#pragma once
// cm-match-readers-checks: what its case files share. The family's case registry and its outcome counters live in
// match_readers_checks.cpp (MATCH_OFFICIAL.CPP's cases, the Family and main); match_readers_checks_stats.cpp (MATCH_STATS.CPP's) registers its
// block here.
#include "competition_engine_checks.hpp"

namespace cm::aot::match_readers_checks {
namespace ce = cm::aot::competition_engine_checks;
// The family's case lists (a block is a function of the State appending Cases).
ce::CaseRegistry& registry();
// Outcome classes the cases reach, counted in memory the forked runs share (both sides count: a class is reached when its count is above 0).
// MATCH_OFFICIAL's use 0..299, MATCH_STATS' 300..511, WEATHER's 512..1023.
void count_outcome(unsigned index);
unsigned outcome_count(unsigned index);
// MATCH_OFFICIAL's discipline routines' outcome tables (match_readers_checks_discipline.cpp).
void print_discipline_outcomes();
// MATCH_STATS.CPP's outcome table, printed after the run (the record's and the store lifecycle's).
void print_stats_outcomes();
void print_index_outcomes();
// WEATHER.CPP's outcome table, printed after the run.
void print_weather_outcomes();
// WEATHER.CPP's set-up, texts and news outcome table (match_readers_checks_weather_setup.cpp).
void print_weather_setup_outcomes();
}
