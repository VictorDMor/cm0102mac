#pragma once
#include <cstdint>

namespace cm::aot::key_nation {
namespace slot {
inline constexpr int table = -0x7b44, date = -0x7b80;
}
struct Calendar {
    static constexpr std::uint32_t bytes = 0x4c, region = 4, setup = 8, competitions = 0xc, list = 0x10,
                                   changeover = 0x16, split_year = 0x18, primary = 0x20, secondary = 0x24, first = 0x2c,
                                   last = 0x3c;
};
} // namespace cm::aot::key_nation
