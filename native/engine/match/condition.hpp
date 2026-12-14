#pragma once

namespace cm::engine::match {

// Each threshold is strict. The binding supplies a fresh comparison only
// when needed, since condition and the thresholds can both be observed.
enum class ConditionLimit { upper, middle, lower };
enum class WorkCost { maximum, high, reduced, minimum };

[[nodiscard]] constexpr WorkCost work_cost(const auto& above) {
    if (above(ConditionLimit::upper)) return WorkCost::maximum;
    if (above(ConditionLimit::middle)) return WorkCost::high;
    if (above(ConditionLimit::lower)) return WorkCost::reduced;
    return WorkCost::minimum;
}

}  // namespace cm::engine::match
