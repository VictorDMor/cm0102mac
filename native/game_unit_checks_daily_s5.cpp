// Cases of 0x1011c330's section `s5` (game_unit_daily_s5.cpp): whole walks in which the callees that decide the section's paths are
// answered (both sides), the person, player, club and a scratch contract hold chosen bytes, the statistics' thresholds are moved and the
// pool's samples set, so that the people the walk brings to the section take every branch (the combinations are drawn from a fixed
// generator: the same cases every run). Run them with CM_GAME_UNIT_BLOCK="daily s5" while writing, then with every block.
#include "game_unit_checks_daily.hpp"
#include <bit>
#include <algorithm>
#include <random>

using namespace cm::aot::game_unit_checks;
using namespace cm::aot::game_unit_checks::daily_cases;

namespace {
std::vector<Write> double_at(std::uint32_t table, std::uint32_t offset, double value) {
    const auto bits = std::bit_cast<std::uint64_t>(value);
    return {w32(table + offset, std::uint32_t(bits >> 32)), w32(table + offset + 4, std::uint32_t(bits))};
}
Write single_at(std::uint32_t table, std::uint32_t offset, float value) { return w32(table + offset, std::bit_cast<std::uint32_t>(value)); }

// The scratch rows the answers point at: the record 0x1018c340 and 0x10103510 answer.
constexpr std::uint32_t fake_injury = scratch_base + 0x21000;
// The doubles and singles the section compares with, by offset.
constexpr std::uint32_t double_offsets[] = {0x18, 0x90, 0x98, 0xc0, 0xb8, 0xd0, 0xd8, 0xe0, 0xe8, 0xf0, 0xf8, 0x100, 0x108, 0x110, 0x118, 0x120,
                                            0x128, 0x130, 0x138, 0x140, 0x148, 0x150, 0x158, 0x160, 0x168, 0x170, 0x178, 0x180, 0x188, 0x70, 0xa0};
constexpr std::uint32_t single_offsets[] = {0x10, 0x18, 0x20, 0x24, 0x28, 0x2c, 0x30, 0x34, 0x38, 0x3c, 0x40, 0x44, 0x48, 0x4c, 0x50, 0x54};
}

// A directed case of the event tree (0x10127e38..0x10128fbc): the callees that read the statistics are answered, so that the five ratings of the
// person are the one single `rating` (the table of singles' 0x10, which the original loads into f1 before each call), the fitness is `fitness`/5, the
// club's rate `rate`, the club's bonus follows `level`; the thresholds the tree compares them with are the game's, but for the doubles and singles
// listed. Every other person and club field the tree reads is the same for the whole window; the samples are all `sample`. The rows were found with
// a model of the tree (a search for a set of parameters per branch and per equal comparison), then each branch was confirmed on the section itself.
namespace {
struct Row {
    double rating;
    int fitness;
    double rate;
    int level, job, squad, dates, bearing, row_a, row_c, player_rating, reputation, drive, trusting, sample;
    std::vector<std::pair<std::uint32_t, double>> doubles, singles;
    std::vector<int> pattern = {};  // the pool's samples, repeated (instead of the one `sample`)
    bool equal = false;  // the double 0x100 is set so that fitness + bonus equals rate - 0x100 exactly (the first gate of the tree)
};
const std::vector<Row> rows = {
    {15.0, 49, 7.0, 0, 0x5, 0, 256, 5, 5, 0x0, 100, 1000, 20, 1, 20, {{0x18, 5.0}, {0x90, 3.0}, {0xe0, 100.0}, {0xe8, 2.5}, {0x108, 0.15}, {0x128, 20.0}, {0x130, 11.0}, {0x138, 16.0}, {0x140, 2.75}, {0x148, 8.0}}, {{0x18, 8.0}}},
    {10.0, 8, 8.0, -3, 0xb, 0, 256, -5, 100, 0x10, 1, -100, 20, 1, 15, {{0x18, 0.0}, {0xd0, -5.0}, {0xf8, 0.6000000000000001}, {0x108, 0.0}, {0x120, 12.0}, {0x138, 2.4000000000000004}, {0x140, 6.0}}, {{0x24, -5.0}, {0x28, 100.0}, {0x2c, 30.0}}},
    {10.0, 59, 12.0, 20, 0xb, 1, 256, 5, 5, 0x20, 1, -100, 1, 0, 60, {{0xd0, 10.0}, {0xe0, 30.0}, {0xf8, -0.1}, {0x100, -5.0}, {0x108, 0.15}, {0x110, 0.05}, {0x130, 1.6500000000000001}, {0x138, 0.0}, {0x140, 0.275}}, {{0x20, 2.0}}},
    {6.0, 50, 10.0, -100, 0xb, 1, 0, 0, 5, 0x10, 100, -32768, 1, 0, 15, {{0xd0, 3.5}, {0xd8, -0.7}, {0x108, -0.3}, {0x110, -5.0}, {0x128, -1.2000000000000002}, {0x130, 11.0}, {0x140, -0.55}, {0x148, 1.2000000000000002}}, {{0x18, 3.0}, {0x24, -1.0}}},
    {20.0, 51, 5.0, -100, 0xb, 0, 0, 5, 100, 0x20, 1, -32768, 5, 1, 20, {{0xe8, 6.0}, {0x100, -5.0}, {0x118, 6.0}}, {}},
    {10.0, 59, 10.0, -100, 0xb, 1, 256, 0, 0, 0x20, 1, -100, 20, 0, 62, {{0x130, 2.2}}, {{0x18, 10.0}}},
    {5.0, -10, 3.0, 0, 0xb, 0, 0, 5, 0, 0xf0, 1, 1, 1, 1, 48, {{0x90, 20.0}, {0xd8, 0.0}, {0xe8, 1.5}, {0xf8, -0.0}, {0x100, -5.0}, {0x118, 0.0}}, {{0x2c, 10.0}}},
    {6.0, -20, 6.0, -100, 0xb, 1, 0, 0, 5, 0x10, 100, 0, 1, 1, 46, {{0xd8, 10.0}, {0x130, -1.1}, {0x138, 20.0}}, {{0x2c, 75.0}}},
    {6.0, -2, 12.0, -20, 0xb, 1, 256, -5, 5, 0x0, 30000, 30000, 10, 1, 50, {{0x18, 0.5}, {0x108, 3.0}, {0x128, 8.0}}, {{0x24, 3.0}, {0x2c, 75.0}}},
    {7.0, 35, 12.0, 1, 0xb, 0, 256, -5, 10, 0xf0, 30000, 2, 1, 0, 34, {{0x100, -5.0}, {0x108, 3.0}, {0x110, -5.0}, {0x120, 18.0}, {0x148, -0.8}}, {{0x18, 2.0}, {0x24, -1.0}}},
    {6.0, -2, 6.7, -20, 0xb, 0, 256, 0, 100, 0x20, 100, 30000, 10, 1, 60, {}, {}},
    {12.0, 34, 6.0, 0, 0x5, 0, 256, 0, 100, 0x10, 30000, -32768, 1, 0, 50, {{0xd0, 0.0}, {0xd8, 7.0}, {0x128, 6.0}}, {{0x18, -1.0}, {0x20, 2.0}}},
    {3.0, 13, 3.0, -100, 0xb, 0, 0, 5, 100, 0x20, 30000, 2, 20, 0, 59, {{0x18, -3.0}, {0xd0, -21.0}, {0xf8, -2.0}, {0x100, 0.0}, {0x120, 9.0}}, {{0x18, 0.5}, {0x24, -0.0}}},
    {15.0, 40, 5.0, -1, 0x5, 0, 181, -5, 10, 0x20, 100, 1000, 10, 1, 43, {{0x18, 0.0}, {0x90, 0.4}, {0xe0, 3.0}, {0x130, 5.5}, {0x138, 16.0}, {0x140, 0.0}, {0x148, 10.0}}, {}},
    {6.0, 15, 8.0, -20, 0xb, 1, 0, -5, 10, 0x0, 30000, 30000, 20, 1, 1, {{0xd0, 3.0}, {0xe8, 0.0}, {0x110, -5.0}, {0x128, -1.2000000000000002}, {0x138, 0.8}}, {{0x24, 0.6000000000000001}}},
    {6.5, 38, 5.0, -20, 0x5, 0, 181, 0, 100, 0x0, 30000, 1000, 20, 0, 36, {}, {}},
    {30.0, 38, 5.0, -1, 0x5, 0, 181, 0, 100, 0x0, 30000, 1000, 5, 0, 40, {}, {}},
    {30.0, 38, 5.0, -1, 0x5, 0, 181, 0, 100, 0x0, 5000, 1000, 20, 1, 40, {}, {}},
    {7.0, 42, 12.0, -100, 0xb, 0, 0, 5, 100, 0x20, 5000, 1000, 1, 0, 46, {}, {}},
    {8.0, 46, 6.7, -3, 0x5, 1, 256, -5, 10, 0x20, 5000, 1, 1, 1, 24, {}, {}},
    {12.0, 51, 12.0, -100, 0xb, 0, 0, -5, 0, 0xf0, 1, -32768, 5, 1, 61, {{0xe8, 6.0}, {0x100, -5.0}, {0x118, 6.0}}, {}},
    {12.0, 51, 12.0, -100, 0xb, 1, 0, 5, 100, 0x10, 100, 0, 5, 1, 61, {{0xe8, 6.0}, {0x100, -5.0}, {0x118, 6.0}}, {}},
    {12.0, 23, 4.0, -20, 0x5, 1, 0, 0, 10, 0x20, 1, -32768, 1, 0, 1, {{0x128, 0.2}, {0x138, 8.0}, {0x140, 10.0}}, {}},
    {7.0, 20, 10.0, -100, 0xb, 0, 181, 0, 0, 0x0, 30000, 1, 5, 1, 10, {{0x18, 8.0}, {0xd8, 0.0}, {0x108, 3.0}, {0x128, 6.0}, {0x148, 0.0}}, {{0x24, -0.0}}},
    {6.0, 35, 7.0, -3, 0xb, 1, 0, 0, 5, 0xf0, 30000, 30000, 1, 0, 40, {{0xd0, 0.0}, {0xf8, -0.1}, {0x100, -1.0499999999999998}, {0x108, 0.0}, {0x110, 6.0}, {0x130, 0.55}}, {}},
    {15.0, 38, 3.0, 0, 0x5, 0, 181, 5, 10, 0x0, 30000, -32768, 10, 0, 42, {{0x18, 20.0}, {0xd8, -0.7}, {0xe8, 1.5}, {0x100, -1.0499999999999998}, {0x108, 3.0}, {0x120, -6.0}, {0x128, 0.2}, {0x138, 20.0}, {0x148, 20.0}}, {{0x28, 20.0}, {0x2c, 40.0}}},
    // Equal comparisons and single-against-double results, with the dyadic values the equalities need (constant samples):
    {2.0, 40, 5.0, 0, 5, 0, 0, 0, 10, 0x20, 100, 50, 5, 0, 0, {{0x18, 3.0}, {0xd0, 1.0}, {0x140, 0.66666667}}, {}},
    {12.0, 40, 5.0, 100, 5, 0, 0, 0, 10, 0x20, 100, 50, 5, 0, 0, {{0x138, 100.0}, {0x140, 100.0}, {0x148, 7.1000002}}, {{0x20, 0.1}, {0x28, 100.0}}},
    {10.0, 30, 5.0, 0, 5, 0, 0, 0, 10, 0x20, 100, 50, 5, 0, 0, {{0x100, 1.0}}, {}},
    {10.0, 40, 4.0, 0, 5, 0, 0, 0, 10, 0x20, 100, 50, 5, 0, 0, {}, {}},
    {10.0, 30, 8.0, -100, 0xb, 0, 0, 0, 10, 0x20, 100, 50, 5, 0, 0, {{0x100, 2.5}}, {{0x24, -0.5}, {0x28, 20.0}, {0x2c, 100.0}}},
    {10.0, 30, 8.0, -100, 0xb, 0, 0, 0, 10, 0x20, 100, 50, 5, 0, 0, {}, {{0x24, -0.5}, {0x28, 20.0}, {0x2c, 20.0}}},
    {10.0, 30, 8.0, 0, 0xb, 0, 0, 0, 10, 0x20, 100, 50, 5, 0, 0, {}, {{0x28, 20.0}, {0x2c, 100.0}}},
    {10.0, 30, 8.0, -100, 0xb, 0, 180, 0, 5, 0x20, 100, 50, 5, 0, 1, {{0x120, 20.0}}, {{0x24, -0.5}, {0x28, 20.0}, {0x2c, 100.0}}},
    // The edges the mutants of the dates (`n < 180 - bearing`), of the large arm's leftovers and of the first rating test need (rows 24 and 25 reworked):
    {7.0, 20, 10.0, -100, 0xb, 0, 180, 0, 0, 0x0, 30000, 1, 5, 1, 11, {{0x18, 8.0}, {0xd8, 0.0}, {0x108, 3.0}, {0x128, 6.0}, {0x148, 0.0}}, {{0x24, -0.0}}},
    {7.0, 20, 10.0, -100, 0xb, 0, 175, 5, 0, 0x0, 30000, 1, 5, 1, 11, {{0x18, 8.0}, {0xd8, 0.0}, {0x108, 3.0}, {0x128, 6.0}, {0x148, 0.0}}, {{0x24, -0.0}}},
    {15.0, 38, 3.0, 0, 0x5, 0, 181, 5, 10, 0x0, 30000, -32768, 10, 0, 0, {{0x18, 20.0}, {0xd8, -0.7}, {0xe8, 1.5}, {0x100, -1.0499999999999998}, {0x108, 3.0}, {0x120, -6.0}, {0x128, 0.2}, {0x138, 20.0}, {0x148, 20.0}}, {{0x28, 20.0}, {0x2c, 40.0}}, {1, 0, 3, 0, 9, 0, 0, 0, 0}},
    {15.0, 38, 3.0, 0, 0x5, 0, 181, 5, 10, 0x0, 30000, -32768, 10, 0, 0, {{0x18, 20.0}, {0xd8, -0.7}, {0xe8, 1.5}, {0x100, -1.0499999999999998}, {0x108, 3.0}, {0x120, -6.0}, {0x128, 0.2}, {0x138, 20.0}, {0x148, 20.0}}, {{0x28, 20.0}, {0x2c, 40.0}}, {3, 0, 9, 0, 0, 0, 0, 1, 0}},
    {15.0, 38, 3.0, 0, 0x5, 0, 181, 5, 10, 0x0, 30000, -32768, 10, 0, 0, {{0x18, 20.0}, {0xd8, -0.7}, {0xe8, 1.5}, {0x100, -1.0499999999999998}, {0x108, 3.0}, {0x120, -6.0}, {0x128, 0.2}, {0x138, 20.0}, {0x148, 20.0}}, {{0x28, 20.0}, {0x2c, 40.0}}, {0, 0, 0, 0, 1, 0, 3, 0, 9}},
    {15.0, 38, 3.0, 0, 0x5, 0, 181, 5, 10, 0x0, 30000, -32768, 10, 0, 0, {{0x18, 20.0}, {0xd8, -0.7}, {0xe8, 1.5}, {0x100, -1.0499999999999998}, {0x108, 3.0}, {0x120, -6.0}, {0x128, 0.2}, {0x138, 20.0}, {0x148, 20.0}}, {{0x28, 20.0}, {0x2c, 40.0}}, {0, 0, 1, 0, 3, 0, 9, 0, 0}},
    {15.0, 50, 12.0, -1, 0xb, 0, 0, 0, 5, 5, 0, 100, 5, 0, 7, {{0xf8, -1.0e9}, {0x90, 1.0e9}}, {{0x18, -1000.0}, {0x28, 1000.0}, {0x2c, 1000.0}}, {}, true},
    // The sum of the two ratings (both the answered `rating`) against the single 0x2c, equal: the original stops, the mutant (`<=`) goes on to the club-level test.
    {15.0, 50, 12.0, -1, 0xb, 0, 0, 0, 5, 5, 0, 100, 5, 0, 7, {{0xf8, -1.0e9}, {0x90, 1.0e9}, {0x100, -1000.0}}, {{0x18, -1000.0}, {0x28, 1000.0}, {0x2c, 30.0}}},
};
}

// A directed case of the reviews (0x1012990c..): the contract, the person and the club hold one set of values for the window, the callees that gate the
// reviews answer 0 (so the review of the contract's dates or the long-service review runs), the club's captain's date (0x4c) moves around the game
// date, and the answers of 0x100d5de0 (the offer the club makes) sweep values around the review's own figure, so that each comparison of the review
// is met at, below and above its edge. `family` 0: the date review (kind 0); 1: the first flag clear (offer review); 2: the first flag set (re-review).
namespace {
struct Tail {
    int family, days, age, service, link, person_kind, rating, reputation, mark, drive, morale, job, sample;
    unsigned flags;
    int kind;
    bool stats = false;  // the statistics callees answered (their leftovers in r7 reach the review's calls)
    int injury = -1;     // >= 0: the injury manager lists the person as out (state 2, answered on every second call) with a record whose days are this
    int level = 0x50;    // the contract's level byte (the opening needs more than 0x2d)
    int pool = -1;       // >= 0: the pool shrunk to pool + 1 samples, so that every draw refills
    int priced = 0;      // the answer of 0x1037fa70 (the contract's flags) at the price
    int opening = 1;     // the answer of 0x100d9440 in the opening
    int ambition = 0;    // > 0: the person's ambition (the opening draws below half of it) and the traits of the leave chain's last step
    int temper = 0;
    bool captain = false;  // every club has a captain (the first tests of the opening)
    std::vector<int> pattern = {};  // the pool's samples, repeated
    bool extreme = false;  // the price's factors (singles) alternate between 0.001 and 1000, so a score that moves one band moves the price a lot
    bool wide = false;  // the persons' values spread over 250001..5000000 (the price against the value)
    unsigned alone = 0;  // > 0: a window of the one person after this many visited ones (the pool never refills, so the samples stay as set)
    int shift = 99;      // with `alone`: the answer of 0x100d5de0 is the review's own figure plus this
    unsigned zero_player = 0;  // > 0: a window of the one person after this many visited ones, whose player record pointer is zeroed after the loop's read
};
const std::vector<Tail> tails_base = {
    // family days  age service link pk  rating  rep  mark drive morale job sample flags kind
    {0, 100, 25, 0, 0, 0, 5000, 5000, 0, 5, 0, 5, -1, 0, 0},
    {0, 100, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, -1, 0, 0},
    {0, 100, 25, 0, 0, 0, 800, 3000, 0, 5, 0, 5, -1, 0, 0},
    {1, 0x77, 25, 5, 1, 0xb, 5000, 100, 0, 5, 0, 5, 0, 0, 3},
    {1, 0x78, 25, 5, 1, 0xb, 5000, 100, 0, 5, 0, 5, 0, 0, 3},
    {1, 0x78, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 0, 3},
    {1, 0xf9, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 0, 3},
    {1, 0xfa, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 0, 3},
    {1, 0xfb, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 0, 3},
    {1, 0xfa, 25, 0, 0, 0, 30000, 0x2327, 0, 5, 0, 5, 0, 0, 3},
    {1, 0xfa, 25, 0, 0, 0, 30000, 0x2328, 0, 5, 0, 5, 0, 0, 3},
    {1, 0xfa, 25, 0, 0, 0, 30000, 100, 0, 5, 0, 5, 0, 0, 3},
    {1, 0x100, 25, 5, 1, 0xb, 9000, 100, 0, 5, 0, 5, 0, 0, 3},
    {1, 0x100, 31, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 0, 3},
    {1, 0x100, 30, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 0, 3},
    {2, 200, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 1, 3},
    {2, 200, 25, 5, 1, 0xb, 5000, 100, 0, 5, 0, 5, 0, 1, 3},
    {2, 200, 25, 5, 1, 0xb, 5000, 0x157c, 0, 5, 0, 5, 0, 1, 3},
    {2, 200, 25, 5, 1, 0xb, 5000, 0x157b, 0, 5, 0, 5, 0, 1, 3},
    {2, 200, 32, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 1, 3},
    {2, 200, 33, 5, 1, 0xb, 5000, 100, 0, 5, 0, 5, 0, 1, 3},
    {2, 200, 0x28, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 1, 3},
    {2, 700, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 1, 3},
    {2, 0, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 1, 3},
    // the jobs the review sets flags 0x10 and 2 for at once (0xc, 8, 6, 9) and their neighbours
    {1, 0x100, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 0xc, 0, 0, 3},
    {1, 0x100, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 8, 0, 0, 3},
    {1, 0x100, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 6, 0, 0, 3},
    {1, 0x100, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 9, 0, 0, 3},
    {1, 0x100, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 10, 0, 0, 3},
    {1, 0x100, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 7, 0, 0, 3},
    // the price (family 3: the contract unsettled, 0x10084be0 sweeping the band edges): the score at 10 exactly; the score 7 with age 20; the club's reputation at the edge 0x1676
    {3, 0x100, 25, 0, 0, 0, 5000, 0x1676, 0, 5, 0, 5, 0, 1, 3},
    {3, 0x100, 25, 0, 0, 0, 5000, 0x1677, 0, 0x10, 0, 5, 0, 1, 3},
    {3, 0x100, 20, 0, 0, 0, 5000, 0x1677, 0, 0x10, 0, 5, 0, 1, 1},
    {3, 0x100, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 1, 2},
    // the review with the statistics answered
    {1, 0xfa, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 0, 3, true},
    {2, 200, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 1, 3, true},
};
// The tails added after the first pass (the injury review, the opening's edges and draws, the flag-8 draws, the leave chain's last step).
const std::vector<Tail> tails = [] {
    auto all = tails_base;
    const auto add = [&](const Tail& base, auto edit) { Tail t = base; edit(t); all.push_back(t); };
    const Tail family1{1, 0x100, 25, 0, 0, 0, 5000, 100, 0, 5, 0, 5, 0, 0, 3};
    for (const int days : {0x10, 0xe, 0xf}) add(family1, [&](Tail& t) { t.injury = days; });
    for (const int level : {0x2d, 0x2e}) add(family1, [&](Tail& t) { t.level = level; t.captain = true; });
    add(family1, [](Tail& t) { t.opening = 0; t.captain = true; });
    // The opening's draw (the person's ambition halved) with the pool of one and two samples.
    for (const int pool : {0, 1}) add(family1, [&](Tail& t) { t.ambition = 6; t.pool = pool; t.sample = -1; t.captain = true; });
    // The price with the contract's flag 8 set: the draw on the person's ambition (flag 8 cleared by 0x1037fa50 when it is not 0).
    const Tail family3{3, 0x100, 25, 0, 0, 0, 5000, 0x1677, 0, 0x10, 0, 5, 0, 1, 3};
    for (const int pool : {0, 1, -1}) add(family3, [&](Tail& t) { t.priced = 8; t.ambition = 7; t.pool = pool; t.sample = -1; });
    // The price against the person's value, with the ages at the edges of the score's age terms.
    for (const int age : {20, 22}) for (const unsigned flags : {1u, 0x11u, 3u}) add(family3, [&](Tail& t) { t.age = age; t.wide = true; t.extreme = true; t.flags = flags; t.sample = -1; });
    // The leave chain's last step (job 11, a contract of kind 7 without flags 0x10 and 4, the traits it tests).
    // The samples it draws in turn: a multiple of 20, one that is not a multiple of 4, a multiple of 10 (three rotations: a person's draws before it shift the turn).
    const Tail leave{1, 0x100, 30, 0, 0, 0, 6000, 100, 0, 5, 0, 0xb, -1, 0, 7};
    for (const auto& pattern : {std::vector<int>{20, 3, 10}, std::vector<int>{10, 20, 3}, std::vector<int>{3, 10, 20}})
        add(leave, [&](Tail& t) { t.ambition = 4; t.temper = 6; t.pattern = pattern; });
    for (unsigned more = 0; more < 4; ++more) add(leave, [&](Tail& t) { t.ambition = 4; t.temper = 6; t.sample = -1; });
    // With the pool of one and two samples every draw refills: the last two draws of the step are the refilling ones.
    for (const int pool : {0, 1}) add(leave, [&](Tail& t) { t.ambition = 4; t.temper = 6; t.pool = pool; t.sample = -1; });
    for (unsigned more = 0; more < 12; ++more) add(leave, [&](Tail& t) { t.ambition = 4; t.temper = 6; t.pool = int(more % 2); t.sample = -1; });
    // The re-review's asking compare, one person alone (k15 = 0 from the constant samples, the age term of 0x96 a year above 31): the asking equal to the offer and one and two above.
    for (const unsigned person : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u}) for (const int shift : {0, 1, 2}) add(Tail{2, 200, 33, 5, 1, 0xb, 5000, 100, 0, 5, 0, 5, 0, 1, 3}, [&](Tail& t) { t.alone = person; t.shift = shift; });
    // A person whose player record is zeroed after the loop read it (the first test of the opening; found by trial among the first sixty).
    for (const unsigned person : {1u, 6u}) add(family1, [&](Tail& t) { t.zero_player = person; t.captain = true; });
    return all;
}();
}

GAME_UNIT_CASES("daily s5") {
    const auto seen = visited(scenario);
    if (seen.size() < 700) return;
    const auto doubles = scenario.toc(-0x54f4), singles = scenario.toc(-0x54f8);
    const auto clubs = scenario.global(-0x7be8), club_count = scenario.global(-0x7b50);
    const auto records = scenario.r32(scenario.global(-0x7b7c)), index_base = scenario.global(-0x7b9c);
    const auto cells = pool(scenario);
    const auto size = (cells.end - cells.start) / 2 + 1;
    // A walk whose pokes and answers `seed` draws. `mode` bounds what it moves: bit 0 the callees' answers, bit 1 the fake contract, bit 2 the
    // people and clubs, bit 3 the thresholds.
    const auto build = [&](unsigned seed, unsigned mode, bool tiny = false, const Row* row = nullptr, unsigned row_index = 0, unsigned back = 0, unsigned sample_seed = 0, const Tail* tail = nullptr) {
        std::mt19937 random(0x5eed0000u + seed);
        const auto pick = [&](std::initializer_list<std::int64_t> values) { return *(values.begin() + random() % values.size()); };
        std::vector<Write> memory;
        // What 0x1037f110's poke writes (a call every person makes before the reviews): the contracts' since-dates, which the sections before rewrite.
        std::vector<Write> at_flags_call = {w32(scratch_base + 0x30004, 0)};
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers;
        // Three cases in four let every person through the section's opening tests (the others draw them).
        const bool open = seed % 4 != 3;
        // The tiny windows alternate two regimes: every person of job 11 (the first chain) and every other job (the second).
        const int regime = tiny ? int(seed % 2) : -1;
        if (mode & 1) {
            const auto answer = [&](std::uint32_t entry, std::initializer_list<std::int64_t> values) {
                answers.emplace_back(entry, std::uint32_t(pick(values)));
            };
            answer(0x10187680, open ? std::initializer_list<std::int64_t>{0} : std::initializer_list<std::int64_t>{0, 0, 2});
            answer(0x100d9440, open ? std::initializer_list<std::int64_t>{1} : std::initializer_list<std::int64_t>{1, 1, 1, 0});
            answer(0x10658480, {0, 1, 1, 1});
            answer(0x103f43b0, regime == 0 ? std::initializer_list<std::int64_t>{0} : std::initializer_list<std::int64_t>{0, 1});
            answer(0x100d9520, {0, 1, 1});
            answer(0x10718130, regime == 0 ? std::initializer_list<std::int64_t>{0, 0x3b} : std::initializer_list<std::int64_t>{0, 0x3b, 0x3c, 0x100, 0xb0, 0xb5});
            answer(0x1037f110, {0, 0, 1});
            answer(0x1037fa70, {0, 8, 8, 0x10});
            answer(0x102de3c0, {0, 0, 0, 1});
            answer(0x103e6470, {0, 0, 1});
            answer(0x100d3150, {0, 0, 1});
            answer(0x1014c2e0, {0, 1});
            answer(0x100da0b0, {0, 1});
            answer(0x100da050, {0, 1});
            answer(0x10103510, {0, std::int64_t(fake_injury)});
            answer(0x100f55b0, {0, 1, 0x80});
            answer(0x1018c340, {std::int64_t(fake_injury)});
            answer(0x100d5de0, {0, 100, 0x7fff, 0x8000, 0xffff, 3000, 6000});
            answer(0x10084be0, {0, 1000, 499999, 500000, 600000, 2499999, 2500000, 3000000, std::int64_t(0x7fffffff), std::int64_t(-5000)});
            answer(0x10303090, {0, 5, 20, 0xfb});
            // The club events and the other callees that change records are answered with nothing done.
            for (const std::uint32_t entry : {0x10649fb0u, 0x1067e210u, 0x100ec300u, 0x1037fa80u, 0x1037f7d0u, 0x1037f8a0u, 0x1037fa50u, 0x100d9b80u, 0x100da320u, 0x1008fa40u})
                answers.emplace_back(entry, 0);
        }
        if (mode & 2) memory.push_back(w16(fake_injury + 0x34, std::uint32_t(pick({0xe, 0xf, 0x30}))));
        const auto put = [&](unsigned, Write write) { memory.push_back(write); };
        const bool directed = row != nullptr || tail != nullptr;
        unsigned from = tail ? 1465 : directed ? 1200 + (row_index % 100 * 53) % 3000 : 0, last_person = from + (tail ? 70 : 90);
        if (tail && (tail->zero_player || tail->alone)) {
            unsigned count = 0;
            for (const auto index : seen) if (index >= from && ++count == (tail->zero_player ? tail->zero_player : tail->alone)) { from = last_person = index; break; }
        }
        if (mode & 6) {
            for (const auto index : seen) {
                if (directed && (index < from || index > last_person)) continue;
                const auto person = scenario.person(index);
                const auto record = scenario.r32(person + person_at::player);
                if (mode & 2) {
                    // The person's primary contract (the row the loop's lookup finds when its club is the person's own): the bytes the section reads.
                    const auto row = scenario.r32(index_base + scenario.r32(person) * 0x64);
                    if (std::int32_t(row) >= 0) {
                        const auto contract = records + row * 0x64;
                        put(13, w8(contract + 0x44, std::uint32_t(open ? 0x50 : pick({0x2d, 0x2e, 0x50, 0x7f}))));
                        put(14, w8(contract + 0x46, std::uint32_t(open ? 2 : pick({0, 1, 2, 5}))));
                        put(15, w8(contract + 0x4c, std::uint32_t(pick({-100, -26, -25, -1, 0, 60, 95, 99, 100}))));
                        std::uint32_t flags = 0;
                        for (const std::uint32_t bit : {1u, 2u, 4u, 8u, 0x10u, 0x100u, 0x400000u}) if (random() % 3 == 0) flags |= bit;
                        put(16, w32(contract + 0x50, flags));
                        put(17, w8(contract + 0x54, std::uint32_t(pick({0, 0, 0, 1}))));
                        put(18, w8(contract + 0x60, std::uint32_t(pick({0, 1, 2, 3, 4, 7, 7, 0xf}))));
                        put(19, w16(contract + 0x28, std::uint32_t(pick({0, 100, 364, 0xffff}))));
                        put(20, w16(contract + 0x2a, std::uint32_t(pick({0, 1999, 2000, 2001}))));
                    }
                }
                if (regime == 0) put(0, w8(person + 0x62, 0xb));
                else if (regime == 1) put(0, w8(person + 0x62, std::uint32_t(pick({5, 7, 0x10}))));
                else if (random() % (open ? 2 : 4) == 0) put(0, w8(person + 0x62, std::uint32_t(pick({0xb, 0xb, 0xb, 0xb, 0xc, 8, 6, 9}))));
                for (const std::uint32_t offset : {0x63u, 0x65u, 0x66u, 0x67u, 0x68u, 0x69u})
                    if (random() % 3 == 0) put(1, w8(person + offset, std::uint32_t(pick({-128, -5, 0, 1, 4, 5, 9, 14, 15, 16, 20, 21, 100, 127}))));
                if (random() % 3 == 0) put(2, w16(person + 0x5c, std::uint32_t(pick({0, 0x13, 0x14, 0x16, 0x17, 0x1f, 0x20, 0x22, 0xfff0}))));
                if (random() % 3 == 0) put(3, w32(person + 8, std::uint32_t(pick({0, 100000, 249999, 250000, 250001, 300000, 2000000, -1}))));
                if (random() % 3 == 0) put(4, w32(person + 0x20, std::uint32_t(pick({0, std::int64_t(fake_injury)}))));
                if (random() % 3 == 0) put(5, w8(person + 0x5e, std::uint32_t(pick({0, 1, 9, 200}))));
                if (random() % 3 == 0) put(6, w8(person + 0x60, std::uint32_t(pick({0xb, 0xb, 3}))));
                if (random() % 3 == 0) put(7, w32(person + 0x4c, std::uint32_t(pick({0, 5, 100}))));
                if (random() % 3 == 0) put(8, w32(person + 0x50, std::uint32_t(pick({0, 5, 100}))));
                if (record != 0) {
                    if (random() % 2 == 0) put(9, w16(record + 0x0a, std::uint32_t(pick({0, 1, -1, 0x1482, 0x1483, 5000, 9000, 30000}))));
                    if (random() % 3 == 0) put(10, w8(record + 0x0f, std::uint32_t(pick({0x14, 3}))));
                    if (random() % 3 == 0) put(11, w8(record + 0x45, std::uint32_t(pick({-5, 0, 1, 3, 50}))));
                }
            }
        }
        if (mode & 4) {
            for (std::uint32_t club = 0; club < club_count && club < 4000; ++club)
                if (random() % 2 == 0)
                    put(12, w16(clubs + club * 0x248 + 0x1ec, std::uint32_t(pick({0x1676, 0x1677, 0x157b, 0x157c, 0x8000, 5000, 9000, 100, 0, -1}))));
        }
        if (mode & 8) {
            // The thresholds the ratings are compared with: a quarter of them far below the ratings, a quarter far above, the rest as the
            // game has them (a comparison then falls to one side whatever the person's ratings are, so a case sends most of the
            // people one way down the tree and the cases together reach every leaf).
            const auto extreme = [&](double natural) { const auto r = random() % 8; return r == 0 ? -1000.0 : r == 1 ? 1000.0 : r == 2 ? natural * 0.5 : r == 3 ? natural * 2 : natural; };
            // The gates of the two chains lean to let the person through (the doubles 0x100 and 0xd0 low, the singles 0x18 low, 0x2c high and
            // 0x28 either way): four in five cases.
            const auto lean = [&](double natural, double preferred) { return random() % 5 != 0 ? preferred : extreme(natural); };
            for (const auto offset : double_offsets) {
                const auto natural = std::bit_cast<double>(std::uint64_t(scenario.r32(doubles + offset)) << 32 | scenario.r32(doubles + offset + 4));
                const auto value = offset == 0x100 || offset == 0xd0 ? lean(natural, -1000.0) : extreme(natural);
                if (value != natural) append(memory, double_at(doubles, offset, value));
            }
            for (const auto offset : single_offsets) {
                const auto natural = std::bit_cast<float>(scenario.r32(singles + offset));
                const auto value = offset == 0x18 ? lean(natural, -1000.0) : offset == 0x2c ? lean(natural, 1000.0) : offset == 0x28 ? (regime >= 0 ? (regime == 0 ? 1000.0 : -1000.0) : random() % 2 ? 1000.0 : -1000.0) : extreme(natural);
                if (value != natural) memory.push_back(single_at(singles, offset, float(value)));
            }
            // The second regime gives the club a large bonus (the single 0x20 above the double 0x90's reach), which lifts the second rating.
            if (regime == 1) {
                memory.push_back(single_at(singles, 0x20, 100.0f));
                append(memory, double_at(doubles, 0x90, -1000.0));
            }
            // The club-level row's signed byte (the club's bonus and the sign test at 0x10127eb4).
            const auto levels = scenario.global(-0x7984);
            for (std::uint32_t club = 0; club < club_count && club < 4000; ++club)
                if (random() % 2 == 0 || open) memory.push_back(w8(levels + club * 8 + 4, std::uint32_t(open && random() % 5 != 0 ? -20 : pick({-100, -20, -1, 0, 1, 20, 100}))));
        }
        if (tail) {
            const auto date = scenario.toc(-0x7b80);
            const std::int32_t today = std::int16_t(scenario.u16(date)), year = std::int32_t(scenario.u16(date + 2));
            const auto contracts_base = records;
            const auto levels = scenario.global(-0x7984);
            for (std::uint32_t club = 0; club < club_count && club < 4000; ++club) {
                memory.push_back(w16(clubs + club * 0x248 + 0x1ec, std::uint32_t(tail->reputation)));
                memory.push_back(w8(levels + club * 8 + 4, 0));
                if (tail->captain) memory.push_back(w32(clubs + club * 0x248 + 0x90, scenario.person(1500)));
            }
            for (const auto index : seen) {
                const auto person = scenario.person(index);
                // The captains' dates: the person's +0x4c (day) and +0x4e (year) move around the game date, by the person's position.
                if (tail->family == 0) {
                    static constexpr std::int32_t shifts[] = {-130, -60, -5, 0, 5, 60, -90, 1};
                    memory.push_back(w16(person + 0x4c, std::uint32_t(today + shifts[index % 8])));
                    memory.push_back(w16(person + 0x4e, std::uint32_t(year)));
                }
                if (index < from || index > last_person) continue;
                const auto record = scenario.r32(person + person_at::player);
                memory.push_back(w8(person + 0x62, std::uint32_t(tail->job)));
                memory.push_back(w8(person + 0x60, std::uint32_t(tail->person_kind)));
                memory.push_back(w32(person + 0x20, tail->link ? fake_injury : 0u));
                memory.push_back(w8(person + 0x5e, std::uint32_t(tail->service)));
                memory.push_back(w16(person + 0x5c, std::uint32_t(tail->age)));
                memory.push_back(w8(person + 0x65, std::uint32_t(tail->drive)));
                memory.push_back(w8(person + 0x67, std::uint32_t(tail->ambition)));
                memory.push_back(w8(person + 0x63, std::uint32_t(tail->temper)));
                if (tail->ambition > 0) { memory.push_back(w8(person + 0x68, 0)); memory.push_back(w8(person + 0x69, 0)); }
                if (tail->family == 3) {
                    static constexpr std::uint32_t values[] = {250001, 400000, 700000, 1200000, 2000000, 3000000, 5000000};
                    memory.push_back(w32(person + 8, tail->wide ? values[index % 7] : 249999u + index % 3));
                }
                const auto row_index_of_contract = scenario.r32(index_base + scenario.r32(person) * 0x64);
                if (std::int32_t(row_index_of_contract) >= 0) {
                    const auto contract = contracts_base + row_index_of_contract * 0x64;
                    memory.push_back(w8(contract + 0x44, std::uint32_t(tail->level)));
                    memory.push_back(w8(contract + 0x46, 2));
                    memory.push_back(w8(contract + 0x4c, std::uint32_t(tail->morale)));
                    memory.push_back(w32(contract + 0x50, tail->flags));
                    memory.push_back(w8(contract + 0x54, 0));
                    memory.push_back(w8(contract + 0x60, std::uint32_t(tail->kind)));
                    memory.push_back(w16(contract + 0x28, std::uint32_t(today - tail->days)));
                    memory.push_back(w16(contract + 0x2a, std::uint32_t(year)));
                    if (tail->days == 0x77 || tail->days == 0x78 || tail->days == 0xf9 || tail->days == 0xfa || tail->days == 0xfb) {  // the day-count edges
                        at_flags_call.push_back(w16(contract + 0x28, std::uint32_t(today - tail->days)));
                        at_flags_call.push_back(w16(contract + 0x2a, std::uint32_t(year)));
                    }
                }
                if (record != 0) {
                    memory.push_back(w16(record + 0x0a, std::uint32_t(tail->rating)));
                    memory.push_back(w8(record + 0x45, std::uint32_t(tail->mark)));
                    memory.push_back(w8(record + 0x0f, 3));
                }
            }
            for (const std::uint32_t entry : {0x10187680u, 0x103e6470u, 0x100d3150u, 0x102de3c0u, 0x1037f110u, 0x1037fa70u, 0x1014c2e0u, 0x100d5de0u, 0x10084be0u, 0x100da0b0u, 0x100da050u, 0x10303560u, 0x103031f0u, 0x10303090u})
                if (!row || (entry != 0x10303560u && entry != 0x103031f0u && entry != 0x10303090u)) std::erase_if(answers, [&](const auto& answer) { return answer.first == entry; });
            for (const std::uint32_t entry : {0x10187680u, 0x103e6470u, 0x100d3150u, 0x102de3c0u, 0x1037fa70u, 0x100da0b0u, 0x100da050u}) answers.emplace_back(entry, 0);
            answers.emplace_back(0x1037f110, tail->family == 3 ? 1u : 0u);
            if (tail->stats && !row) { answers.emplace_back(0x10303560, 0); answers.emplace_back(0x103031f0, 0); answers.emplace_back(0x10303090, 30); }
            if (tail->family == 3)
                for (unsigned repeat = 0; repeat < 12; ++repeat)
                    for (const std::uint32_t price : {100u, 499999u, 100u, 500000u, 100u, 500001u, 100u, 2499999u, 100u, 2500000u, 100u, 2500001u}) answers.emplace_back(0x10084be0, price);
            answers.emplace_back(0x1014c2e0, 1);
            if (tail->injury >= 0) {
                std::erase_if(answers, [&](const auto& answer) { return answer.first == 0x10187680; });
                for (unsigned repeat = 0; repeat < 400; ++repeat) { answers.emplace_back(0x10187680, 0); answers.emplace_back(0x10187680, 2); }
                memory.push_back(w16(fake_injury + 0x34, std::uint32_t(tail->injury)));
            }
            if (tail->priced != 0 || tail->opening != 1) {
                std::erase_if(answers, [&](const auto& answer) { return answer.first == 0x1037fa70 || answer.first == 0x100d9440; });
                answers.emplace_back(0x1037fa70, std::uint32_t(tail->priced));
                answers.emplace_back(0x100d9440, std::uint32_t(tail->opening));
            }
            if (tail->extreme) {
                const auto factors = scenario.toc(-0x54f8);
                static constexpr std::pair<std::uint32_t, float> values[] = {{0x18, 1000}, {0x30, 1000}, {0x34, 1000}, {0x38, 0.001f}, {0x3c, 0.001f}, {0x40, 0.001f}, {0x44, 0.001f}, {0x48, 0.001f}, {0x4c, 0.001f}};
                for (const auto& [offset, value] : values) memory.push_back(single_at(factors, offset, value));
            }
            if (tail->pool >= 0) {
                memory.push_back(w32(scenario.toc(-0x7b88), cells.start + 2 * std::uint32_t(tail->pool)));
                memory.push_back(w32(cells.cursor_cell, cells.start));
            }
            // The offer the review compares with the club's figure: its own, then values around it.
            std::int32_t offer = tail->rating + 2 * std::clamp(tail->days, 0, 0x28a) - 0x640 - tail->drive * 100 - (tail->mark * 0x32 - 500);
            if (tail->service != 0 && tail->link != 0 && tail->person_kind == 0xb && tail->reputation < 0x157c && (tail->family == 2 || tail->days >= 0x78))
                offer += 2 * (tail->service * 10 + 200);
            if (tail->family == 2 && tail->age > 0x1f) offer -= (tail->age - 0x1f) * 0x96;
            const std::int32_t figure = tail->family == 1 ? std::min(offer, 0x2328) : tail->family == 2 ? offer + 0xc8 : 0;
            if (tail->shift != 99) answers.emplace_back(0x100d5de0, std::uint32_t(figure + tail->shift));
            else for (const int shift : {-2, -1, 0, 1, 2, -1, 0, 1}) answers.emplace_back(0x100d5de0, std::uint32_t(figure + shift));
            append(memory, cursor_back(scenario, back));
            append(memory, tail->sample < 0 ? samples(scenario, 104729u * row_index, 0) : constant_samples(scenario, std::uint32_t(tail->sample), 0));
            if (!tail->pattern.empty())
                for (std::uint32_t at = cells.start, n = 0; at <= cells.end; at += 2, ++n) memory.push_back(w16(at, std::uint32_t(tail->pattern[n % tail->pattern.size()])));
            memory.push_back(w32(scratch_base + 0x30000, 1000 + row_index));
        }
        if (row) {
            const auto stats = scenario.global(-0x7b3c);
            append(memory, double_at(stats, 0x10, row->rate));
            append(memory, double_at(stats, 0x18, 1.0));
            memory.push_back(single_at(singles, 0x10, float(row->rating)));
            for (const auto& [offset, value] : row->doubles) append(memory, double_at(doubles, offset, value));
            if (row->equal) {
                const auto divisor = std::bit_cast<double>(std::uint64_t(scenario.r32(doubles + 0x98)) << 32 | scenario.r32(doubles + 0x98 + 4));
                const auto scale = std::bit_cast<double>(std::uint64_t(scenario.r32(doubles + 0xf0)) << 32 | scenario.r32(doubles + 0xf0 + 4));
                const float fitness = float(double(row->fitness) / divisor), bonus = float(scale * double(row->level));
                append(memory, double_at(doubles, 0x100, double(float(row->rate)) - double(fitness + bonus)));
            }
            for (const auto& [offset, value] : row->singles) memory.push_back(single_at(singles, offset, float(value)));
            const auto levels = scenario.global(-0x7984);
            for (std::uint32_t club = 0; club < club_count && club < 4000; ++club) {
                memory.push_back(w8(levels + club * 8 + 4, std::uint32_t(row->level)));
                memory.push_back(w16(clubs + club * 0x248 + 0x1ec, std::uint32_t(row->reputation)));
            }
            for (const auto index : seen) {
                if (index < from || index > last_person) continue;
                const auto person = scenario.person(index);
                const auto record = scenario.r32(person + person_at::player);
                memory.push_back(w8(person + 0x62, std::uint32_t(row->job)));
                memory.push_back(w8(person + 0x66, std::uint32_t(row->bearing)));
                memory.push_back(w8(person + 0x65, std::uint32_t(row->drive)));
                memory.push_back(w8(person + 0x67, 0));
                const auto index_row = index_base + scenario.r32(person) * 0x64;
                memory.push_back(w8(index_row + 0xa, std::uint32_t(row->row_a)));
                memory.push_back(w8(index_row + 0xc, std::uint32_t(row->row_c)));
                if (record != 0) memory.push_back(w16(record + 0x0a, std::uint32_t(row->player_rating)));
            }
            // The answers this row decides replace the case's own.
            for (const std::uint32_t entry : {0x10303560u, 0x103031f0u, 0x10303090u, 0x103f43b0u, 0x10718130u, 0x100d9520u})
                std::erase_if(answers, [&](const auto& answer) { return answer.first == entry; });
            answers.emplace_back(0x10303560, 0);
            answers.emplace_back(0x103031f0, 0);
            answers.emplace_back(0x10303090, std::uint32_t(row->fitness));
            answers.emplace_back(0x103f43b0, std::uint32_t(row->squad));
            answers.emplace_back(0x10718130, std::uint32_t(row->dates));
            answers.emplace_back(0x100d9520, std::uint32_t(row->trusting));
            append(memory, cursor_back(scenario, back));
            append(memory, sample_seed != 0 && (sample_seed < 4 || sample_seed >= 20) ? samples(scenario, 7919 * sample_seed + row_index, 0) : constant_samples(scenario, std::uint32_t(row->sample), 0));
            if (!row->pattern.empty() && sample_seed == 0)
                for (std::uint32_t at = cells.start, n = 0; at <= cells.end; at += 2, ++n) memory.push_back(w16(at, std::uint32_t(row->pattern[n % row->pattern.size()])));
            // The variants 2 and 3 shrink the pool to one and two samples: every draw of the window then refills, so each draw site is the refilling one
            // somewhere (the refill calls are what the call trace pairs).
            if (sample_seed >= 2 && (sample_seed < 4 || sample_seed >= 20)) {
                memory.push_back(w32(scenario.toc(-0x7b88), cells.start + 2 * (sample_seed % 2)));
                memory.push_back(w32(cells.cursor_cell, cells.start));
            }
            memory.push_back(w32(scratch_base + 0x30000, row_index * 8 + sample_seed));
        } else if (!(tail && tail->alone)) {  // (a tail's own constant samples count only for a person alone: the other tails keep these random ones)
            append(memory, cursor_back(scenario, std::uint32_t(random() % size)));
            append(memory, samples(scenario, seed + 1, std::uint32_t(random() % 0x10000)));
        }
        if (tiny) {
            // A pool of one to four samples: the draws refill every few draws, so each draw site of the section is the one that refills in
            // some case (a whole walk this way is far too long, so a window of 500 people).
            memory.push_back(w32(scenario.toc(-0x7b88), cells.start + 2 * std::uint32_t(random() % 4)));
            memory.push_back(w32(cells.cursor_cell, cells.start));
        }
        const auto label = (tail ? "daily s5 mut tail " + std::to_string(row_index) + " " : row ? std::string(sample_seed <= 1 ? "daily s5 mut row " : "daily s5 row ") + std::to_string(row_index) + " samples " + std::to_string(sample_seed) : "daily s5") + " #" + std::to_string(seed) + " mode " + std::to_string(mode) + (tiny ? " tiny pool" : "");
        Case item;
        if (directed) {
            append(memory, skipping(scenario, 0, from));
            item = window(scenario, last_person, label, std::move(memory), {file_answer, archive_answer});
            // The poke makes the case traced (a case with a poke is), and it fires at the call every person reaching the flags makes.
            item.pokes.push_back({0x1037f110, at_flags_call});
            if (tail && tail->zero_player) item.pokes.push_back({0x100dc4d0, {w32(scenario.person(from) + person_at::player, 0)}});
        } else if (tiny) {
            const auto from = 700 + unsigned(random() % 4000), last = from + 500;
            append(memory, skipping(scenario, 0, from));
            item = window(scenario, last, label, std::move(memory), {file_answer, archive_answer});
        } else item = walk(label, std::move(memory));
        for (const auto& answer : answers) item.answers.push_back(answer);
        return item;
    };
    // The seed also picks the answers of the callees a row does not decide: with some seeds no person of the window reaches the section, so each
    // row takes the first seed (0 to 5) found to reach it.
    static constexpr unsigned row_seed[] = {4, 1, 1, 5, 0, 4, 4, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 1, 1, 0};
    for (unsigned n = 0; n < rows.size(); ++n)
        for (unsigned sample_seed = 0; sample_seed < 4; ++sample_seed) {
            cases.push_back(build(4 * (n + 26 * (n < std::size(row_seed) ? row_seed[n] : 0u)) + 1, 7, false, &rows[n], n + 1, size - 1, sample_seed));
        }
    // The two rows that reach the drive draw of the chain at 0x10128570 (a sample that is a multiple of 10 first), with the pool of one sample and random samples found
    // by trial, so that the draw at 0x10128628 is the refilling one.
    cases.push_back(build(4 * (4 + 26 * row_seed[4]) + 1, 7, false, &rows[4], 5, size - 1, 26));
    cases.push_back(build(4 * (17 + 26 * row_seed[17]) + 1, 7, false, &rows[17], 18, size - 1, 28));
    // The seed also picks the answers of the callees the case does not decide: with some seeds no person of a window reaches the section, so each case
    // takes the first seed (0 to 3) found to reach it.
    static constexpr unsigned tail_seed[] = {1, 1, 2, 1, 0, 3, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 2, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 2, 0, 1, 1, 0, 0, 1,
                                                  0, 0, 0, 1, 0, 0, 1, 3, 0, 1, 3, 0, 0, 0, 0, 0, 0, 7, 2, 4, 0, 0};
    for (unsigned n = 0; n < tails.size(); ++n) cases.push_back(build(4 * (n + 24 * (n < std::size(tail_seed) ? tail_seed[n] : 0u)) + 1, 7, false, nullptr, n + 1, size - 1, 0, &tails[n]));
    // The large arm (the row of the reputation -32768) and the ratings' leftovers (r7, r8) carried to the review's calls: the statistics callees answered
    // and the review of the contract (the last two tails) run in the same window.
    for (const auto [r, attempt] : {std::pair{25u, 0u}, std::pair{0u, 1u}, std::pair{4u, 0u}})
        for (const unsigned sample_seed : {0u, 1u})
            cases.push_back(build(4 * (r + 36 * attempt) + 1, 7, false, &rows[r], 60 + r, size - 1, sample_seed, &tails[34]));
    // The earlier random cases (whole walks and windows of 500 people), last: the checker traces and mutates the first cases of a run, and a whole walk costs
    // far more than a window.
    cases.push_back(walk("daily s5 plain"));
    for (unsigned seed = 0; seed < 96; seed += 2) cases.push_back(build(seed, seed % 8 == 7 ? 7 : 15));
    for (unsigned seed = 3; seed < 96; seed += 8) cases.push_back(build(seed, 15));
    for (unsigned seed = 100; seed < 196; seed += 4) cases.push_back(build(seed, 15, true));
}
