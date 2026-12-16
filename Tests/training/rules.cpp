#include "training/aptitude.hpp"
#include "training/archive.hpp"
#include "training/daily.hpp"
#include "training/effects.hpp"
#include "training/position_update.hpp"
#include "training/progression.hpp"
#include "training/retraining.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace cm::engine::training;
void require(bool ok, const char* description) {
    if (!ok) throw std::runtime_error(description);
}

void roster() {
    static_assert(schedule_count == 167 && coach_count == 6);
    static_assert(!manager_slot(100, 100).valid() && uses_personal_schedules(100, 100));
    static_assert(!manager_slot(100, 83).valid() && !uses_personal_schedules(100, 83));
    static_assert(personal_template(0) == -1 && personal_template(1) == 0 && personal_template(9) == 7);
    static_assert(shared_schedule(-1).index == -1 && recovery_schedule().index == 0);
    static_assert(PersonalGroups{9, 3}.for_player(15) == 9 && PersonalGroups{9, 3}.for_player(14) == 3);
    static_assert(PersonalGroups{-1, 3}.for_player(20) == 3 && PersonalGroups{}.for_player(20) == 1);
    static_assert(listed_for(20, 10, 20) && listed_for(10, 10, 0) && !listed_for(0, 10, 0));
    for (unsigned i = 0; i < 16; ++i) {
        const auto owner = manager_slot(100, 99 - i);
        require(owner.valid() && owner.index == i && uses_personal_schedules(100, 99 - i), "owner order");
        for (int slot = -128; slot < 128; ++slot) {
            const auto choice = std::int8_t(slot);
            const auto actual = personal_schedule(owner, choice);
            require(actual.index == 7 + 10 * int(i) + (slot >= 0 && slot < 10 ? slot : 1), "personal schedule choice");
            require(unfit(choice) == (slot == 2), "resting stage");
            require(recovery_schedule(owner).index == 8 + 10 * int(i), "personal recovery slot");
        }
    }
    Coaching crew;
    for (auto value : {0, 14, 0, -4, 20}) crew.include(std::int8_t(value));
    require(crew.contributors == 3 && crew.total == 30, "zero ratings contributed");
    static_assert(Coaching::rating(-1) == 50 && Coaching::rating(51) == 51);
    static_assert(assigned_score(-1) == 1 && assigned_score(21) == 20);
    static_assert(paired_score(10, 1, true) == 15 && paired_score(-10, 3, false) == -3);
    static_assert(combined_score(-10, 1, 1) == -2);
}

void calendar_and_packing() {
    static_assert(following_week(65535) == 0 && since(1, 65535, 0).attributes() == 2);
    static_assert(!since(5, 5, 0).due() && since(5, 5, -1).due());
    for (int i = -32768; i <= 32767; ++i) {
        require(day_remainder(std::int16_t(i)) == i - i / 7 * 7, "signed day");
        for (int forced : {0, 1, -1}) {
            const auto gap = since(17, std::uint16_t(17 - i), std::int16_t(forced));
            const auto weeks = std::min<unsigned>(std::uint16_t(i), 30);
            require(gap.attributes() == weeks && gap.positions() == (forced ? 1 : weeks) && gap.due() == (forced || i),
                    "training backlog");
        }
    }
    for (int i = 0; i < 256; ++i) {
        const auto packed = std::uint8_t(i);
        const auto value = std::int8_t(i);
        require(upper_limit(value) == value / 3 && lower_limit(value) == value / 3 - 6, "signed adjustment limits");
        require(personal(packed) == bool(i & 4) && has_positions(packed) == bool(i & 8), "assignment flags");
        require(clear_positions(mark_positions(packed)) == (i & 247) &&
                    clear_assignment_flag(mark_personal(packed)) == (i & 251),
                "unrelated flags changed");
        for (bool high : {false, true})
            for (int delta = -128; delta <= 127; ++delta) {
                const auto next = replace_change(packed, high, delta);
                const int low = delta & 15;
                require(change(next, high) == (low >= 8 ? low - 16 : low) &&
                            change(packed, !high) == change(next, !high),
                        "signed nibble or neighbor");
            }
    }
    static_assert(Adjustment{-1, 2}.levels() == 0 && Adjustment{-2, 1}.levels() == 1);
    static_assert(Adjustment{7, 1}.levels() == 1 && Adjustment{-8, -1}.levels() == 0);
    static_assert(scale(Scale::rating).apply(1, -3) == 1 && scale(Scale::rating).apply(20, 1) == 20);
    static_assert(scale(Scale::underlying).apply(-120, -1) == -125 && scale(Scale::underlying).apply(123, 1) == 125);
}

struct Trials {
    std::string visits;
    bool first = true, second = true;
    int ceiling = 5, floor = -5;
    bool improving(int limit) {
        visits += "I" + std::to_string(limit);
        return first;
    }
    bool below_ceiling(int level) {
        visits += "C";
        return level < ceiling;
    }
    bool improve(int) {
        visits += "+";
        return second;
    }
    bool declining(int limit) {
        visits += "D" + std::to_string(limit);
        return true;
    }
    bool above_floor(int level) {
        visits += "F";
        return level > floor;
    }
    bool decline(int) {
        visits += "-";
        return second;
    }
};

void weekly_draws() {
    static_assert(participation(18, 4) == 0 && participation(19, 4) == 2 && participation(19, 1) == 4);
    static_assert(effective_load(training_load(-128), 0) == 0 && effective_load(training_load(127), 0) == 200);
    static_assert(change_bound(128) == 270);
    const auto trial = [](int load, int level, bool first, bool second, int result, std::string_view visits) {
        Trials draws{{}, first, second};
        const auto actual = WeeklyChange{load, std::int8_t(level)}.evaluate(draws);
        require(actual == result && draws.visits == visits, "weekly trial order");
    };
    trial(0, 0, true, true, -1, "D60F-");
    trial(100, -7, true, true, 0, "D160");
    trial(100, -5, true, true, 0, "D160F");
    trial(100, -4, true, true, -1, "D160F-");
    trial(101, 0, true, true, 1, "I109C+");
    trial(101, 0, true, false, 0, "I109C+");
    trial(101, 5, true, true, -1, "I109CD161F-");
    trial(109, 0, false, true, -1, "I101D169F-");
    trial(110, 0, false, true, 0, "I100");
    trial(200, 5, true, true, 0, "I10C");
    trial(200, 4, true, true, 1, "I10C+");
}

struct Review {
    int skill, difficulty, attitude;
    bool hard, healthy;
    std::string log;
    int aptitude() {
        log += 'A';
        return skill;
    }
    std::int8_t progress() {
        log += 'P';
        return std::int8_t(difficulty);
    }
    bool difficult(std::int8_t) {
        log += 'D';
        return hard;
    }
    bool low_aptitude(std::int8_t) {
        log += 'L';
        return true;
    }
    std::int8_t trait() {
        log += 'T';
        return std::int8_t(attitude);
    }
    bool unwilling(std::int8_t) {
        log += 'U';
        return true;
    }
    bool fit() {
        log += 'F';
        return healthy;
    }
};

void positions_and_review() {
    static_assert(positions.target(0x6283) == 0x2003 && sides.target(0x6283) == 0x4280);
    static_assert(!positions.can_add(0x2000) && !sides.can_add(0x4000));
    static_assert(change_direction(false, 1) && !change_direction(false, 0) && change_direction(true, -1));
    static_assert(!developed(50) && developed(51) && inactive(0));
    static_assert(aptitude(1) == Aptitude::goalkeeper && aptitude(3) == Aptitude::invalid);
    static_assert(ratings(-1, 0, 0, 0).mean() == 0 && ratings(-6, 0, 0, 0, 0).mean() == -1);
    static_assert(affinity(32, 64 | 16).contributing_position == 64 && affinity(16, 8).points == 130);
    static_assert(age_band(16).bonus == 50 && age_band(22).bonus == -20 && age_band(23).bonus == -60);
    static_assert(starting_progress(150, 10).learning == 7 && starting_progress(151, 10).learning == 5);
    static_assert(starting_progress(20, 10).forgetting == -5 && starting_progress(21, 10).forgetting == -7);
    static_assert(review_adjustment(-96) == -100 && review_adjustment(106) == 100 && review_adjustment(0) == -5);
    static_assert(key_difference(0, 1) == 0xffffffffu && !proficiency(3) && !proficiency(256));
    Proficiencies available{2, 1};
    require(available.update(Kind::position, 15) == 20 && available.update(Kind::position, 14) == 1 &&
                !available.update(Kind::position, 14) && !available.update(Kind::side, 14),
            "lost the final position or side");
    const auto check = [](Review plan, bool expected, std::string_view log) {
        require(should_review(plan) == expected && plan.log == log, "contract review order");
    };
    check({12, 50, 14, true, true, {}}, false, "AP");
    check({11, 50, 15, true, true, {}}, false, "APLT");
    check({12, 51, 14, false, true, {}}, false, "APD");
    check({11, 51, 14, false, true, {}}, true, "APDLTUF");
    check({11, 51, 14, true, false, {}}, false, "APDTUF");
    check({12, 51, 14, true, true, {}}, true, "APDTUF");
}

void storage() {
    using namespace archive;
    static_assert(week.bytes() == 2 && schedules.bytes() == 25384 && capacity.bytes() == 4 && coaches.bytes() == 1152);
    static_assert(rows(0x20000001).bytes() == 8 && rows(0x20000001).count == 0x20000001);
}
} // namespace

int main() try {
    roster();
    calendar_and_packing();
    weekly_draws();
    positions_and_review();
    storage();
    std::cout << "Training schedules, signed adjustments, weekly draws, position reviews and archive layout passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
