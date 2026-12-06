#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

void PlayerInfluence::coaching_effects(std::int8_t status) {
    // The controller and staff are reread at each original decision: an
    // external context query can change the actor's side or match.
    bool coached = status == 0;
    const auto controller = [&] {
        const auto side = actor.side();
        return actor.match() + std::uint32_t(std::int32_t(std::int8_t(side))) * 0xd8 + 0x7aac;
    };
    if (coached) coached = c.u32(controller() + 0x20) != 0;
    if (coached) coached = c.u32(c.u32(controller() + 0x20) + 0x1c) != 0;
    if (coached) {
        const auto first = controller(), second = controller();
        const auto own = c.u32(c.u32(first + 0x20) + 0x1c);
        const auto other = c.u32(second + 0x20);
        c.set(4, c.u8(own + 0x41)); c.set(3, c.u32(other + 0x1c));
        const auto low = biased(std::int32_t(std::int8_t(call(0x100d2f50, 0x10228780))) - 13);
        c.put32(at(0x38), 0x43300000); c.put32(at(0x3c), low);
        const double weighted =
            fp.multiply_add<0x102287ac>(coefficient(0x138), fp.fsubs(staged(low), coefficient(0x80)), rating(0x80));
        publish(0x80, fp.frsp(weighted));
    } else publish(0x80, fp.frsp(fp.fadd(coefficient(0x140), rating(0x80))));
    if (rating(0x80) < coefficient(0x88)) publish(0x80, single(0));
    if (role(0x102287f0) & 0x20 && role(0x10228800) & 0xc) publish(0x80, fp.frsp(fp.fmul(coefficient(0x148), rating(0x80))));
    const double scaled = fp.multiply_add<0x10228834>(rating(0x80), coefficient(0x28), coefficient(0x18));
    c.put32(at(0x38), 0x43300000);
    c.put32(at(0x40), 0x43300000);
    publish(0x80, fp.frsp(scaled));
    const auto profile = c.u32(actor.address + 0x70);
    const auto ability_low = biased(c.i16(actor.address + 0x3c));
    const auto trait_low = biased(std::int8_t(c.u8(profile + 0x23)));
    c.put32(at(0x44), ability_low); c.put32(at(0x3c), trait_low);
    double value = fp.fsub(staged(ability_low), coefficient(0x80));
    value = fp.multiply_add<0x10228888>(coefficient(0xc8), fp.fsub(staged(trait_low), coefficient(0x80)), value);
    value = fp.frsp(fp.multiply_add<0x1022888c>(coefficient(0x150), c.f(27), value));
    publish(0x90, fp.frsp(fp.fdiv(value, coefficient(0xb8))));
}
}
