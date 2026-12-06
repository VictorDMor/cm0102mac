#include "match_pl_player_response.hpp"
#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

PlayerResponse::PlayerResponse(Cpu& cpu, std::uint32_t player, std::uint32_t side_count)
    : c(cpu), frame(c, 0x1022ba10, 0x4f0, {.first_gpr = 26, .gpr_offset = -0x58, .first_fpr = 24}),
      fp(c), actor{c, player}, doubles(c.toc(-0x51e8)), floats(c.toc(-0x51e0)), count_side(side_count),
      floor_31(c.f32(floats + 0x34)) {
    keep(c, {{29, floats}, {31, player}, {30, doubles}, {27, count_side}});
    c.set_f(31, floor_31);
}

bool PlayerResponse::role_has(std::uint32_t back, unsigned mask, bool secondary) {
    enter(c, back, {actor.address});
    const auto role = secondary ? secondary_role(c, actor.address) : current_role(c, actor.address);
    return (role & mask) != 0;
}

// r28: 20 above reputation 15, else 0.5 + 0.75 * reputation (the double constants at doubles+0x18/0x30), truncated.
void PlayerResponse::reputation() {
    if (c.i8(profile() + 0xf) > 15) {
        reputation_ = 20;
        keep(c, {{28, reputation_}});
        return;
    }
    const auto value = c.i8(profile() + 0xf);
    const auto biased = fp.fsub(staged(0x488, std::uint32_t(std::int32_t(value)) ^ 0x80000000), d(0x80));
    reputation_ = converted(0x480, fp.multiply_add<0x1022ba8c>(d(0x30), biased, d(0x18)));
    keep(c, {{28, reputation_}});
}

// The shared tail: (staged gap - bias) * multiplier, truncated through sp+0x488, subtracted from the penalty.
void PlayerResponse::subtract_scaled_gap(std::uint32_t biased_gap, double bias, double multiplier,
                                         std::int16_t accumulated) {
    c.put32(at(0x484), biased_gap);
    const auto gap = std::bit_cast<double>(UINT64_C(0x4330000000000000) | biased_gap);
    const auto amount = converted(0x488, fp.fmul(multiplier, fp.fsub(gap, bias)));
    set_penalty(std::uint32_t(accumulated) - amount);
}

void PlayerResponse::subtract_scaled(unsigned field, unsigned multiplier) {
    const auto record = profile();
    c.put32(at(0x480), 0x43300000);
    const auto value = c.i8(record + field);
    const auto bias = d(0x80), scale = d(multiplier);
    const auto accumulated = penalty();
    subtract_scaled_gap((20u - std::uint32_t(std::int32_t(value))) ^ 0x80000000, bias, scale, accumulated);
}

// The wide rating at profile+0x14 less 5 when it beats the central one at +0x13.
void PlayerResponse::subtract_adjacent(unsigned multiplier) {
    const auto wide = std::int32_t(c.i8(profile() + 0x14));
    const auto central = c.i8(profile() + 0x13);
    const auto scale = d(multiplier);
    const bool adjacent = wide - 5 > central;
    const auto value = c.i8(profile() + (adjacent ? 0x14 : 0x13)) - (adjacent ? 5 : 0);
    c.put32(at(0x480), 0x43300000);
    const auto bias = d(0x80);
    const auto accumulated = penalty();
    subtract_scaled_gap((20u - std::uint32_t(value)) ^ 0x80000000, bias, scale, accumulated);
}

// ((wide * field - bias) * k + a + b) * m, truncated: the wide player's attacking or defensive cost.
template <std::uint32_t Site>
void PlayerResponse::subtract_wide(unsigned field) {
    const auto record = profile();
    const auto wide = std::int32_t(c.i8(record + 0x14));
    const auto other = std::int32_t(c.i8(record + field));
    c.put32(at(0x480), 0x43300000);
    const auto bias = d(0x80);
    const auto product = std::uint32_t(wide) * std::uint32_t(other);
    const auto k = d(0x238), a = d(0x40), b = d(0x28), m = d(0x90);
    const auto accumulated = penalty();
    const auto low = product ^ 0x80000000;
    c.put32(at(0x484), low);
    const auto value = fp.fsub(std::bit_cast<double>(UINT64_C(0x4330000000000000) | low), bias);
    const auto amount = converted(0x488, fp.fmul(m, fp.fadd(b, fp.multiply_add<Site>(k, value, a))));
    set_penalty(std::uint32_t(accumulated) - amount);
}

void PlayerResponse::primary_position() {
    if (role_has(0x1022baac, 1)) {
        const auto cost = std::int16_t((20u - std::uint32_t(std::int32_t(std::int8_t(reputation_)))) * 2);
        set_penalty(std::uint32_t(penalty()) - std::uint32_t(std::int32_t(cost)));
        return;
    }
    if (role_has(0x1022badc, 2)) { subtract_scaled(0x10, 0x90); return; }
    if (role_has(0x1022bb3c, 4)) { subtract_scaled(0x11, 0x90); return; }
    if (role_has(0x1022bb9c, 8)) {
        if (!(role_has(0x1022bbac, 0x800) || role_has(0x1022bbbc, 0x80))) {
            subtract_scaled(0x12, 0x90);
            return;
        }
        if ((role_has(0x1022bbcc, 0x800, true) || role_has(0x1022bbdc, 0x80, true)) &&
            (role_has(0x1022bbec, 8, true) || role_has(0x1022bbfc, 0x10, true) ||
             role_has(0x1022bc0c, 0x20, true) || role_has(0x1022bc1c, 0x40, true))) {
            subtract_scaled(0x16, 0x90);
        } else {
            const bool defensive = (role_has(0x1022bc7c, 0x800, true) || role_has(0x1022bc8c, 0x80, true)) &&
                (role_has(0x1022bc9c, 4, true) || role_has(0x1022bcac, 2, true));
            subtract_scaled(defensive ? 0x11 : 0x12, 0x90);
        }
        return;
    }
    if (role_has(0x1022bdac, 0x10)) { subtract_adjacent(0x90); return; }
    if (role_has(0x1022be44, 0x20)) {
        if (role_has(0x1022be54, 0x800) || role_has(0x1022be64, 0x80)) subtract_scaled(0x14, 0x90);
        else {
            enter(c, 0x1022bec4, {actor.address});
            if (std::int8_t(strategy_bit21(c, actor.address)) != 0) subtract_wide<0x1022bf18>(0x1a);
            else subtract_wide<0x1022bf88>(0x15);
        }
        return;
    }
    if (role_has(0x1022bfb4, 0x40)) subtract_scaled(0x15, 0x90);
}

void PlayerResponse::subtract_specialty(unsigned field) {
    const auto record = profile();
    const auto accumulated = penalty();
    const auto gap = std::int16_t(20 - std::int32_t(c.i8(record + field)));
    set_penalty(std::uint32_t(accumulated) - std::uint32_t(std::int32_t(gap)));
}

// The hybrid specialist pays for the better of the full +0x19 rating and half the other one.
void PlayerResponse::subtract_hybrid_specialty(unsigned half_field) {
    const auto candidate = c.i8(profile() + half_field);
    const auto full = std::int32_t(c.i8(profile() + 0x19));
    const bool use_full = full > candidate / 2;
    const auto value = c.i8(profile() + (use_full ? 0x19 : half_field));
    const auto gap = 20 - (use_full ? value : value / 2);
    const auto accumulated = penalty();
    set_penalty(std::uint32_t(accumulated) - std::uint32_t(std::int32_t(std::int16_t(gap))));
}

void PlayerResponse::primary_specialty() {
    if (role_has(0x1022c010, 0x80)) subtract_specialty(0x18);
    else if (role_has(0x1022c044, 0x100)) subtract_hybrid_specialty(0x18);
    else if (role_has(0x1022c0c0, 0x200)) subtract_specialty(0x19);
    else if (role_has(0x1022c0f4, 0x400)) subtract_hybrid_specialty(0x17);
    else if (role_has(0x1022c170, 0x800)) subtract_specialty(0x17);
    if (role_has(0x1022c1a0, 0x1000)) subtract_specialty(0x1a);
}

void PlayerResponse::increment_side_counter(unsigned amount) {
    const auto side = std::int8_t(actor.side());
    const auto counter = actor.match() + std::uint32_t(std::int32_t(side)) + 0xaf;
    c.put8(counter, c.u8(counter) + amount);
}

void PlayerResponse::secondary_position() {
    enter(c, 0x1022c1d0, {actor.address});
    const auto primary = std::int16_t(current_role(c, actor.address));
    keep(c, {{26, std::uint32_t(std::int32_t(primary))}});
    enter(c, 0x1022c1e0, {actor.address});
    if (std::int16_t(secondary_role(c, actor.address)) == primary) return;

    if (role_has(0x1022c1f4, 2, true)) { subtract_scaled(0x10, 0x30); return; }
    if (role_has(0x1022c254, 4, true)) { subtract_scaled(0x11, 0x30); return; }
    if (role_has(0x1022c2b4, 8, true)) { subtract_scaled(0x12, 0x30); return; }
    if (role_has(0x1022c314, 0x10, true)) { subtract_adjacent(0x30); return; }
    // A side counter rises only when the call's side count (r27, a byte) is nonzero.
    const bool counted = std::int8_t(count_side) != 0;
    if (role_has(0x1022c3ac, 0x20, true)) {
        subtract_scaled(0x14, 0x30);
        if (counted && !role_has(0x1022c410, 0x40) && !role_has(0x1022c420, 0x20) &&
            (role_has(0x1022c430, 0x100, true) || role_has(0x1022c440, 0x200, true) || role_has(0x1022c450, 0x400, true)))
            increment_side_counter(1);
    } else if (role_has(0x1022c480, 0x40, true)) {
        subtract_scaled(0x15, 0x30);
        if (counted && !role_has(0x1022c4e4, 0x40) &&
            (role_has(0x1022c4f4, 0x100, true) || role_has(0x1022c504, 0x200, true) || role_has(0x1022c514, 0x400, true)))
            increment_side_counter(2);
    }
}

void PlayerResponse::run() {
    enter(c, 0x1022ba40, {actor.address});
    {
        PlayerInfluence influence(c, actor.address);
        influence.run();
    }
    reputation();
    set_penalty(0);
    primary_position();
    primary_specialty();
    secondary_position();
    secondary_specialty();
    const auto power = publish_initial_ratings();
    const auto carried = publish_remaining_bytes(power);
    publish_reputation_composite(carried);
    publish_physical_composites();
    publish_composite_attributes();
    normalize_attributes();
}
}
