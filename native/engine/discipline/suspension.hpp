#pragma once

#include "../../calendar.hpp"
#include <cstdint>
#include <optional>

namespace cm::engine::discipline {

// The counter view reads the current value on each call. A write wraps at the
// field width before any subsequent decision, including the comparison with zero.
inline constexpr std::int8_t by_days = -1;

constexpr void merge_ban(auto& held, const auto& incoming) {
    if (held.matches() != by_days && incoming.matches() != by_days)
        held.set_matches(std::int8_t(held.matches() + incoming.matches()));
    else
        held.set_days(std::int16_t(held.days() + incoming.days()));
}

[[nodiscard]] constexpr bool pending(calendar::Date today, calendar::Date start) noexcept {
    return calendar::is_before(today, start);
}

[[nodiscard]] constexpr bool days_completed(calendar::Date today, calendar::Date end) noexcept {
    return !calendar::is_before(today, end);
}

// Only reaching the limit on this match completes the ban. Passing a
// previously reached limit does not have the same effect.
[[nodiscard]] constexpr bool serve_match(auto& ban, calendar::Date today, calendar::Date start, bool counted) {
    if (pending(today, start) || !counted) return false;
    ban.set_served(std::int8_t(ban.served() + 1));
    return ban.matches() == ban.served();
}

enum class Reduction { active, cancelled, default_exhausted, specified_exhausted };

[[nodiscard]] constexpr Reduction reduce_days(auto& ban, std::int16_t days, bool counted, bool specified) {
    if (!specified && !counted) return Reduction::cancelled;
    ban.set_days(std::int16_t(ban.days() - days));
    if (ban.days() > 0) return Reduction::active;
    if (!specified) return Reduction::default_exhausted;
    ban.set_days(0);
    return Reduction::specified_exhausted;
}

// A specific reduction leaves a zero limit in force. The default reduction
// instead clears a ban as soon as the new limit reaches the number served.
[[nodiscard]] constexpr Reduction reduce_matches(auto& ban, std::optional<std::int8_t> specified,
                                                 bool counted, std::int8_t default_matches) {
    if (!specified && !counted) return Reduction::cancelled;
    ban.set_matches(std::int8_t(ban.matches() - specified.value_or(default_matches)));
    const auto limit = ban.matches();
    if (!specified) return limit > ban.served() ? Reduction::active : Reduction::default_exhausted;
    if (limit >= 0) return Reduction::active;
    ban.set_matches(0);
    return Reduction::specified_exhausted;
}

} // namespace cm::engine::discipline
