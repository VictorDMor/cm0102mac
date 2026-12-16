#include "condition.hpp"
#include "random/draw.hpp"
#include "tendencies.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
using namespace cm::engine::match;
using namespace cm::engine::match::tendencies;

void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

void draws() {
    namespace draw = cm::engine::random;
    constexpr std::array sums{0u, 1u, 65534u, 65535u, 65536u, 131070u, 0x7fffffffu, 0x80000000u, 0xffffffffu};
    for (int limit = -65535; limit <= 65535; ++limit) {
        require(!draw::scaled(limit), "small draw bound");
        for (auto bits : sums) {
            const std::int64_t sum = std::int32_t(bits);
            const auto rem = limit == 0 ? 0 : sum - sum / limit * limit;
            require(draw::bounded(bits, limit) == (limit < 0 ? -rem : rem), "signed draw remainder");
        }
    }
    for (const auto bits : sums) {
        const std::int64_t sum = std::int32_t(bits);
        require(draw::residue(bits) == sum - sum / 65535 * 65535, "scaled residue");
    }
    for (auto limit : {INT32_MIN, -65537, -65536, 65536, 65537, 429496730, INT32_MAX}) {
        require(draw::scaled(limit), "scaled draw bound");
        const auto bound = draw::correction_limit(limit);
        require(bound == std::int32_t(std::int64_t(limit) * 10) / 65535 && !draw::scaled(bound), "one correction");
    }
    require(draw::correction_limit(INT32_MIN) == 0 && draw::correction_limit(429496730) == 0, "tenfold wrap");
    require(draw::corrected(65536, 65535, 10) == 65535, "positive cap");
    require(draw::corrected(-65536, 0, 0) == -65537, "negative cap");
    require(draw::corrected(INT32_MIN, 0x7fffffffu, 5) == INT32_MIN, "sum and cap wrap");
    require(draw::corrected(65536, 32, -14) == 32 && draw::corrected(65536, 32, -15) == 31,
            "signed correction truncates toward zero");
}

void condition() {
    for (unsigned comparisons = 0; comparisons < 8; ++comparisons) {
        unsigned n = 0;
        const auto cost = work_cost([&](ConditionLimit limit) {
            require(unsigned(limit) == n, "condition test order");
            return comparisons & (1u << n++);
        });
        const auto expected = (comparisons & 1) ? WorkCost::maximum : (comparisons & 2) ? WorkCost::high
                            : (comparisons & 4) ? WorkCost::reduced : WorkCost::minimum;
        require(cost == expected && n == (comparisons & 1 ? 1u : comparisons & 2 ? 2u : 3u), "work band");
    }
}

void bands() {
    for (int value = -128; value < 128; ++value) {
        const auto sample = [&] { return std::int8_t(value); };
        const unsigned ordinary = value <= 5 ? 95 : value <= 9 ? 98 : value <= 15 ? 100 : 105;
        require(AttributeBands{105, 95, 98}.percent(sample) == ordinary, "ordinary band");
        require(AttributeBands{105, 92}.percent(sample) == (value <= 5 ? 92u : value <= 15 ? 100u : 105u), "two bands");
        require(AttributeBands{105}.percent(sample) == (value <= 15 ? 100u : 105u), "one band");
        require(low_band_last(sample, 110, 6) == (value <= 9 ? 95u : value <= 15 ? 100u : 110u), "late low test");
        require(high_bands_first(sample, 108, 92) == (value <= 5 ? 92u : value <= 10 ? 100u : value <= 15 ? 102u : 108u),
                "two high bands");
        require(pair_percent(sample()) == (value <= 9 ? 90u : value <= 19 ? 98u : value <= 35 ? 100u : 102u), "pair sum");
        const auto top = value <= 65 ? 102u : value <= 75 ? 105u : 108u;
        require(second_percent(sample()) == (value <= 25 ? 92u : value <= 35 ? 98u : value <= 50 ? 100u : top), "second sum");
        require(third_percent(sample()) == (value <= 9 ? 65u : value <= 24 ? 85u : value <= 50 ? 95u : top), "third sum");
    }
    for (const int limit : {5, 6}) {
        std::array values{15, 10, limit - 1};
        unsigned n = 0;
        require(low_band_last([&] { return values.at(n++); }, 102, limit) == 90 && n == 3, "changing low value");
        n = 0;
        require(AttributeBands{105}.percent([&] { return values.at(n++); }) == 100 && n == 1, "unused tests");
    }
}

void roles() {
    constexpr std::array losses{3u, 13u, 13u, 12u, 8u, 11u, 25u, 0u};
    constexpr std::array percents{120u, 90u, 90u, 85u, 95u, 105u, 115u, 100u};
    for (unsigned flags = 0; flags <= 65535; ++flags) {
        unsigned index = 0;
        while (index < 7 && !(flags & (1u << index))) ++index;
        require(contribution_index(flags) == index, "lowest role");
        const auto& contribution = contributions.at(index);
        require(contribution.morale_loss == losses[index] && contribution.morale_percent == percents[index], "morale");
        for (unsigned i = 0; i < 7; ++i) {
            const bool omitted = index == 7 || (index == 0 && (i == 1 || i == 2 || i == 5));
            require((contribution.weights[i] == 0) == omitted, "omitted tendency");
        }
        const auto stat = stat_weights(flags);
        const auto first = (flags & 2) || (flags & 4) ? 1000u : (flags & 8) ? 280u : 100u;
        constexpr std::array second{100u, 125u, 2100u, 2600u, 1000u};
        constexpr std::array third{100u, 150u, 600u, 1100u, 2000u};
        unsigned strongest = 0;
        for (unsigned i = 1; i <= 4; ++i) if (flags & (4u << i)) strongest = i;
        require(stat.first == first && stat.second == second[strongest] && stat.third == third[strongest], "stat priority");
    }
}

void fixtures() {
    for (int first : {2499, 2500}) for (int second : {2499, 2500}) {
        unsigned reads = 0;
        const bool low = low_rated_fixture([&] { return reads++ ? second : first; });
        require(low == (first < 2500 && second < 2500) && reads == (first < 2500 ? 2u : 1u), "first team reread");
    }
    require(rating_gap(-32768, 32767) == 1 && rating_gap(32767, -32768) == -1, "rating wrap");
    for (int gap = -32768; gap <= 32767; ++gap) for (bool guarded : {false, true}) {
        unsigned reads = 0, count = 0;
        const auto guard = [&] { ++reads; return guarded; };
        using Step = std::pair<unsigned, unsigned>;
        std::array<Step, 3> steps{};
        const auto scale = [&](unsigned n, unsigned weight) { steps.at(count++) = {n, weight}; };
        adjust_home(gap, scale);
        if (gap <= -250)
            require(count == 2 && steps[0] == Step{0, 1020} && steps[1] == Step{1, 975}, "home behind");
        else {
            const unsigned factor = gap <= 1000 ? 1010 : 1020;
            require(count == 3 && steps == std::array{Step{1, 1020}, Step{2, factor}, Step{0, factor}}, "home first pass");
        }
        count = 0;
        adjust_guarded_home(gap, guard, scale);
        require(reads == unsigned(gap >= 251) && count == (gap <= 250 ? 0u : guarded ? 1u : 2u), "home guard");
        if (count == 2) require(steps[0] == Step{2, gap <= 750 ? 1010u : 1020u}, "home third");
        if (count) require(steps[count - 1] == Step{0, gap <= 750 ? 1020u : gap <= 1250 ? 1030u : 1050u}, "home first");
        reads = count = 0;
        adjust_away(gap, guard, scale);
        require(reads == unsigned(gap <= -751) && count == (gap >= -750 || guarded ? 0u : 2u), "away guard");
        if (count) require(steps[0] == Step{2, 1020} && steps[1] == Step{0, 1010}, "away order");
    }
}
}  // namespace

int main() {
    draws();
    condition();
    bands();
    roles();
    fixtures();
    std::cout << "ok bounded and scaled draws, work cost, signed attributes, 65536 roles and 65536 guarded gaps\n";
}
