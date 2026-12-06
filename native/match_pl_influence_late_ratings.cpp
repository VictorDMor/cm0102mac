#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

std::int8_t PlayerInfluence::late_ratings(double power_result) {
    publish(0xd0, fp.frsp(fp.fadd(coefficient(0x10), fp.fdiv(power_result, coefficient(0x40)))));
    floor_attribute(0xd0);

    if (rating(0xd0) > coefficient(0x160) && std::int8_t(c.r(28)) != 0 && std::int16_t(role(0x102298d0)) != 1) {
        const double excess = power(fp.fsub(rating(0xd0), coefficient(0x160)), coefficient(0x190), 0x102298f0);
        publish(0xd0, fp.frsp(fp.fadd(coefficient(0x160), excess)));
    }

    const double trait = aged_profile_rating(0x3a);
    const auto ability_low = biased(c.i16(actor.address + 0x3c));
    c.put32(at(0x38), 0x43300000); c.put32(at(0x3c), ability_low);
    double value = fp.fsub(staged(ability_low), coefficient(0x80));
    value = fp.multiply_add<0x102299e0>(coefficient(0xc8), trait, value);
    value = fp.frsp(fp.fsub(value, c.f(27)));
    publish(0xd4, fp.frsp(fp.fdiv(value, coefficient(0xb8))));
    floor_attribute(0xd4);

    derived_attribute(0x3e, 0xe0, 0x10229a64, 0x178);
    derived_attribute(0x41, 0xec, 0x10229ae4, 0, false);

    if (c.i8(c.u32(actor.address + 0x70) + 0x43) <= 10) {
        const auto low = biased(c.i8(c.u32(actor.address + 0x70) + 0x43));
        c.set_f(25, fp.fsubs(stage(0x38, low), coefficient(0x80)));
    } else {
        const bool low_ability = c.i16(c.u32(actor.address + 0x70) + 4) < 80;
        bool scale_trait = low_ability;
        if (!low_ability) scale_trait = c.i16(c.u32(actor.address + 0x70) + 4) < 125;
        // The strongest players retain incoming F25 on this branch.
        if (scale_trait) {
            const auto low = biased(std::int32_t(c.i8(c.u32(actor.address + 0x70) + 0x43)) - 10);
            const double value_trait = fp.fsubs(stage(0x38, low), coefficient(0x80));
            const double weight = coefficient(low_ability ? 0x30 : 0x1a0);
            c.set_f(25, fp.frsp(low_ability ? fp.multiply_add<0x10229b64>(weight, value_trait, coefficient(0xb8))
                                            : fp.multiply_add<0x10229bb4>(weight, value_trait, coefficient(0xb8))));
        }
    }
    c.set(3, actor.match()); c.set(4, actor.side());
    return std::int8_t(call(0x101fedd0, 0x10229bf4));
}

double PlayerInfluence::aged_profile_rating(unsigned profile_offset) {
    unsigned weight = 0;
    if (age > 39) weight = 0x130;
    else if (age > 37) weight = 0x1a8;
    const auto low = biased(c.i8(c.u32(actor.address + 0x70) + profile_offset));
    const double value = stage(0x38, low);
    if (weight) return fp.frsp(fp.fmul(coefficient(weight), fp.fsub(value, coefficient(0x80))));
    return fp.fsubs(value, coefficient(0x80));
}
}
