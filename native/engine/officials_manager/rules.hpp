#pragma once
#include <cstdint>

namespace cm::engine::officials_manager {
struct Date {
    std::int16_t day;
    std::uint16_t year;
};

constexpr std::int8_t age_on(Date birth, Date today) {
    return std::int8_t(int(today.year) - birth.year - (birth.day > today.day));
}

constexpr std::uint8_t last_grade(std::uint8_t stored) { return stored == 0xff ? 7 : stored; }
constexpr std::uint8_t missing_official_grade = 6;

constexpr int grade_band(std::int8_t rating) {
    if (rating > 18) return 1;
    if (rating > 12) return 2;
    return rating > 5 ? 3 : 4;
}

constexpr bool eligible_kind(std::int8_t kind) { return kind != 4 && kind != 2; }

// The size query caps at 100 before narrowing, even for malformed rows.
// The record copy uses the full count.
constexpr std::int16_t visible_count(std::int32_t count) {
    return count > 100 ? 100 : std::int16_t(count);
}

// Official attributes are derived from the signed sum of a pool word
// and the current salt. A negative sum keeps its signed remainder.
struct Trait {
    int range, start;
    constexpr int value(std::uint32_t sample) const {
        return start + std::int32_t(sample) % range;
    }
};
constexpr Trait ability{80, 1}, reputation{80, 40}, lower{10, 5}, upper{10, 7},
                birth_year{10, 1960}, birth_day{300, 1};

// The database can leave attributes unset. Only the missing fields
// consume a sample. The two thresholds select one of three ranges.
struct Distribution {
    int low, high;
    Trait bottom, middle, top;
    constexpr int band(int reputation) const {
        if (reputation > high) return 2;
        return reputation > low ? 1 : 0;
    }
    constexpr Trait select(int band) const {
        return band == 2 ? top : band == 1 ? middle : bottom;
    }
};
constexpr Distribution profile[] = {
    {100, 100, lower, lower, {12, 7}},
    {80, 120, lower, {15, 5}, {14, 7}},
    {80, 120, lower, {15, 5}, {11, 10}},
    {80, 80, {20, 1}, {20, 1}, {15, 6}},
    {80, 120, upper, {15, 5}, {10, 11}},
    {80, 120, {15, 6}, {14, 7}, {13, 8}},
};

constexpr bool valid(int value, int ceiling) { return value > 0 && value <= ceiling; }
constexpr bool before(Date value, Date cutoff) {
    return value.year == cutoff.year ? value.day < cutoff.day : value.year < cutoff.year;
}
constexpr Trait final_trait(int percentile) { return percentile ? Trait{10, 11} : lower; }

// The international pool excludes the two participating nations if
// possible. A full cycle falls back to the nation drawn first.
constexpr bool requires_neutral(int kind) { return kind == 2 || kind == 4; }

struct Range {
    std::uint32_t first, count;
    constexpr std::uint32_t end() const { return first + count; }
    constexpr std::uint32_t next(std::uint32_t id) const {
        return std::int32_t(id + 1) < std::int32_t(end()) ? id + 1 : first;
    }
    // Only the initial draw excludes the last row. It is still
    // available when walking forward from a busy official.
    constexpr std::uint32_t draw_limit() const { return count - 1; }
};

// The two paths generate the same kind of replacement. The younger
// cohort takes one extra draw before name selection.
enum class Turnover { keep, sample, replace };
constexpr Turnover turnover(int age) {
    return age > 45 ? Turnover::replace : age > 40 ? Turnover::sample : Turnover::keep;
}
constexpr bool sampled_retirement(std::uint32_t sum) { return std::int32_t(sum) % 3 == 0; }
constexpr bool split_rating(std::uint32_t sum) { return std::int32_t(sum) % 10 == 0; }
constexpr Trait replacement_rating{16, 5}, partial_rating{11, 0}, year_offset{5, -27}, day_offset{340, 0};

// The first nationality starts with its first row. A change of nation
// consumes one row to restart the counter, leaving its zero mask intact.
constexpr bool keep_official(std::int32_t position, bool large_pool) {
    return position <= (large_pool ? 60 : 5);
}
constexpr int competition_target(std::int16_t teams) { return 10 + teams / 2; }
constexpr int small_pool_target(std::int16_t rating) { return rating < 5 ? rating : 5; }

struct Ranking {
    int ability;
    int category;
    // Compare after narrowing. Ties in this key are decided by record id.
    constexpr int score() const { return ability + 50 * category; }
    constexpr std::int16_t key() const { return std::int16_t(score()); }
};

enum class Order { ascending, descending };
constexpr std::uint32_t difference(Order order, std::uint32_t left, std::uint32_t right) {
    return order == Order::ascending ? left - right : right - left;
}
} // namespace cm::engine::officials_manager
