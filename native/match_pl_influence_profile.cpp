#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

void PlayerInfluence::profile_ratings(std::int8_t status) {
    if (status != 0) {
        bool outfield = role(0x10229c04) & 0x78;
        if (!outfield) outfield = other_role(0x10229c14) & 0x78;
        if (outfield) c.set_f(25, fp.frsp(fp.fmul(coefficient(0x1b8), c.f(25))));
    }
    const auto ability_low = biased(c.i16(actor.address + 0x3c));
    c.put32(at(0x38), 0x43300000); c.put32(at(0x3c), ability_low);
    double value = fp.fsub(staged(ability_low), coefficient(0x80));
    value = fp.multiply_add<0x10229c58>(coefficient(0xc8), c.f(25), value);
    value = fp.frsp(fp.multiply_add<0x10229c5c>(coefficient(0x178), c.f(27), value));
    publish(0xf4, fp.frsp(fp.fdiv(value, coefficient(0xb8))));
    floor_attribute(0xf4);
    soften_attribute(0xf4, 0x1e8, 0x190, 0x10229cb0);

    // Both attributes share the fixture-type caps. The 0xc4 attribute uses
    // its own thresholds in type 32 and a different subtraction before pow.
    const auto kind = c.i8(actor.match() + 1);
    const double base = single(0x58);
    c.set_f(25, base);
    publish_fixture_rating(fixture_rating(c.i8(c.u32(actor.address + 0x70) + 0x1b), kind, false), 0x74, 0x10229e38, base);
    base_profile_ratings(base);

    const auto live_kind = std::int8_t(c.u8(actor.match() + 1));
    const auto second = c.i8(c.u32(actor.address + 0x70) + 0x36);
    publish_fixture_rating(fixture_rating(second, live_kind, true), 0xc4, 0x1022a3a8, base);
}

std::int8_t PlayerInfluence::fixture_rating(std::int8_t value, std::int8_t kind, bool secondary) {
    bool capped = kind == 8;
    if (!capped) capped = kind < 8 ? kind == 1 : kind == 32;
    if (!capped) return value;
    const auto profile = c.u32(actor.address + 0x70);
    const auto sum = std::int32_t(std::int8_t(c.u8(profile + 0x3d) + c.u8(profile + 0x44)));
    const auto clamp = [&](std::int8_t limit) { return value > limit ? limit : value; };
    if (sum == 40) return value == 20 ? std::int8_t(19) : value;
    if (secondary && kind == 32) {
        if (sum > 35) return clamp(18);
        if (sum > 30) return clamp(17);
        if (sum < 20) return clamp(16);
        if (sum < 15) return clamp(15);  // unreachable in the original too
        return clamp(14);
    }
    if (sum > 30) return clamp(18);
    if (sum > 25) return clamp(17);
    if (sum < 15) return clamp(16);
    return clamp(15);
}

void PlayerInfluence::publish_fixture_rating(std::int8_t value, unsigned offset, std::uint32_t back, double base) {
    const double staged_value = stage(0x38, biased(value));
    publish(offset, fp.frsp(fp.fadd(base, fp.fdiv(fp.fsub(staged_value, coefficient(0x80)), coefficient(0x90)))));
    if (!(rating(offset) > coefficient(0x1f0))) return;
    const bool secondary = offset == 0xc4;
    const double excess = secondary ? fp.fsubs(rating(offset), single(0x64)) : fp.fsub(rating(offset), coefficient(0x1f0));
    const double softened = power(excess, coefficient(0x168), back);
    publish(offset, fp.frsp(fp.fadd(coefficient(0x1f0), softened)));
}

void PlayerInfluence::base_profile_ratings(double base) {
    const double aged = aged_profile_rating(0x1d);
    const double first_rating = fp.multiply_add<0x10229f0c>(aged, coefficient(0x28), base);
    c.put32(at(0x38), 0x43300000);
    const bool veteran = age > 36;
    c.put32(at(0x40), 0x43300000);
    publish(0x7c, fp.frsp(first_rating));
    const auto profile = c.u32(actor.address + 0x70);
    c.put32(at(0x48), 0x43300000);
    const auto first_low = biased(c.i8(profile + 0x1c));
    c.put32(at(0x50), 0x43300000);
    c.put32(at(0x3c), first_low);
    publish(0x78, fp.frsp(fp.fmul(fp.fsub(staged(first_low), coefficient(0x80)), coefficient(0x28))));

    // Three ratings from profile bytes, each value * 0.x + F25 at its own site.
    const auto row = [&](unsigned profile_offset, unsigned staging) {
        const auto low = biased(c.i8(c.u32(actor.address + 0x70) + profile_offset));
        c.put32(at(staging + 4), low);
        return fp.fsub(staged(low), coefficient(0x80));
    };
    publish(0x84, fp.frsp(fp.multiply_add<0x10229f98>(row(0x1f, 0x40), coefficient(0x28), base)));
    publish(0x88, fp.frsp(fp.multiply_add<0x10229fc0>(row(0x20, 0x48), coefficient(0x28), base)));
    publish(0x8c, fp.frsp(fp.multiply_add<0x10229fe8>(row(0x22, 0x50), coefficient(0x28), base)));

    unsigned weight = 0;
    if (veteran) weight = 0x28;
    else if (age > 34) weight = 0x30;
    const auto trait_low = biased(c.i8(c.u32(actor.address + 0x70) + 0x28));
    const double trait = stage(0x38, trait_low);
    const double scaled = weight ? fp.frsp(fp.fmul(coefficient(weight), fp.fsub(trait, coefficient(0x80))))
                                 : fp.fsubs(trait, coefficient(0x80));

    const double first_share = fp.fdivs(c.f(27), single(0x5c));
    c.put32(at(0x38), 0x43300000);
    c.put32(at(0x40), 0x43300000);
    const double second_share = fp.fdivs(c.f(27), single(0x60));
    publish(0xa0, fp.fsubs(scaled, first_share));
    const auto second_low = biased(c.i8(c.u32(actor.address + 0x70) + 0x29));
    c.put32(at(0x3c), second_low);
    publish(0xa4, fp.frsp(fp.fadd(base, fp.fdiv(fp.fsub(staged(second_low), coefficient(0x80)), coefficient(0x118)))));
    const auto third_low = biased(c.i8(c.u32(actor.address + 0x70) + 0x2e));
    c.put32(at(0x44), third_low);
    publish(0xb0, fp.fsubs(fp.fsubs(staged(third_low), coefficient(0x80)), second_share));
}
}
