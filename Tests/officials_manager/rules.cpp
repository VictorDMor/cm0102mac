#include "officials_manager/rules.hpp"
#include <iostream>

using namespace cm::engine::officials_manager;

static_assert(last_grade(0xff) == 7 && missing_official_grade == 6);
static_assert(last_grade(0x80) == 128 && last_grade(0) == 0);
static_assert(age_on({125, 1978}, {124, 2001}) == 22);
static_assert(age_on({125, 1978}, {125, 2001}) == 23);
static_assert(age_on({125, 1978}, {126, 2001}) == 23);
static_assert(age_on({-1, 1978}, {0, 2001}) == 23);
static_assert(age_on({0, 2001}, {0, 2129}) == -128);
static_assert(Ranking{150, -1}.key() == Ranking{0, 2}.key());
static_assert(Ranking{32767, 1}.key() == -32719);
static_assert(difference(Order::ascending, 3, 5) == std::uint32_t(-2));
static_assert(difference(Order::descending, 3, 5) == 2);

static_assert(grade_band(-1) == 4 && grade_band(5) == 4 && grade_band(6) == 3);
static_assert(grade_band(12) == 3 && grade_band(13) == 2 && grade_band(18) == 2 && grade_band(19) == 1);
static_assert(!eligible_kind(2) && !eligible_kind(4) && eligible_kind(-1));
static_assert(visible_count(101) == 100 && visible_count(-2) == -2);
static_assert(ability.value(79) == 80 && reputation.value(79) == 119);
static_assert(lower.value(9) == 14 && upper.value(9) == 16);
static_assert(birth_year.value(9) == 1969 && birth_day.value(299) == 300);
static_assert(upper.value(0xffffffff) == 6 && birth_day.value(0x80000000) == -247);

static_assert(!valid(0, 20) && valid(20, 20) && !valid(21, 20));
static_assert(before({365, 1999}, {1, 2000}) && !before({1, 2000}, {1, 2000}));
static_assert(before({-1, 2000}, {0, 2000}) && !before({-1, 2001}, {1, 2000}));
static_assert(profile[0].band(100) == 0 && profile[0].band(101) == 2);
static_assert(profile[1].band(80) == 0 && profile[1].band(81) == 1 && profile[1].band(120) == 1);
static_assert(profile[2].select(profile[2].band(121)).value(10) == 20);
static_assert(profile[3].band(80) == 0 && profile[3].band(81) == 2);
static_assert(profile[4].select(0).value(0) == 7 && profile[5].select(1).value(13) == 20);
static_assert(final_trait(0).value(9) == 14 && final_trait(1).value(9) == 20);

static_assert(requires_neutral(2) && requires_neutral(4) && !requires_neutral(3));
static_assert(Range{30, 5}.draw_limit() == 4 && Range{30, 5}.next(33) == 34 && Range{30, 5}.next(34) == 30);
static_assert(Range{30, 1}.next(30) == 30 && Range{30, 0}.draw_limit() == 0xffffffff);
static_assert(Range{0xfffffffe, 4}.end() == 2 && Range{0xfffffffe, 4}.next(0xffffffff) == 0);
static_assert(turnover(40) == Turnover::keep && turnover(41) == Turnover::sample);
static_assert(turnover(45) == Turnover::sample && turnover(46) == Turnover::replace);
static_assert(sampled_retirement(0xfffffffdu) && !sampled_retirement(0xffffffffu));
static_assert(split_rating(0xfffffff6u) && !split_rating(0x80000000u));
static_assert(replacement_rating.value(15) == 20 && partial_rating.value(10) == 10);
static_assert(year_offset.value(4) == -23 && day_offset.value(339) == 339);
static_assert(keep_official(60, true) && !keep_official(61, true));
static_assert(keep_official(5, false) && !keep_official(6, false));
static_assert(small_pool_target(-3) == -3 && small_pool_target(6) == 5);
static_assert(competition_target(19) == 19 && competition_target(-3) == 9);

int main() {
    for (int category = -128; category <= 127; ++category) {
        for (int ability = -32768; ability <= 32767; ++ability) {
            const Ranking rank{ability, category};
            const int raw = (65536 + ability + 50 * category) % 65536;
            const int key = raw >= 32768 ? raw - 65536 : raw;
            if (rank.key() != key) return 1;
        }
    }
    std::cout << "ok grades, dates, profiles, pool limits, appointment ranges, retirement and rank order\n";
}
