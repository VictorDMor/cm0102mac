#pragma once
#include "engine/fixture_filter/rules.hpp"
#include "guest_abi.hpp"
#include "semantic_dependency_dispatch.hpp"
#include <utility>

namespace cm::aot::fixture_filter {
namespace rules = cm::engine::fixture_filter;
using Word = std::uint32_t;

inline void friendly(State& s, SemanticDependencyDispatch*) {
    GuestNativeScope scope(s, 0x10494d20);
    guest::Cpu c(s);
    constexpr int record_count = -0x7b64;
    constexpr Word ordinary_friendly = 4;
    c.set(0, c.u32(c.r(3) + ordinary_friendly));
    c.compare_logical(0, c.r(4), c.r(0));
    if (c.r(4) == c.r(0)) {
        c.set(3, 1);
        return c.finish();
    }

    c.set(3, c.toc(record_count));
    c.set(5, c.u32(c.r(4)));
    const auto cups = rules::FriendlyCups::for_count(c.u32(c.r(3)));
    const rules::CompetitionId id{std::int32_t(c.r(5))};
    // Keep CR0 from the pointer test. The signed comparison leaves the
    // word difference, sign extension and carry (one for negative ids).
    c.set(0, c.r(5) - Word(cups.first.value));
    c.set(4, id.value < 0 ? ~Word{} : 0);
    s.wr<1>(guest::reg::xer_ca, id.value < 0);
    c.set(3, cups.contains(id));
    c.finish();
}

constexpr int slot(rules::Competition competition) {
    using enum rules::Competition;
    switch (competition) {
    case international_b:
        return -0x6940;
    case reserves:
        return -0x7aa8;
    case international_u21:
        return -0x6944;
    case spanish_lower:
        return -0x6888;
    case french_cfa:
        return -0x67bc;
    case french_lower:
        return -0x6734;
    }
    std::unreachable();
}

inline void classify(State& s, Word entry, auto select) {
    GuestNativeScope scope(s, entry);
    guest::Cpu c(s);
    c.compare_logical(0, c.r(4), 0);
    bool first = true;
    // Keep each rule's constant slot at its call site, including all six
    // statistics comparisons. Reads and register updates remain live.
    const auto matches = [&] [[gnu::always_inline]] (rules::Competition competition) {
        // Resolve the first cell before touching the record. Later cells
        // are live, but the record id is read only once.
        c.set(3, c.toc(slot(competition)));
        if (first) {
            c.set(4, c.u32(c.r(4)));
            first = false;
        }
        c.set(0, c.u32(c.r(3)));
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
        return c.r(4) == c.r(0);
    };
    c.set(3, c.r(4) && select(matches));
    c.finish();
}

inline void daily(State& s, SemanticDependencyDispatch*) {
    classify(s, 0x104aba30, [](auto& is) { return rules::daily_candidate(is); });
}
inline void statistics(State& s, SemanticDependencyDispatch*) {
    classify(s, 0x104abf40, [](auto& is) { return rules::excluded_from_statistics(is); });
}
} // namespace cm::aot::fixture_filter
