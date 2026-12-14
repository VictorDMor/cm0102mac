#pragma once

#include "../../engine/match/tendencies.hpp"
#include "../../guest_abi.hpp"
#include <array>
#include <stdexcept>

namespace cm::aot::tendency_data {

namespace rules = engine::match::tendencies;

// The percentages identify the original pool slots. Always load the live
// value from that slot at the application site, with its original precision.
constexpr unsigned single_offset(unsigned percent) {
    switch (percent) {
        case 65: return 0x40;
        case 75: return 0x44;
        case 80: return 0x78;
        case 85: return 0x84;
        case 90: return 0x64;
        case 92: return 0x6c;
        case 95: return 0x5c;
        case 97: return 0x88;
        case 98: return 0x60;
        case 102: return 0x68;
        case 104: return 0x80;
        case 105: return 0x58;
        case 108: return 0x7c;
        case 110: return 0x70;
        case 115: return 0x74;
        case 120: return 0x8c;
        case 125: return 0x90;
        default: throw std::logic_error("Unknown tendency percentage");
    }
}

constexpr unsigned double_offset(unsigned thousandths) {
    switch (thousandths) {
        case 20: return 0x1e8;
        case 50: return 0x1b0;
        case 100: return 0x1c0;
        case 150: return 0x170;
        case 160: return 0x190;
        case 200: return 0x168;
        case 235: return 0x1c8;
        case 250: return 0xe0;
        case 255: return 0x178;
        case 350: return 0x1e0;
        case 400: return 0x1a8;
        case 500: return 0x90;
        case 680: return 0x1d0;
        case 750: return 0x118;
        case 850: return 0x1a0;
        case 950: return 0x1d8;
        case 975: return 0x248;
        case 1010: return 0x240;
        case 1020: return 0x188;
        case 1030: return 0x250;
        case 1050: return 0x198;
        case 1200: return 0x180;
        case 1500: return 0x1b8;
        case 2000: return 0x98;
        default: throw std::logic_error("Unknown tendency weight");
    }
}

consteval unsigned stat_offset(unsigned basis_points) {
    switch (basis_points) {
        case 100: return 0x1f8;
        case 125: return 0x218;
        case 150: return 0x238;
        case 280: return 0x1f0;
        case 600: return 0x230;
        case 1000: return 0x1c0;
        case 1100: return 0x228;
        case 2000: return 0x168;
        case 2100: return 0x210;
        case 2600: return 0x208;
        default: throw std::logic_error("Unknown tendency stat bonus");
    }
}

struct StatSlots { unsigned first, second, third; };
inline constexpr auto stat_slots = [] consteval {
    std::array<StatSlots, 128> slots{};
    for (unsigned roles = 0; roles < slots.size(); ++roles) {
        const auto weights = rules::stat_weights(roles);
        slots[roles] = {stat_offset(weights.first), stat_offset(weights.second), stat_offset(weights.third)};
    }
    return slots;
}();

struct ContributionSlots {
    unsigned loss, morale;
    std::array<unsigned, 7> coefficients;  // zero adds the rating directly
    unsigned included;
};
inline constexpr auto contribution_slots = [] consteval {
    std::array<ContributionSlots, rules::contributions.size()> slots{};
    for (unsigned n = 0; n < slots.size(); ++n) {
        const auto& row = rules::contributions[n];
        if (!row.morale_loss) continue;
        auto& out = slots[n];
        out.loss = row.morale_loss;
        out.morale = single_offset(row.morale_percent);
        for (unsigned i = 0; i < row.weights.size(); ++i) {
            const auto weight = row.weights[i];
            if (weight == 0) continue;
            out.included |= 1u << i;
            if (weight != 1000) out.coefficients[i] = double_offset(weight);
        }
    }
    return slots;
}();

// Borrow the attribute bytes only for this read-only section of one rating.
// A partial mapping or an observer takes the individual reads, including
// the player's record pointer, at the original decision points.
inline void with_attributes(guest::Cpu& c, std::uint32_t record_field, std::uint32_t record, const auto& apply) {
    constexpr unsigned first = 0x1b, last = 0x44;
    const auto scalar = [&](unsigned at) { return c.i8(c.u32(record_field) + at); };
    if (const auto* bytes = GuestRegisterFrame::readable_span(c.s.memory, record + first, last - first + 1)) {
        apply([&](unsigned at) {
            if (at < first || at > last) return scalar(at);
            return std::int8_t(bytes[at - first]);
        });
    } else {
        apply(scalar);
    }
}

}  // namespace cm::aot::tendency_data
