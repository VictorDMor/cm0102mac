#pragma once
#include "table.hpp"
namespace cm::engine::key_nation {
// Only names strictly above the pivot start the second group. National
// name initials are signed bytes, including letters with the top bit set.
inline constexpr int single_group_limit = 16;
constexpr int group_count(std::int8_t n) {
    return 1 + (n > single_group_limit);
}
constexpr int initial_group(std::int8_t first, std::int8_t pivot) {
    return first > pivot;
}
constexpr int pivot_rank(std::int8_t n) {
    return (int(n) + 1) / 2;
}
constexpr int label_initial(std::int8_t pivot, bool second) {
    return int(pivot) + second;
}
} // namespace cm::engine::key_nation
