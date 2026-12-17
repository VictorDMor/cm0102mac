#pragma once

namespace cm::engine::virtual_staff {
// Test the live club and league IDs in priority order. Some of the
// remaining lookups may be unavailable after the first matching ID.
constexpr bool eligible(bool has_nation, auto matches_excluded_club) {
    return has_nation && !matches_excluded_club(0u) && !matches_excluded_club(1u);
}
constexpr bool additional_league(bool domestic, auto has_league, auto matches_excluded_league) {
    if (!domestic || !has_league()) return false;
    for (unsigned i = 0; i < 5; ++i)
        if (matches_excluded_league(i)) return false;
    return true;
}
} // namespace cm::engine::virtual_staff
