#include "key_nation/schedule.hpp"
#include "key_nation/initial.hpp"
#include "key_nation/order.hpp"
#include "key_nation/period.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace cm::engine::key_nation;
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
void grouping() {
    for (int i = -128; i <= 127; ++i) {
        check(group_count(i) == (i >= 17 ? 2 : 1), "Country group limit");
        check(label_initial(i, false) == i && label_initial(i, true) == i + 1, "Initial range");
        check(pivot_rank(i) == (i < 0 ? (i + 1) / 2 : i / 2 + i % 2), "Median rank");
        for (int j = -128; j <= 127; ++j) check(initial_group(i, j) == (i > j), "Signed letter order");
    }
    for (unsigned flags = 0; flags < 256; ++flags) {
        check(eligible(flags, false) == bool(flags) && eligible(flags, true) == bool(flags & 2), "League filter");
    }
    using enum Order;
    check(order({1, true, true}, {2, true, true}) == compare_regions, "Region names have precedence");
    check(order({1, true, false}, {2, true, false}) == compare_nations, "Country collation");
    for (int i = -1; i <= count; ++i)
        for (int j = -1; j <= count; ++j) {
            Key a{std::int8_t(i), false, false}, b{std::int8_t(j), false, false};
            auto ranked = i >= 0 && j >= 0 && i < 3 && j < 3;
            check(order(a, b) == (!ranked || i == j ? equal : i < j ? first : last), "Vacant row order");
            b.nation = true;
            check(order(a, b) == first && order(b, a) == last, "Unassigned competitions first");
            a.region = true;
            check(order(a, b) == first && order(b, a) == last, "Continents before nations");
        }
}
void dates() {
    for (int a = 0; a < 366; ++a)
        for (int b = 0; b < 366; ++b)
            for (int now = 0; now < 366; ++now) {
                Window expected{};
                if (a <= b) {
                    if (now >= a) expected = now <= b ? Window{0, 0, true} : Window{1, 1, true};
                } else if (now < b)
                    expected = {-1, 0, true};
                else if (now > a)
                    expected = {0, 1, true};
                if (window(period(a, b, now)) != expected)
                    throw std::runtime_error("Season endpoints or year rollover");
            }
    for (unsigned n = 0; n <= 65535; ++n) {
        auto suffix = ending(n);
        check(suffix.year == n + 1 && suffix.digit == (n + 1) % 10, "Ending digit");
        check(follows_previous_season(true, n) && follows_previous_season(false, n) == (n <= 59), "Early changeover");
    }
    check(window(period(-24, 48, -5)) == Window{0, 0, true}, "Signed ordinals");
}
void schedules() {
    unsigned changes = 0, next_opening = 0, next_closing = 0;
    for (unsigned i = 0; i < count; ++i) {
        const auto& s = schedule(i);
        auto valid = [](Boundary b) {
            return b.day > 0 && b.day <= 31 && unsigned(b.month) < 12 &&
                   (b.weekday == -1 || b.weekday == 5 || b.weekday == 6);
        };
        check(valid(s.opening) && valid(s.closing), "Valid boundaries");
        check(s.has_changeover() == (i >= 2) && (!s.has_changeover() || valid(s.changeover)), "Changeover");
        changes += s.has_changeover();
        next_opening += s.opening.next_year;
        next_closing += s.closing.next_year;
    }
    check(changes == 32 && next_opening == 7 && next_closing == 6, "Year counts");
    check(Schedule::reference_year == 2001 && schedule(11).opening.year(65535) == 0, "Changeover and year width");
    check(!schedule(22).split_year && schedule(22).opening.year(2000) == 2001 &&
              schedule(22).closing.year(2000) == 2000,
          "Japanese calendar");
    check(schedule(14).opening.month == Month::Aug && schedule(14).closing.month == Month::May &&
              schedule(14).split_year,
          "English calendar");
}
} // namespace
int main() try {
    grouping();
    dates();
    schedules();
    std::cout << "34 calendars, all civil day triples, signed initial pairs and 16-bit year suffixes passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
}
