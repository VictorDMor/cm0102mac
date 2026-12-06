#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

void PlayerInfluence::leadership_attribute(std::int8_t status) {
    if (status != 0 && std::int8_t(roles_masked(0x10229408)) != 0) {
        bool attacking = role(0x10229418) & 0x60;
        if (!attacking) attacking = other_role(0x10229428) & 0x60;
        if (attacking) publish(0xc8, fp.frsp(fp.fmul(coefficient(0x1c8), rating(0xc8))));
    }
    soften_attribute(0xc8, 0x188, 0x168, 0x10229470);
    derived_attribute(0x38, 0xcc, 0x102294dc, 0x28);

    // F28: the leadership trait, scaled by role and age.
    const bool veteran = age > 36;
    const unsigned staging = veteran ? 0x38 : 0x40;
    const auto low = biased(c.i8(c.u32(actor.address + 0x70) + 0x39));
    const double trait = stage(staging, low);
    double f28 = veteran ? fp.frsp(fp.fmul(coefficient(0x30), fp.fsub(trait, coefficient(0x80)))) : fp.fsubs(trait, coefficient(0x80));
    c.set_f(28, f28);
    const auto scale_leadership = [&](unsigned weight, double source) {
        f28 = fp.frsp(fp.fmul(coefficient(weight), source));
        c.set_f(28, f28);
    };
    if (std::int8_t(roles_masked(0x1022957c)) != 0) {
        if (role(0x1022958c) & 4) scale_leadership(0x1b0, f28);
        else if (role(0x102295ac) & 8) scale_leadership(0x1d0, f28);
        else {
            bool related_role = role(0x102295cc) & 0x10;
            if (!related_role) related_role = other_role(0x102295dc) & 0xc;
            // Original 0x102295e8 deliberately takes the positional value
            // F26, not the leadership value F28 used by the other branches.
            if (related_role) scale_leadership(0x158, c.f(26));
        }
    }
    if (std::int16_t(role(0x102295f8)) == 1) {
        bool inexperienced = age < 21;
        if (!inexperienced) inexperienced = c.i16(c.u32(actor.address + 0x70) + 0xc) < 3750;
        if (inexperienced) scale_leadership(0x1b8, f28);
        else if (age < 23) scale_leadership(0x1d8, f28);
    }
    bool defensive_role = role(0x10229650) & 4;
    if (!defensive_role) defensive_role = other_role(0x10229660) & 4;
    if (defensive_role) {
        const auto primary_role = std::int16_t(role(0x10229670));
        keep(c, {{20, std::uint32_t(std::int32_t(primary_role))}});
        if (std::int16_t(other_role(0x10229680)) != primary_role) {
            enter(c, 0x10229694, {actor.address}); role_distance(c, actor.address);
            scale_leadership(std::int8_t(c.r(3)) > 1 ? 0x1e0 : 0x148, f28);
        }
    }
    const auto ability_low = biased(c.i16(actor.address + 0x3c));
    c.put32(at(0x38), 0x43300000); c.put32(at(0x3c), ability_low);
    double value = fp.fsub(staged(ability_low), coefficient(0x80));
    value = fp.multiply_add<0x102296e8>(coefficient(0xc8), f28, value);
    value = fp.multiply_add<0x102296ec>(coefficient(0x150), c.f(27), value);
    value = fp.frsp(fp.fadd(c.f(31), value));
    publish(0xd0, fp.frsp(fp.fdiv(value, coefficient(0xb8))));
    c.set(3, side_club(std::int8_t(actor.side()) != 0));
    c.set({{4, 0}, {5, 1}, {6, 0}, {7, 0}});
    const auto answer = std::int8_t(call(0x1014c2e0, 0x1022973c));
    weighted_coaching(answer, 0xd0, 26, 8, 0x1c0, 0x1022981c, 0x10229828, 0x10229850);
}
}
