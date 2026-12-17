#include "inter_amer_cup/season.hpp"
#include <iostream>

using cm::engine::inter_amer_cup::Season;

static_assert(Season{1996}.edition() == 1997);
static_assert(Season::ending_in(1998).start == 1997);
static_assert(!Season{1997}.retired(1998));
static_assert(Season{1997}.next().retired(1998));
static_assert(!Season{1997}.next().retired(1999));

int main() {
    // The cutoff is an edition year. A different calendar or rule profile
    // must move both daily visibility and the next-season decision together.
    for (int last : {1997, 1998, 2001, 2025}) {
        for (int changeover : {50, 170, 200}) {
            const Season previous{last - 2}, final{last - 1};
            const auto before = Season::on_date(last, changeover - 1, changeover);
            const auto after = Season::on_date(last, changeover, changeover);
            if (before.start != final.start || after.start != last || final.at_least(before).retired(last) ||
                !final.at_least(after).retired(last) || previous.next().at_least(before).retired(last) ||
                !final.next().at_least(before).retired(last) || !previous.at_least(after).retired(last) ||
                !after.at_least(previous).retired(last)) {
                std::cerr << "Unexpected Inter-American Cup season at " << last << " day " << changeover << '\n';
                return 1;
            }
        }
    }
    std::cout << "Inter-American Cup edition, draw, rollover and stale-season rules passed\n";
}
