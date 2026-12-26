#pragma once
#include "call.hpp"

namespace cm::aot::officials_manager {
// A competition id equal to the recorded limit is accepted. Check the
// left side first, even when both ids are invalid.
inline void compare_competitions(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::compare_competitions, dispatch);
    auto& c = call.cpu;
    const auto finish = [&](Word value) {
        c.set(3, value);
        c.finish();
    };
    const Signed left = c.i32(c.r(3) + 12);
    c.set(5, left);
    const Signed right = c.i32(c.r(4) + 12);
    c.set(6, right);
    c.compare(0, left, 0);
    if (left < 0) return finish(1);
    c.set(3, c.toc(slot::last_competition));
    const Signed limit = c.i32(c.r(3));
    c.set(0, limit);
    c.compare(0, left, limit);
    if (left > limit) return finish(1);
    c.compare(0, right, 0);
    if (right < 0) return finish(-1);
    c.compare(0, right, limit);
    if (right > limit) return finish(-1);

    constexpr Word stride = 108, key = 24;
    c.set(4, c.toc(slot::competitions));
    c.set(3, Word(left) * stride);
    c.set(4, c.u32(c.r(4)));
    c.set({{0, Word(right) * stride}, {4, c.r(4) + key}});
    const Signed a = c.i16(c.r(4) + c.r(3));
    c.set(3, a);
    const Signed b = c.i16(c.r(4) + c.r(0));
    c.set(0, b);
    c.compare(0, a, b);
    finish(a == b ? Word(left) - Word(right) : Word(a - b));
}

// The two official sorts keep nations in the same order. Only the
// ranking within each nation and its tie-breaker are reversed.
template <rules::Order order> void compare_officials(State& s, SemanticDependencyDispatch* dispatch) {
    constexpr bool ascending = order == rules::Order::ascending;
    Call call(s, ascending ? entry::compare_ascending : entry::compare_descending, dispatch);
    auto& c = call.cpu;
    const Official left{c.r(3)}, right{c.r(4)};
    c.set(6, c.u32(left.nation()));
    c.set(5, c.u32(right.nation()));
    const Signed nation = c.i32(c.r(6) + 104);
    c.set(6, nation);
    const Signed other = c.i32(c.r(5) + 104);
    c.set(0, other);
    c.compare(0, nation, other);
    if (nation != other) {
        c.set(3, Word(nation) - Word(other));
        return c.finish();
    }

    const auto a = c.i8(left.category());
    c.set(5, std::uint8_t(a));
    const auto b = c.i8(right.category());
    c.set({{0, std::uint8_t(b)}, {6, Word(a)}});
    const rules::Ranking first{c.i16(left.ability()), a};
    c.set({{7, Word(first.ability)}, {0, Word(b)}});
    const rules::Ranking second{c.i16(right.ability()), b};
    c.set({{6, Word(first.score())}, {5, Word(first.key())}, {0, Word(second.key())}});
    c.compare(0, first.key(), second.key());
    if (first.key() != second.key()) {
        c.set(3, rules::difference(order, first.key(), second.key()));
    } else if constexpr (ascending) {
        c.set(4, c.u32(right.id()));
        c.set(0, c.u32(left.id()));
        c.set(3, rules::difference(order, c.r(0), c.r(4)));
    } else {
        c.set(3, c.u32(left.id()));
        c.set(0, c.u32(right.id()));
        c.set(3, rules::difference(order, c.r(3), c.r(0)));
    }
    c.finish();
}
inline constexpr auto compare_ascending = compare_officials<rules::Order::ascending>;
inline constexpr auto compare_descending = compare_officials<rules::Order::descending>;
} // namespace cm::aot::officials_manager
