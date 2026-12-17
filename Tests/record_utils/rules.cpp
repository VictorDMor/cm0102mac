#include "records/result.hpp"
#include "records/duration.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {
using namespace cm::engine::records;

void check(bool value, const char* test) {
    if (!value) throw std::runtime_error(test);
}

void scores() {
    const MatchPerspective home{Side::home}, away{Side::away};
    check(home.team() == 0 && home.opponent() == 1 && away.team() == 1 && away.opponent() == 0, "sides");
    constexpr Score records[]{{0, 0}, {1, 0}, {4, 3}, {4, 6}, {-1, -1}, {127, -128}, {-128, 127}};
    for (int a = -128; a <= 127; ++a) {
        const auto first = std::int8_t(a);
        check(known(Venue(first)) == (a >= 1 && a <= 3), "venue");
        check(home.use_alternate(first) == (a >= 0) && away.use_alternate(first) == (a >= 0), "score sentinel");
        for (int b = -128; b <= 127; ++b) {
            const Score candidate{first, std::int8_t(b)};
            check(candidate.margin() == a - b && candidate.total() == a + b, "signed scores");
            const int code = a < b ? -3 : a > b ? 3 : a <= 0 ? 1 : 2;
            check(candidate.result_code() == code, "result code");
            check(compare_totals(first, std::int8_t(b)) == (a != -b), "mixed zero sum");
            check(!candidate.beats(candidate), "same result");
            for (const auto held : records) {
                const auto incumbent = std::pair{held.scored - held.conceded, int(held.scored)};
                const bool expect = a > b && std::pair{a - b, a} > incumbent;
                check(candidate.beats(held) == expect, "record margin or tie");
            }
        }
    }
}

void intervals() {
    using enum Phrase;
    constexpr int first = std::numeric_limits<int>::min(), last = std::numeric_limits<int>::max();
    struct Example {
        int count;
        Duration exact, rough;
    };
    constexpr Example examples[]{{first, {empty}, {empty}},
                                 {0, {empty}, {empty}},
                                 {1, {day}, {one_day}},
                                 {2, {days, 2}, {few_days}},
                                 {5, {days, 5}, {few_days}},
                                 {6, {days, 6}, {about_week}},
                                 {8, {days, 8}, {about_week}},
                                 {9, {days, 9}, {about_ten_days}},
                                 {13, {days, 13}, {about_ten_days}},
                                 {14, {weeks, 2}, {about_weeks, 2}},
                                 {20, {weeks, 2}, {about_weeks, 2}},
                                 {21, {weeks, 3}, {about_weeks, 3}},
                                 {27, {weeks, 3}, {about_weeks, 3}},
                                 {28, {weeks, 4}, {about_month}},
                                 {39, {weeks, 5}, {about_month}},
                                 {40, {weeks, 5}, {about_months, 2}},
                                 {42, {weeks, 6}, {about_months, 2}},
                                 {43, {month, 1}, {about_months, 2}},
                                 {44, {month, 1}, {about_months, 2}},
                                 {45, {months, 2}, {about_months, 2}},
                                 {59, {months, 2}, {about_months, 2}},
                                 {60, {months, 2}, {about_months, 3}},
                                 {75, {months, 3}, {about_months, 3}},
                                 {364, {months, 12}, {about_months, 13}},
                                 {365, {months, 12}, {about_year}},
                                 {449, {months, 15}, {about_year}},
                                 {450, {months, 15}, {eighteen_months}},
                                 {629, {months, 21}, {eighteen_months}},
                                 {630, {months, 21}, {two_years}},
                                 {909, {months, 30}, {two_years}},
                                 {910, {months, 30}, {about_years, 2}},
                                 {1095, {months, 37}, {about_years, 3}},
                                 {last, {months, 71582788}, {about_years, 5883516}}};
    const auto same = [](Duration got, Duration expected) {
        return got.phrase == expected.phrase && got.number == expected.number;
    };
    for (const auto& e : examples) {
        check(same(describe(e.count, Wording::numeric), e.exact), "numeric interval");
        check(same(describe(e.count, Wording::approximate), e.rough), "approximate interval");
    }
    for (int d = 14; d <= 42; ++d) {
        const auto shown = describe(d, Wording::numeric);
        check(shown.phrase == weeks && shown.number >= 2 && shown.number * 7 <= d && (shown.number + 1) * 7 > d,
              "week interval");
    }
}
} // namespace
int main() try {
    scores();
    intervals();
    std::cout << "Record rules: all signed scores, venues and score sentinels, both duration scales passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
