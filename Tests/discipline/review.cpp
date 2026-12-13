#include "review.hpp"
#include <array>
#include <cstdio>
#include <limits>

namespace {
using namespace cm::engine::discipline;

struct Example {
    std::int32_t gap;
    unsigned days;
};

constexpr std::array examples{
    Example{std::numeric_limits<std::int32_t>::min(), 180},
    Example{-1, 180}, Example{0, 180}, Example{79, 180}, Example{80, 90}, Example{81, 90},
    Example{std::numeric_limits<std::int32_t>::max(), 90},
};

constexpr auto mismatches(auto decide) {
    std::array<bool, examples.size()> failed{};
    for (std::size_t i = 0; i < examples.size(); ++i)
        failed[i] = static_cast<unsigned>(decide(examples[i].gap)) != examples[i].days;
    return failed;
}

// The inclusive comparison must fail exactly at day 80.
static_assert(mismatches([](std::int32_t gap) {
    return gap <= 80 ? ReviewBan::extended : ReviewBan::standard;
}) == std::array{false, false, false, false, true, false, false});
}

int main() {
    for (unsigned flag = 0; flag < 256; ++flag) {
        if (triggers_review(static_cast<std::uint8_t>(flag)) != (flag == 12)) {
            std::fprintf(stderr, "Unexpected review decision for flag %u\n", flag);
            return 1;
        }
    }
    const auto failed = mismatches(review_ban);
    for (std::size_t i = 0; i < failed.size(); ++i) {
        if (!failed[i]) continue;
        std::fprintf(stderr, "Gap %d should result in %u days\n", int(examples[i].gap), examples[i].days);
        return 1;
    }
}
