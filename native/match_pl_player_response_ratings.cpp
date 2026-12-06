#include "match_pl_player_response.hpp"

namespace cm::aot::match_pl {
using namespace guest;

namespace {
// The penalty / 3 by multiply-high (mulhw by 0x55555556), as the original divides; then biased for the staging.
std::uint32_t biased_third(std::int16_t value) {
    const auto high = std::int32_t(std::uint64_t(std::int64_t(value) * 0x55555556) >> 32);
    return std::uint32_t(high + (high < 0)) ^ 0x80000000;
}
}

void PlayerResponse::secondary_specialty() {
    const auto subtract = [&](int value, int accumulated) {
        const auto gap = std::int16_t(10 - value / 2);
        set_penalty(std::uint32_t(accumulated) - std::uint32_t(std::int32_t(gap)));
    };
    const auto plain = [&](unsigned field) {
        const auto record = profile();
        const auto accumulated = penalty();
        subtract(c.i8(record + field), accumulated);
    };
    const auto hybrid = [&](unsigned field) {
        const auto first = c.i8(profile() + field);
        const auto full = std::int32_t(c.i8(profile() + 0x19));
        const bool use_full = full > first / 2;
        const auto value = c.i8(profile() + (use_full ? 0x19 : field));
        subtract(use_full ? value : value / 2, penalty());
    };
    if (role_has(0x1022c540, 0x80, true)) plain(0x18);
    else if (role_has(0x1022c580, 0x100, true)) hybrid(0x18);
    else if (role_has(0x1022c608, 0x200, true)) plain(0x19);
    else if (role_has(0x1022c648, 0x400, true)) hybrid(0x17);
    else if (role_has(0x1022c6d0, 0x800, true)) plain(0x17);
}

// Returns the first pow result (f1); the frame slots are the original's.
double PlayerResponse::publish_initial_ratings() {
    const auto staged_penalty = staged(0x480, std::uint32_t(std::int32_t(penalty())) ^ 0x80000000);
    const auto weight = fp.multiply_add<0x1022c72c>(d(0x248), rating(0xf0), d(0x240));
    set_penalty(converted(0x488, fp.fmul(fp.fsub(staged_penalty, d(0x80)), weight)));
    const auto ceiling = s(0x2c);
    const auto raised = fp.fadds(s(0x84), rating(0xc4));
    auto carried = raised > ceiling ? raised : s(0x2c);

    carried = publish_simple_rating(carried, 0xd0, 0x111, 0x478, 0x470, 0x468);

    const auto leadership = fp.fctiwz(0, carried);
    c.put32(at(0x458), 0x43300000);
    const auto k = d(0x1a8);
    c.put64(at(0x460), leadership);
    const auto half = d(0x18), bias = d(0x80);
    c.put8(actor.address + 0x113, std::uint32_t(leadership));
    const auto limit = d(0xc8);
    const auto third = biased_third(penalty());
    const auto weighted = fp.multiply_add<0x1022c85c>(k, rating(0xbc), half);
    c.put32(at(0x45c), third);
    const auto first = fp.fadd(weighted, fp.fsub(std::bit_cast<double>(UINT64_C(0x4330000000000000) | third), bias));
    if (first > limit) {
        const auto again = biased_third(penalty());
        c.put32(at(0x450), 0x43300000);
        const auto recalculated = fp.multiply_add<0x1022c8b0>(d(0x1a8), rating(0xbc), d(0x18));
        const auto bias_2 = d(0x80);
        c.put32(at(0x454), again);
        carried = fp.fadd(recalculated, fp.fsub(std::bit_cast<double>(UINT64_C(0x4330000000000000) | again), bias_2));
    } else carried = d(0xc8);

    carried = publish_simple_rating(carried, 0xb8, 0x114, 0x448, 0x440, 0x438);
    const auto movement = fp.fctiwz(0, carried);
    c.put32(at(0x428), 0x43300000);
    const auto bias_3 = d(0x80);
    c.put64(at(0x430), movement);
    const auto offset = s(0x5c);
    c.put8(actor.address + 0x115, std::uint32_t(movement));
    const auto motivation = c.i8(actor.address + 0x17);
    const auto stamina = rating(0xa0);
    c.put32(at(0x42c), std::uint32_t(std::int32_t(motivation)) ^ 0x80000000);
    const auto motivation_value =
        fp.fsubs(std::bit_cast<double>(UINT64_C(0x4330000000000000) | (std::uint32_t(std::int32_t(motivation)) ^ 0x80000000)),
                 bias_3);
    c.set_f(1, fp.fsubs(fp.fadds(stamina, motivation_value), offset));
    c.set_f(2, d(0xc8));
    c.call(0x10780fc0, 0x1022c9cc);
    return c.f(1);
}

// One byte rating: the carried value (f0) truncated into its byte, then the next value: the rating plus a
// coefficient plus a third of the penalty, capped at floats+0x2c.
double PlayerResponse::publish_simple_rating(double carried, unsigned field, unsigned previous_field,
    unsigned output_slot, unsigned compare_slot, unsigned recalculate_slot, unsigned coefficient) {
    const auto previous = fp.fctiwz(0, carried);
    c.put32(at(compare_slot), 0x43300000);
    const auto addend = s(coefficient);
    c.put64(at(output_slot), previous);
    const auto bias = d(0x80);
    const auto ceiling = s(0x2c);
    c.put8(actor.address + previous_field, std::uint32_t(previous));
    const auto accumulated = penalty();
    const auto raised = fp.fadds(addend, rating(field));
    const auto third = biased_third(accumulated);
    c.put32(at(compare_slot + 4), third);
    const auto value = fp.fadds(raised, fp.fsubs(std::bit_cast<double>(UINT64_C(0x4330000000000000) | third), bias));
    if (!(value > ceiling)) return s(0x2c);
    const auto again = biased_third(penalty());
    c.put32(at(recalculate_slot), 0x43300000);
    const auto raised_2 = fp.fadds(s(coefficient), rating(field));
    const auto bias_2 = d(0x80);
    c.put32(at(recalculate_slot + 4), again);
    return fp.fadds(raised_2, fp.fsubs(std::bit_cast<double>(UINT64_C(0x4330000000000000) | again), bias_2));
}

// Takes the first pow result; returns the carried value (f0) the composites start from.
double PlayerResponse::publish_remaining_bytes(double power) {
    c.set(2, c.u32(at(0x14)));
    double carried;
    if (fp.fdiv(power, d(0x40)) > d(0xc8)) {
        // The second evaluation rereads both values after the first call.
        const auto motivation = c.i8(actor.address + 0x17);
        const auto bias = d(0x80);
        const auto stamina = rating(0xa0);
        const auto motivation_value = fp.fsubs(staged(0x420, std::uint32_t(std::int32_t(motivation)) ^ 0x80000000), bias);
        const auto offset = s(0x5c);
        c.set_f(2, d(0xc8));
        c.set_f(1, fp.fsubs(fp.fadds(stamina, motivation_value), offset));
        c.call(0x10780fc0, 0x1022ca20);
        c.set(2, c.u32(at(0x14)));
        carried = fp.fdiv(c.f(1), d(0x40));
    } else carried = d(0xc8);

    const auto movement = fp.fctiwz(3, carried);
    c.put32(at(0x410), 0x43300000);
    const auto k = d(0x130);
    c.put64(at(0x418), movement);
    const auto half = d(0x18), bias = d(0x80);
    c.put8(actor.address + 0x116, std::uint32_t(movement));
    const auto limit = d(0xc8);
    const auto third = biased_third(penalty());
    const auto weighted = fp.multiply_add<0x1022ca70>(k, rating(0xf4), half);
    c.put32(at(0x414), third);
    const auto first = fp.fadd(weighted, fp.fsub(std::bit_cast<double>(UINT64_C(0x4330000000000000) | third), bias));
    if (first > limit) {
        const auto again = biased_third(penalty());
        c.put32(at(0x408), 0x43300000);
        const auto recalculated = fp.multiply_add<0x1022cac4>(d(0x130), rating(0xf4), d(0x18));
        const auto bias_2 = d(0x80);
        c.put32(at(0x40c), again);
        carried = fp.fadd(recalculated, fp.fsub(std::bit_cast<double>(UINT64_C(0x4330000000000000) | again), bias_2));
    } else carried = d(0xc8);

    carried = publish_simple_rating(carried, 0x80, 0x117, 0x400, 0x3f8, 0x3f0, 0x3c);
    struct Rating {
        unsigned source, addend, previous, slot;
    };
    constexpr Rating ratings[]{
        {0xf8, 0x2c, 0x118, 0x3e8},
        {0x7c, 0x3c, 0x119, 0x3e0},
        {0x94, 0x2c, 0x11a, 0x3d8},
    };
    for (const auto& row : ratings) {
        const auto addend = s(row.addend);
        const auto ceiling = s(0x2c);
        c.put8(actor.address + row.previous, converted(row.slot, carried));
        // The original adds the same two values again for the result.
        const auto raised = fp.fadds(addend, rating(row.source));
        carried = raised > ceiling ? fp.fadds(s(row.addend), rating(row.source)) : s(0x2c);
    }
    return carried;
}
}
