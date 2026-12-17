#pragma once
#include <cstdint>

namespace cm::engine::records {
// A result is always relative to the club whose record is being updated.
// Keep the signed bytes, including the unplayed score, in the comparison.
struct Score {
    std::int8_t scored, conceded;
    constexpr int margin() const { return scored - conceded; }
    constexpr int total() const { return scored + conceded; }
    constexpr bool won() const { return scored > conceded; }
    constexpr bool level() const { return scored == conceded; }
    constexpr bool beats(Score held) const {
        return won() && (margin() > held.margin() || (margin() == held.margin() && scored > held.scored));
    }
    constexpr int result_code() const {
        if (won()) return 3;
        if (!level()) return -3;
        return scored > 0 ? 2 : 1;
    }
};
// The most-goals test first pairs the candidate's goals for with the
// holder's goals against. A zero sum skips both remaining fields.
constexpr bool compare_totals(std::int8_t candidate_for, std::int8_t held_against) {
    return candidate_for + held_against != 0;
}
enum class Side { home, away };
struct MatchPerspective {
    Side side;
    constexpr int team() const { return side == Side::home ? 0 : 1; }
    constexpr int opponent() const { return 1 - team(); }
    constexpr bool use_alternate(std::int8_t goals) const { return goals >= 0; }
};
} // namespace cm::engine::records
