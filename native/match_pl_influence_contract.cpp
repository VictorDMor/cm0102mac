#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

bool PlayerInfluence::ordinary_player() {
    const auto staff = c.u32(actor.address + 0x6c);
    if (staff == 0) return true;
    const auto count = c.u32(staff_count);
    return std::int32_t(c.u32(staff)) < std::int32_t(count);
}

std::int8_t PlayerInfluence::staff_trait(unsigned field) { return c.i8(c.u32(actor.address + 0x6c) + field); }

void PlayerInfluence::scale_rating(unsigned field, unsigned coefficient) {
    publish(field, fp.fmuls(rating(field), single(coefficient)));
}

void PlayerInfluence::scale_six(const std::array<unsigned, 6>& fields, const std::array<unsigned, 6>& coefficients) {
    for (unsigned i = 0; i < 6; ++i) publish(fields[i], fp.fmuls(rating(fields[i]), single(coefficients[i])));
}

// The pooled draw (one refill of the pool from rand when the cursor passes its end): its value modulo
// `bound` against the player's composure (plus his age for bound 50).
bool PlayerInfluence::contract_random_test(unsigned bound, std::uint32_t back) {
    const auto next = c.u32(pool_cursor) + 2;
    const bool refill = next > c.u32(pool_end);
    c.put32(pool_cursor, next);
    if (refill) {
        c.put32(pool_cursor, pool_begin);
        c.call(0x1077b770, back);
        c.put32(pool_seed, c.r(3) & 0xffff);
    }
    const bool add_age = bound == 50;
    const auto word = c.u16(c.u32(pool_cursor));
    const auto bias = c.u32(pool_seed);
    const auto composure = c.i8(c.u32(actor.address + 0x6c) + 0x66);
    const auto value = word + bias;
    // The original's signed multiply-high and shift for each constant divisor.
    const auto multiplier = bound == 20 ? 0x66666667u : 0x51eb851fu;
    const auto high = std::int32_t(std::uint64_t(std::int64_t(std::int32_t(value)) * multiplier) >> 32);
    const auto quotient = high >> (add_age ? 4 : 3);
    const auto remainder = value - std::uint32_t(quotient + (quotient < 0)) * bound;
    return composure + (add_age ? age : 0) < std::int32_t(remainder);
}

void PlayerInfluence::contract_composure_penalty() {
    const auto contract = c.r(27);
    if (c.u32(c.u32(actor.address + 0x6c) + 0x14) == 0 || contract == 0 || c.i8(contract + 0x4c) >= -25) return;
    const auto previous_club = [&] { return c.u32(c.u32(actor.address + 0x6c) + 0x14); };
    if (c.i8(previous_club() + 0x44) >= 15 || staff_trait(0x67) >= 10 || c.i16(previous_club() + 0xa) <= 3750) return;

    const auto club = side_club(std::int8_t(actor.side()) != 0);
    const auto staff = c.u32(actor.address + 0x6c);
    const auto limit = std::int32_t(c.i16(club + 0x1ec)) + 250;
    if (std::int32_t(c.i16(c.u32(staff + 0x14) + 0xa)) <= limit) return;

    publish(0xf8, fp.fmuls(rating(0xf8), single(0x74)));
    publish(0x80, fp.fmuls(rating(0x80), single(0x14)));
    if (c.i8(contract + 0x4c) >= -75) return;
    struct Scale { unsigned rating, coefficient; };
    constexpr Scale scales[]{{0xf4, 0x14}, {0xa0, 0x14}, {0x98, 0x74}, {0x9c, 0x14}, {0xc4, 0x74}};
    for (const auto& scale : scales) publish(scale.rating, fp.fmuls(rating(scale.rating), single(scale.coefficient)));
}

void PlayerInfluence::contract_adjustments() {
    const auto staff = c.u32(actor.address + 0x6c);
    const auto table = c.u32(staff_table);
    const auto id = c.u32(staff);
    if (c.u8(table + id * 100 + 0xa) > 8 && staff_trait(0x67) < 15)
        scale_six({0x80, 0xf8, 0xf4, 0xa0, 0x98, 0xc4}, {0x74, 0x74, 0x14, 0x14, 0x14, 0x74});

    const auto contract = c.r(27);
    if (contract == 0) return;
    const auto flag = [&](unsigned mask) { return (c.u32(contract + 0x50) & mask) != 0; };
    if (flag(0x40000) && contract_random_test(50, 0x1022abf8))
        scale_six({0xf8, 0xa0, 0xf4, 0x98, 0x94, 0xc4}, {0x74, 0x14, 0x14, 0x74, 0x74, 0x74});
    contract_composure_penalty();

    if (flag(0x17)) {
        if (staff_trait(0x67) > 15 && staff_trait(0x63) > 15) scale_rating(0xf8, 0x78);
        else if (staff_trait(0x67) < 5) scale_rating(0xf8, 0x14);
    }
    if (flag(0x2088)) {
        const bool elite = c.i16(c.u32(c.u32(actor.address + 0x6c) + 0x14) + 0xa) > 4250;
        if ((elite && staff_trait(0x67) < 10) || staff_trait(0x67) < 5) scale_rating(0xf8, 0x14);
    }
    if (flag(0x38da00)) {
        if (c.u8(c.u32(actor.address + 0x6c) + 0x67) == 1) scale_rating(0xf8, 0x7c);
        else if (staff_trait(0x67) < 6) scale_rating(0xf8, 0x74);
    }
    const auto draw = [&](unsigned mask, unsigned bound, std::uint32_t back) {
        if (!flag(mask)) return;
        bool vulnerable = staff_trait(0x66) < 5 && staff_trait(0x67) < 6 && staff_trait(0x69) < 10;
        if (vulnerable) vulnerable = c.i16(c.u32(c.u32(actor.address + 0x6c) + 0x14) + 0xc) > 5250;
        if (vulnerable)
            scale_six({0xf8, 0xa0, 0xf4, 0x98, 0x94, 0xc4}, {0x7c, 0x14, 0x14, 0x14, 0x7c, 0x14});
        else if (contract_random_test(bound, back))
            scale_six({0xf8, 0x94, 0xa0, 0xf4, 0x98, 0xc4}, {0x74, 0x74, 0x14, 0x14, 0x14, 0x74});
    };
    draw(0x20000, 20, 0x1022afd4);
    draw(0x40, 25, 0x1022b160);
}
}
