#include "fixture_filter/rules.hpp"
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cm::engine::fixture_filter;

void check(bool value) {
    if (!value) throw std::runtime_error("Fixture classification");
}

void cups() {
    for (std::int32_t count = 127; count <= 4096; ++count) {
        const auto cups = FriendlyCups::for_count(count);
        check(!cups.contains({-1}));
        check(!cups.contains({count - 128}));
        check(cups.contains({count - 127}));
        check(cups.contains({count}));
    }
    check(FriendlyCups::for_count(0).contains({-127}));
    check(!FriendlyCups::for_count(0).contains({-128}));
    check(FriendlyCups::for_count(0x8000007f).contains({INT32_MIN}));
    check(!FriendlyCups::for_count(0x8000007e).contains({INT32_MAX - 1}));
}

void selection() {
    using enum Competition;
    constexpr std::array all{international_b, reserves, international_u21, spanish_lower, french_cfa, french_lower};
    constexpr std::array daily{reserves, french_cfa, french_lower};
    // Include aliases. More than one role can point to the same number.
    for (unsigned mask = 0; mask != 64; ++mask) {
        unsigned n = 0;
        const auto found = [&](Competition role) {
            check(role == all.at(n));
            return (mask & (1u << n++)) != 0;
        };
        check(excluded_from_statistics(found) == (mask != 0));
        unsigned expected = 1;
        while (expected < all.size() && !(mask & (1u << (expected - 1)))) ++expected;
        check(n == expected);
        n = 0;
        const bool included = daily_candidate([&](Competition role) {
            check(role == daily.at(n++));
            return (mask & (role == reserves ? 2 : role == french_cfa ? 16 : 32)) != 0;
        });
        check(included == bool(mask & 50));
        check(n == (mask & 2 ? 1u : mask & 16 ? 2u : 3u));
    }
}
} // namespace

int main() try {
    cups();
    selection();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
