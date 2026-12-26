#include "attendance.hpp"
#include <stdexcept>

using namespace cm::engine::match::attendance;

static_assert(reputation_band(-1) == 1 && reputation_band(499) == 1 && reputation_band(999) == 1);
static_assert(reputation_band(1000) == 2 && reputation_band(10000) == 20);
static_assert(league_minimum(4) == 1000 && league_minimum(5) == 1500);
static_assert(league_minimum(8) == 3000 && league_minimum(9) == 3750);
static_assert(league_minimum(12) == 6000 && league_minimum(13) == 8000);
static_assert(Form{3, 8, 0, 0}.multiplier(15) == 50 && Form{7, 2, 0, 0}.multiplier(12) == 150);
static_assert(Form{7, 2, 0, 0}.multiplier(11) == 50 && Form{1, 0, 3, 0}.multiplier(12) == -25);
static_assert(Position{2, 2, 1}.shift() == 2 && Position{3, 4, 1}.discounted());
static_assert(club_bounds(500, 300, 400) == 400 && club_bounds(10, 300, 400) == 300);

int main() {
    const Travel travel{.5, 7.5, 14., 20., .15, .2, .05, .03};
    const auto foreign = [] { return false; };
    const auto domestic = [] { return true; };
    if (travel.squared(3, 4) != 25 || travel.factor(7.5, 4, 1, false, 150, 0, domestic).factor != .05 ||
        travel.factor(7.5, 4, 1, false, 150, 0, foreign).factor != .03 ||
        travel.factor(7.5, 4, 1, false, 150, 10, foreign).factor != .2 ||
        travel.factor(7.5, 20, 1, false, 150, 10, foreign).factor != 1 ||
        travel.factor(7.5, 4, 0, false, 160, 5, domestic).factor != .25)
        throw std::logic_error("Travel floors or squared distance");
    const Interest interest{1., 2., -6., 5., 1.1, 1.25, 20., 3.5, 2.75, 2.5, 3., 2.25, 1.75, 1.05, 3.25, .8, .1};
    if (interest.initial(0, 6) != 3 || interest.change(130, 1) != -6 || interest.change(30, 1) != 5 ||
        interest.apply_floors(.01, 8, 150, 0, 5749, true) != 3.5 ||
        interest.apply_floors(.01, 8, 150, 0, 5750, true) != 2.75 ||
        interest.apply_floors(.01, 5, 0, 160, 4000, true) != 3.25 ||
        interest.apply_floors(.01, 5, 0, 160, 4000, false) != 2.5 ||
        interest.relative(12., 15, 10, 12, 0) != 1.)
        throw std::logic_error("Attendance weights");
    Crowd crowd{50000, 8000};
    crowd.limit(40000, 5000);
    if (crowd.home != 35000 || crowd.away != 5000 || crowd.total() != 40000 ||
        visitor_allocation(40000, 38000, 1., .05, .15) != 2000 ||
        visitor_allocation(40000, 30000, 1., .05, .15) != 6000 ||
        visitor_allocation(40000, 36000, 1., .05, .15) != 4000)
        throw std::logic_error("Capacity allocation");
}
