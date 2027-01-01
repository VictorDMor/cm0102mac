#pragma once
#include "compat/national_transfer_rules/regions.hpp"

namespace cm::checks::national_rules {
namespace owner = cm::aot::national_transfer_rules;
inline constexpr auto regions = [] {
    using namespace owner;
    return std::to_array<Region>({
        europe, argentina, australia, belgium, brazil, croatia, denmark, england, finland,
        france, germany, greece, holland, ireland, italy, japan, northernIreland, norway,
        poland, portugal, russia, scotland, spain, sweden, turkey, usa, wales,
    });
}();
} // namespace cm::checks::national_rules
