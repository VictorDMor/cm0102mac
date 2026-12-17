#include "fixture.hpp"
#include "compat/record_utils/scores.hpp"
namespace cm::checks::record_utils {
namespace {
struct Test {
    Word entry;
    Rewrite run;
    Word line;
};
constexpr Test win{0x1030d860, owner::bigger_win, 0xa9}, defeat{0x1030d960, owner::heavier_defeat, 0xd8},
    goals{0x1030da60, owner::more_goals, 0x107}, code{0x1030e790, owner::result_code, 0x25a};
void sample(Test test, int a, int b, int x, int y, int expected) {
    auto s = input(test.entry);
    guest::Cpu c(*s);
    c.put8(record + 0x1c, a);
    c.put8(record + 0x1d, b);
    c.put8(previous + 0x1c, x);
    c.put8(previous + 0x1d, y);
    const auto out = check_calls(suite, *s, test.run);
    require(guest::Cpu(*out).r(3) == Word(expected), "Record decision " + hex_address(test.entry));
}
} // namespace
void check_scores() {
    for (auto test : {win, defeat, goals, code}) {
        fails(*input(test.entry, 0), test.run, {test.line});
        if (test.run != code.run) fails(*input(test.entry, record, 0), test.run, {test.line});
        auto s = input(test.entry, invalid);
        suite.compare(*s, test.run, {.fault = true});
        s = input(test.entry);
        suite.compare(*s, test.run, {.change = change_byte(record + 0x1c, record + 0x1d, 10)});
    }
    for (bool away : {false, true}) {
        const auto check = [&](int a, int b, int x, int y, bool expected) {
            if (away)
                sample(defeat, b, a, y, x, expected);
            else
                sample(win, a, b, x, y, expected);
        };
        check(0, 1, 0, 3, false);
        check(3, 3, 2, 4, false);
        check(2, 1, 3, 1, false);
        check(5, 1, 3, 1, true);
        check(3, 2, 3, 2, false);
        check(3, 1, 4, 2, false);
        check(4, 2, 3, 1, true);
        check(127, -128, 0, -1, true);
    }
    sample(goals, 0, 5, 0, 0, false);
    sample(goals, 1, 3, 1, -1, false);
    sample(goals, -1, 2, 2, 1, false);
    sample(goals, 1, 3, 2, 1, true);
    sample(goals, 1, 3, 2, 2, false);
    sample(goals, 1, 3, 2, 3, false);
    sample(goals, 127, 127, -128, -128, true);
    sample(goals, -128, -128, 127, 127, false);
    sample(code, 1, 0, 0, 0, 3);
    sample(code, 0, 1, 0, 0, -3);
    sample(code, 2, 2, 0, 0, 2);
    sample(code, 0, 0, 0, 0, 1);
    sample(code, -1, -1, 0, 0, 1);
}
} // namespace cm::checks::record_utils
