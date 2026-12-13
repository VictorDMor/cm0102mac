#pragma once
#include <cstdint>

namespace cm::engine::discipline {

[[nodiscard]] constexpr bool triggers_review(std::uint8_t flag) noexcept {
    return flag == 12;
}

enum class ReviewBan : std::uint16_t { standard = 90, extended = 180 };

[[nodiscard]] constexpr ReviewBan review_ban(std::int32_t gap_days) noexcept {
    return gap_days < 80 ? ReviewBan::extended : ReviewBan::standard;
}

} // namespace cm::engine::discipline
