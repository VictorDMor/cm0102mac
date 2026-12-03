#include "competition_engine_common.hpp"
#include <algorithm>
#include <stdexcept>

namespace cm::aot::competition_engine {
std::uint32_t site_back(const RoleSites& sites, std::uint32_t entry, std::uint32_t target, std::size_t nth) {
    const auto calls = sites.calls;
    const auto first = std::ranges::lower_bound(calls, target, {}, &Site::target);
    if (first == calls.end() || first->target != target)
        throw std::logic_error("competition engine: a call the original's routine does not make");
    const auto last = std::ranges::upper_bound(first, calls.end(), target, {}, &Site::target);
    const auto at = first + std::ptrdiff_t(std::min<std::size_t>(nth, std::size_t(last - first) - 1));
    return entry + at->back;
}
}
