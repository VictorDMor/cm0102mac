#pragma once
#include "selection.hpp"

namespace cm::engine::squad_manager {
enum class Phase : std::int8_t { opening = 1, additions = 2, revision = 3 };
constexpr bool counts_for_notice(std::uint8_t status) {
    return status && !(status & (excluded | unavailable));
}
constexpr bool needs_notice(Phase phase, int count) {
    return count != full_squad || phase == Phase::revision;
}
constexpr int notice_limit(Phase phase, int count) {
    return phase == Phase::revision ? std::min(full_squad, count + replacements) : full_squad;
}
enum class Vacancies { none, one, several };
constexpr Vacancies vacancies(int count) {
    // An overfilled list takes the same wording as several vacancies.
    const auto open = std::min(replacements, full_squad - count);
    return open == 0 ? Vacancies::none : open == 1 ? Vacancies::one : Vacancies::several;
}
enum class Additions { one, continuing, initial };
constexpr Additions additions(int limit, int count) {
    if (limit - count == 1) return Additions::one;
    return count ? Additions::continuing : Additions::initial;
}
enum class Detail { zero, one, continuing, initial, empty };
constexpr Detail detail(int change, int count) {
    if (change == 0) return Detail::zero;
    if (change == 1) return Detail::one;
    if (change < 0) return Detail::empty;
    return count ? Detail::continuing : Detail::initial;
}
} // namespace cm::engine::squad_manager
