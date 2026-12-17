#pragma once
#include <cstdint>
namespace cm::engine::key_nation {
struct Key {
    std::int8_t index;
    bool nation, region;
    constexpr bool vacant() const { return !nation && !region; }
};
enum class Order { first, last, equal, compare_regions, compare_nations };
// Empty slots sort before all named rows. Only the first three have a
// defined order among themselves. Do not break other ties by row index.
constexpr Order order(Key a, Key b) {
    using enum Order;
    if (a.vacant() != b.vacant()) return a.vacant() ? first : last;
    if (a.vacant()) {
        if (a.index >= 0 && a.index <= 2 && b.index >= 0 && b.index <= 2 && a.index != b.index)
            return a.index < b.index ? first : last;
        return equal;
    }
    if (a.region != b.region) return a.region ? first : last;
    return a.region ? compare_regions : compare_nations;
}
} // namespace cm::engine::key_nation
