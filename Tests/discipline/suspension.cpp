#include "suspension.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace {
using namespace cm::engine::discipline;
using cm::calendar::Date;

// Independent record with a write log. Clearing the real record would hide
// the difference between writing zero and leaving a negative result.
struct Ban {
    std::int8_t limit = 0, count = 0;
    std::int16_t duration = 0;
    unsigned writes = 0;
    int first = 0;

    constexpr std::int8_t matches() const { return limit; }
    constexpr std::int8_t served() const { return count; }
    constexpr std::int16_t days() const { return duration; }
    constexpr void note(int value) { if (writes++ == 0) first = value; }
    constexpr void set_matches(std::int8_t value) { note(value); limit = value; }
    constexpr void set_served(std::int8_t value) { note(value); count = value; }
    constexpr void set_days(std::int16_t value) { note(value); duration = value; }
};

void require(bool ok, const char* label, int a = 0, int b = 0) {
    if (ok) return;
    std::fprintf(stderr, "%s (%d, %d)\n", label, a, b);
    std::exit(1);
}

void dates() {
    const Date today{0, 2002};
    for (const auto& [start, future] : std::array<std::pair<Date, bool>, 7>{{
             {{365, 2001}, false}, {{0, 2002}, false}, {{1, 2002}, true}, {{-1, 2002}, false},
             {{-32768, 2003}, true}, {{32767, 0}, false}, {{0, 65535}, true}}}) {
        require(pending(today, start) == future && days_completed(today, start) != future, "expiry", start.day, start.year);
        for (const bool counted : {false, true}) {
            Ban ban{1};
            const bool expected = counted && !future;
            require(serve_match(ban, today, start, counted) == expected && ban.writes == unsigned(expected) &&
                    ban.count == int(expected), "start and eligibility", start.day, start.year);
        }
    }
}

// Model the signed fields with explicit modular arithmetic, independently
// of the casts used by the rule and its caller.
constexpr int signed_byte(int value) { return (value + 384) % 256 - 128; }

void matches() {
    constexpr Date today{123, 2001};
    for (int limit = -128; limit <= 127; ++limit) {
        if (limit == -1) continue;  // day-based
        for (int count = -128; count <= 127; ++count) {
            Ban ban{std::int8_t(limit), std::int8_t(count)};
            const auto next = signed_byte(count + 1);
            require(serve_match(ban, today, today, true) == (limit == next) && ban.count == next &&
                    ban.writes == 1, "match served", limit, count);

            Ban reduced{std::int8_t(limit), std::int8_t(count)};
            const auto remaining = signed_byte(limit - 1);
            const auto expected = remaining <= count ? Reduction::default_exhausted : Reduction::active;
            require(reduce_matches(reduced, std::nullopt, true, 1) == expected && reduced.writes == 1 &&
                    reduced.limit == remaining, "default match reduction", limit, count);

            if (count == -1) continue;  // an omitted amount
            Ban specific{std::int8_t(limit), 5};
            const auto value = signed_byte(limit - count);
            const auto result = reduce_matches(specific, std::int8_t(count), false, 6);
            require(result == (value < 0 ? Reduction::specified_exhausted : Reduction::active) &&
                    specific.first == value && specific.writes == (value < 0 ? 2u : 1u) &&
                    specific.limit == (value < 0 ? 0 : value), "specific match reduction", limit, count);

            Ban held{std::int8_t(limit), 3, 50};
            merge_ban(held, Ban{std::int8_t(count), 0, 6});
            require(held.limit == signed_byte(limit + count) && held.duration == 50 && held.writes == 1,
                    "merged matches", limit, count);
        }
    }
    Ban cancelled{2, 1};
    require(reduce_matches(cancelled, std::nullopt, false, 3) == Reduction::cancelled &&
            !cancelled.writes, "uncounted default");
}

void days() {
    for (const int from : {-32768, -1, 0, 1, 5, 32767}) {
        for (const int amount : {-32768, -1, 0, 1, 5, 7, 32767}) {
            const int left = (from - amount + 98304) % 65536 - 32768;
            for (const bool counted : {false, true}) for (const bool specified : {false, true}) {
                Ban ban{-1, 0, std::int16_t(from)};
                const auto result = reduce_days(ban, std::int16_t(amount), counted, specified);
                if (!counted && !specified) {
                    require(result == Reduction::cancelled && !ban.writes, "uncounted days", from, amount);
                    continue;
                }
                const auto expected = left > 0 ? Reduction::active :
                                      specified ? Reduction::specified_exhausted : Reduction::default_exhausted;
                const bool clamp = specified && left <= 0;
                require(result == expected && ban.first == left && ban.duration == (clamp ? 0 : left) &&
                        ban.writes == (clamp ? 2u : 1u), "days reduction", from, amount);
            }
        }
    }
    for (const auto& [old_limit, new_limit] : {std::pair{-1, -1}, {-1, 3}, {3, -1}}) {
        Ban held{std::int8_t(old_limit), 1, 32767};
        merge_ban(held, Ban{std::int8_t(new_limit), 0, 1});
        require(held.duration == -32768 && held.limit == old_limit && held.writes == 1, "day merge");
    }
}
}

int main() {
    dates();
    matches();
    days();
}
