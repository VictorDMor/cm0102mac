#pragma once
#include <utility>
namespace cm::engine::key_nation {
// When the period straddles New Year both boundary days are excluded.
// Within a single year both endpoints count.
enum class Period { late, early, between, before, after, inside };
constexpr Period period(int first, int last, int today) {
    using enum Period;
    if (first > last) {
        if (today > first) return late;
        if (today < last) return early;
        return between;
    }
    if (today < first) return before;
    if (today > last) return after;
    return inside;
}
struct Window {
    int first_year, last_year;
    bool active;
    constexpr bool operator==(const Window&) const = default;
};
constexpr Window window(Period p) {
    using enum Period;
    switch (p) {
    case late:
        return {0, 1, true};
    case early:
        return {-1, 0, true};
    case after:
        return {1, 1, true};
    case inside:
        return {0, 0, true};
    case between:
    case before:
        return {0, 0, false};
    }
    std::unreachable();
}
} // namespace cm::engine::key_nation
