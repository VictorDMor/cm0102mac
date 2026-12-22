#include "engine/management/club_jobs.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace cm::engine::management;

void require(bool condition, const char* error) {
    if (!condition) throw std::runtime_error(error);
}

void grades() {
    constexpr int months[]{3, 3, 3, 3, 3, 3, 6, 6, 6, 6, 12, 12, 12, 12, 18, 18, 18, 18, 36, 36, 36};
    for (int prestige = 0; prestige <= 20; ++prestige)
        require(title_months(prestige) == months[prestige], "Wrong credit for competition");
    require(title_months(-1) == 0 && title_months(21) == 0, "Invalid competition");
    require(LocalExperience{}.adjust(-10000) == -10000, "Rejection became a better score");
    require(LocalExperience{}.adjust(36000) == 32400, "Maximum discount");
    require(LocalExperience{365}.adjust(36000) == 33600, "One year");
    require(LocalExperience{730}.adjust(36000) == 34800, "Two years");
    require(LocalExperience{1095}.adjust(36000) == 36000, "Three years");
    for (int days = 0; days < 1200; ++days) {
        for (int credit = 0; credit <= 72; ++credit) {
            const auto grade = LocalExperience{days, credit}.adjust(10000);
            require(grade >= 9000 && grade <= 10000, "Country adjustment outside bounds");
            require(grade <= LocalExperience{days + 1, credit}.adjust(10000), "Extra day hurts");
            require(grade <= LocalExperience{days, credit + 1}.adjust(10000), "Extra credit hurts");
        }
    }
}

void career() {
    Career record(2000, {9, 1635, true});
    record.won(4, 10, 18);  // as a player
    record.hired({3, 20, false});
    record.won(3, 40, 20);  // in a different country
    record.left(3, 119);
    record.hired({4, 200, true});
    record.won(4, 210, 8);
    record.left(4, 565);
    record.won(4, 570, 18);  // after leaving
    record.hired({9, 1635, true});  // also in the live record
    record.won(9, 2100, 20);  // future
    auto progress = record.experience();
    require(progress.days == 730 && progress.months_from_titles == 6, "Spells or wins double counted");
    require(progress.adjust(36000) == 35400, "Time and title credits must combine");
    record.won(9, 2000, 8);
    require(record.experience().adjust(36000) == 36000, "Second title did not close the gap");

    Career elite(100, {10, 99, true});
    elite.won(10, 100, 18);
    require(elite.experience().adjust(36000) == 36000, "Elite win should be decisive");
    Career unemployed(2000, {});
    unemployed.hired({7, 300, true});
    unemployed.won(7, 365, 14);
    unemployed.left(7, 400);
    require(unemployed.experience().days == 100 && unemployed.experience().months_from_titles == 18,
            "Leaving should retain the previous spell and stop the clock");
    Career transferred(2000, {12, 1000, false});
    transferred.hired({9, 500, true});
    transferred.won(9, 1250, 20);
    require(transferred.experience().months_from_titles == 0, "Stale job took priority over current post");
    Career last_match(2000, {12, 1000, false});
    last_match.hired({9, 500, true});
    last_match.won(9, 1000, 14);
    last_match.left(9, 1000);
    last_match.hired({12, 1000, false});
    last_match.won(9, 1000, 18);
    require(last_match.experience().months_from_titles == 18, "Title before a same-day move was lost");
}
}  // namespace

int main() try {
    grades();
    career();
    std::cout << "Local managerial experience and title credits passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
