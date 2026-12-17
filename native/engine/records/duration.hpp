#pragma once
#include <cstdint>

namespace cm::engine::records {
enum class Venue : std::int8_t { home = 1, away, neutral };
constexpr bool known(Venue value) {
    return value == Venue::home || value == Venue::away || value == Venue::neutral;
}
enum class Wording { numeric, approximate };
enum class Phrase {
    empty,
    day,
    days,
    weeks,
    month,
    months,
    one_day,
    few_days,
    about_week,
    about_ten_days,
    about_weeks,
    about_month,
    about_months,
    about_year,
    eighteen_months,
    two_years,
    about_years
};
struct Duration {
    Phrase phrase;
    int number = 0;
};

// These are the game's display intervals. They never decide when a
// suspension or an injury ends. Numeric and approximate months round
// differently, even at 60 days.
constexpr Duration describe(int days, Wording wording) {
    if (days < 1) return {Phrase::empty};
    if (wording == Wording::numeric) {
        if (days == 1) return {Phrase::day};
        if (days < 14) return {Phrase::days, days};
        if (days < 43) return {Phrase::weeks, days / 7};
        const int count = (days - 15) / 30 + 1;
        return {count == 1 ? Phrase::month : Phrase::months, count};
    }
    if (days == 1) return {Phrase::one_day};
    if (days < 6) return {Phrase::few_days};
    if (days < 9) return {Phrase::about_week};
    if (days < 14) return {Phrase::about_ten_days};
    if (days < 28) return {Phrase::about_weeks, days / 7};
    if (days < 40) return {Phrase::about_month};
    if (days < 365) return {Phrase::about_months, days / 30 + 1};
    if (days < 450) return {Phrase::about_year};
    if (days < 630) return {Phrase::eighteen_months};
    if (days < 910) return {Phrase::two_years};
    return {Phrase::about_years, days / 365};
}
} // namespace cm::engine::records
