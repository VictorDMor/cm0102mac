#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

// Every caller has the floor (doubles + 0x88) in f0; below it the attribute takes the pool's zero.
void PlayerInfluence::floor_attribute(unsigned player_offset) {
    if (rating(player_offset) < coefficient(0x88)) publish(player_offset, single(0));
}

void PlayerInfluence::role_attribute_scale(unsigned player_offset, std::uint32_t first_back, std::uint32_t second_back) {
    if (!(role(first_back) & 0x20)) return;
    if (!(role(second_back) & 0xc)) return;
    publish(player_offset, fp.frsp(fp.fmul(coefficient(0x148), rating(player_offset))));
}

// Above the threshold (and with r28 set), the excess is raised to a power below one.
void PlayerInfluence::soften_attribute(unsigned player_offset, unsigned threshold, unsigned exponent, std::uint32_t power_back, bool club_gate) {
    if (!(rating(player_offset) > coefficient(threshold)) || std::int8_t(c.r(28)) == 0) return;
    if (club_gate) {
        c.set(3, c.u32(actor.address + 0xfc));
        if (std::int8_t(call(0x100c7d00, 0x10228b94)) != 0) return;
    }
    const double excess = power(fp.fsub(rating(player_offset), coefficient(threshold)), coefficient(exponent), power_back);
    publish(player_offset, fp.frsp(fp.fadd(coefficient(threshold), excess)));
}

void PlayerInfluence::derived_attribute(unsigned profile_offset, unsigned player_offset, std::uint32_t multiply_site, unsigned penalty_weight, bool subtract_penalty) {
    // These original attribute formulas share their integer staging and result
    // layout. Weighted penalties use one fused multiply-add (at the next
    // instruction) rather than a separate subtraction.
    using influence_detail::multiply_add_at;
    const auto ability_low = biased(c.i16(actor.address + 0x3c));
    const auto trait_low = biased(std::int8_t(c.u8(c.u32(actor.address + 0x70) + profile_offset)));
    c.put32(at(0x38), 0x43300000); c.put32(at(0x44), ability_low);
    c.put32(at(0x3c), trait_low); c.put32(at(0x40), 0x43300000);
    const double trait = fp.fsub(staged(trait_low), coefficient(0x80));
    const double ability = fp.fsub(staged(ability_low), coefficient(0x80));
    double value = multiply_add_at<0x102289b4, 0x10228af0, 0x10228c18, 0x10228c9c, 0x10228d5c, 0x10228de0, 0x1022932c, 0x102293b0,
                                   0x102294dc, 0x10229a64, 0x10229ae4>(multiply_site, coefficient(0xc8), trait, ability);
    if (penalty_weight)
        value = multiply_add_at<0x10228af4, 0x10228ca0, 0x10228de4, 0x102293b4, 0x102294e0, 0x10229a68>(
            multiply_site + 4, coefficient(penalty_weight), c.f(27), value);
    else if (subtract_penalty) value = fp.fsub(value, c.f(27));
    publish(player_offset, fp.frsp(fp.fdiv(fp.frsp(value), coefficient(0xb8))));
    floor_attribute(player_offset);
}

void PlayerInfluence::technical_attributes(std::int8_t status) {
    if (status != 0 && std::int8_t(roles_masked(0x102288cc)) != 0) {
        bool attacking = role(0x102288dc) & 0x60;
        if (!attacking) attacking = other_role(0x102288ec) & 0x60;
        if (attacking) publish(0x90, fp.frsp(fp.fmul(coefficient(0x158), rating(0x90))));
    }
    if (rating(0x90) < coefficient(0x88)) publish(0x90, single(0));
    soften_attribute(0x90, 0x160, 0x168, 0x1022894c);
    derived_attribute(0x24, 0x94, 0x102289b4);

    // Its own weights: ability and trait 0x26 with penalty weight 0x170.
    const auto ability_low = biased(c.i16(actor.address + 0x3c));
    const auto trait_low = biased(std::int8_t(c.u8(c.u32(actor.address + 0x70) + 0x26)));
    c.put32(at(0x38), 0x43300000); c.put32(at(0x44), ability_low);
    c.put32(at(0x3c), trait_low); c.put32(at(0x40), 0x43300000);
    const double trait = fp.fsub(staged(trait_low), coefficient(0x80));
    double value = fp.fsub(staged(ability_low), coefficient(0x80));
    value = fp.multiply_add<0x10228a38>(coefficient(0xc8), trait, value);
    value = fp.frsp(fp.multiply_add<0x10228a3c>(coefficient(0x170), c.f(27), value));
    publish(0x98, fp.frsp(fp.fdiv(value, coefficient(0xb8))));
    role_attribute_scale(0x98, 0x10228a54, 0x10228a64);
    if (rating(0x98) < coefficient(0x88)) publish(0x98, single(0));

    derived_attribute(0x27, 0x9c, 0x10228af0, 0x178);
    if (std::int8_t(roles_masked(0x10228b24)) != 0) publish(0x9c, fp.frsp(fp.fmul(coefficient(0x180), rating(0x9c))));
    role_attribute_scale(0x9c, 0x10228b48, 0x10228b58);
    soften_attribute(0x9c, 0x160, 0x168, 0x10228bb0, true);
    derived_attribute(0x2a, 0xa8, 0x10228c18);
    derived_attribute(0x2b, 0xac, 0x10228c9c, 0x150);
    soften_attribute(0xac, 0x188, 0x190, 0x10228cf4);
    derived_attribute(0x31, 0xb4, 0x10228d5c);
    derived_attribute(0x32, 0xb8, 0x10228de0, 0x28);
}
}
