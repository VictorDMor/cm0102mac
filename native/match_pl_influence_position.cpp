#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

void PlayerInfluence::positional_attribute(double power_result) {
    publish(0xb8, fp.frsp(fp.fadd(coefficient(0x10), fp.fdiv(power_result, coefficient(0x40)))));
    // The threshold was loaded before the stored result is read back.
    if (rating(0xb8) > coefficient(0x160) && std::int8_t(c.r(28)) != 0) {
        const double excess = power(fp.fsub(rating(0xb8), coefficient(0x160)), coefficient(0x190), 0x10228e60);
        publish(0xb8, fp.frsp(fp.fadd(coefficient(0x160), excess)));
    }

    unsigned role_weight = 0;
    if (age > 36) role_weight = 0x30;
    else if (!(role(0x10228ec0) & 0x40)) {
        if (role(0x10228efc) & 0x20) role_weight = 0x148;
        else if (role(0x10228f44) & 0x18) role_weight = c.u8(c.u32(actor.address + 0x70) + 0x12) == 20 ? 0x1a0 : 0x1a8;
        else role_weight = 0x130;
    }
    const auto low = biased(c.i8(c.u32(actor.address + 0x70) + 0x33));
    const double skill = stage(0x38, low);
    double f26 = role_weight ? fp.frsp(fp.fmul(coefficient(role_weight), fp.fsub(skill, coefficient(0x80))))
                             : fp.fsubs(skill, coefficient(0x80));
    c.set_f(26, f26);
    const auto scale_position = [&](unsigned weight) {
        f26 = fp.frsp(fp.fmul(coefficient(weight), f26));
        c.set_f(26, f26);
    };
    if (std::int8_t(roles_masked(0x10229008)) != 0) {
        if (role(0x10229018) & 0x30) scale_position(0x1b0);
        else {
            bool inner_role = role(0x10229038) & 8;
            if (!inner_role) inner_role = other_role(0x10229048) & 8;
            if (inner_role) scale_position(0x158);
        }
    }
    const auto opposite = std::int8_t(actor.side()) == 0;
    c.set(3, actor.match()); c.set(4, opposite);
    if (std::int8_t(call(0x101fee30, 0x10229078)) != 0 && std::int8_t(roles_masked(0x10229088)) != 0) {
        bool forward_role = role(0x10229098) & 0x60;
        if (!forward_role) forward_role = other_role(0x102290a8) & 0x60;
        if (forward_role) scale_position(0x158);
    }
    c.set(3, actor.match()); c.set(4, actor.side());
    if (std::int8_t(call(0x101fedd0, 0x102290c8)) != 0) {
        bool outfield_role = role(0x102290d8) & 0x78;
        if (!outfield_role) outfield_role = other_role(0x102290e8) & 0x78;
        if (outfield_role) scale_position(0x1b8);
    }
    const auto ability_low = biased(c.i16(actor.address + 0x3c));
    c.put32(at(0x38), 0x43300000); c.put32(at(0x3c), ability_low);
    double value = fp.fsub(staged(ability_low), coefficient(0x80));
    value = fp.multiply_add<0x10229128>(coefficient(0xc8), f26, value);
    value = fp.frsp(fp.multiply_add<0x1022912c>(coefficient(0x130), c.f(27), value));
    publish(0xbc, fp.frsp(fp.fdiv(value, coefficient(0xb8))));
    c.set(3, side_club(std::int8_t(actor.side()) != 0));
    c.set({{4, 0}, {5, 1}, {6, 0}, {7, 0}});
    const auto answer = std::int8_t(call(0x1014c2e0, 0x10229178));
    weighted_coaching(answer, 0xbc, 28, 0x48, 0x1c0, 0x10229258, 0x10229264, 0x1022928c);
    publish(0xbc, fp.multiply_add<0x102292bc>(single(0x54), rating(0xbc), single(0x50)));
    floor_attribute(0xbc);
    derived_attribute(0x35, 0xc0, 0x1022932c);
    derived_attribute(0x37, 0xc8, 0x102293b0, 0x170);
}

void PlayerInfluence::weighted_coaching(std::int8_t status, unsigned player_offset, unsigned coefficient_register, unsigned base_offset,
    unsigned fallback_offset, std::uint32_t coefficient_site, std::uint32_t rating_back, std::uint32_t adjustment_site) {
    using influence_detail::multiply_add_at;
    bool coached = status == 0;
    const auto controller = [&] {
        const auto side = actor.side();
        return actor.match() + std::uint32_t(std::int32_t(std::int8_t(side))) * 0xd8 + 0x7aac;
    };
    if (coached) coached = c.u32(controller() + 0x20) != 0;
    if (coached) coached = c.u32(c.u32(controller() + 0x20) + 0x1c) != 0;
    if (coached) {
        // The coach's skill sets the coefficient (F26 or F28, which the rating call saves); the rating
        // between the two staff then adjusts the attribute.
        const auto first = controller(), second = controller(), third = controller();
        c.put32(at(0x38), 0x43300000);
        const auto skill_low = biased(c.i8(c.u32(c.u32(first + 0x20) + 0x1c) + 0x2e));
        c.put32(at(0x3c), skill_low);
        const auto own = c.u32(c.u32(second + 0x20) + 0x1c);
        const auto other = c.u32(third + 0x20);
        const double skill = fp.fsubs(staged(skill_low), coefficient(0x80));
        c.set(4, c.u8(own + 0x41));
        const double weight = multiply_add_at<0x10229258, 0x1022981c>(coefficient_site, single(0x4c), skill, single(base_offset));
        c.set_f(coefficient_register, weight);
        c.set(3, c.u32(other + 0x1c));
        const auto low = biased(std::int32_t(std::int8_t(call(0x100d2f50, rating_back))) - 13);
        c.put32(at(0x40), 0x43300000); c.put32(at(0x44), low);
        const double relation = fp.fsubs(staged(low), coefficient(0x80));
        publish(player_offset, multiply_add_at<0x1022928c, 0x10229850>(adjustment_site, weight, relation, rating(player_offset)));
    } else {
        publish(player_offset, fp.frsp(fp.fadd(coefficient(fallback_offset), rating(player_offset))));
    }
}
}
