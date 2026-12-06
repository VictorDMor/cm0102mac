#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

// After the first role query, the retained fixture (r20) can differ from the
// actor's live match if an external service updated the actor.
void PlayerInfluence::contextual_ratings(std::int16_t role_now) {
    const auto fixture = c.r(20);
    if (role_now != 1 && fixture != 0 && c.u32(fixture + 0x14) != 0 &&
        std::int32_t(c.u32(c.u32(fixture + 0x14))) == std::int32_t(c.u32(c.toc(-0x7b70)))) {
        if (c.u32(c.u32(actor.address + 0x6c) + 0xc) != 0) {
            bool shared_identity = true;
            for (const int identity : {-0x7a20, -0x653c, -0x74dc}) {
                const auto expected = c.u32(c.toc(identity));
                if (std::int32_t(c.u32(c.u32(c.u32(actor.address + 0x6c) + 0xc) + 0x68)) != std::int32_t(expected)) {
                    shared_identity = false;
                    break;
                }
            }
            if (!shared_identity) publish(0xf8, fp.fmuls(rating(0xf8), single(0x14)));
        }
        publish(0xa0, fp.fmuls(rating(0xa0), single(0x68)));
        publish(0xf4, fp.fmuls(rating(0xf4), single(0x68)));
        publish(0xbc, fp.fmuls(rating(0xbc), single(0x14)));
    }
    if (std::int16_t(role(0x1022a8f8)) != 1) {
        const auto profile = [&] { return c.u32(actor.address + 0x70); };
        bool limited = c.u8(profile() + 0xf) == 20;
        for (unsigned offset : {0x11u, 0x12u, 0x13u, 0x14u, 0x15u}) {
            if (!limited) break;
            limited = c.i8(profile() + offset) < (offset == 0x13 ? 15 : 10);
        }
        if (limited) limit_contextual_ratings();
    }
    personality_rating();
}

void PlayerInfluence::limit_contextual_ratings() {
    publish(0xa0, fp.fmuls(rating(0xa0), single(0x6c)));
    publish(0xf4, fp.fmuls(rating(0xf4), single(0x70)));
    struct Scale { unsigned rating, coefficient; };
    constexpr Scale scales[]{{0x98, 0x70}, {0x94, 0x70}, {0x80, 0x70}, {0xb0, 0x10}, {0xac, 0xc},
                             {0xd0, 8}, {0xc8, 8}, {0xe0, 0xc}, {0xbc, 0xc}};
    for (const auto& scale : scales) publish(scale.rating, fp.fmuls(rating(scale.rating), single(scale.coefficient)));
}

void PlayerInfluence::personality_rating() {
    const bool older = age >= 36;
    const unsigned staging = older ? 0x40 : 0x38;
    const auto trait_low = biased(c.i8(c.u32(actor.address + 0x70) + 0x44));
    const double trait = stage(staging, trait_low);
    const double profile_value = older ? fp.frsp(fp.fmul(coefficient(0x30), fp.fsub(trait, coefficient(0x80))))
                                       : fp.fsubs(trait, coefficient(0x80));
    const auto temperament = std::int32_t(std::int8_t(c.u8(c.u32(actor.address + 0x6c) + 0x67)));
    const auto personality_low = biased(std::int8_t(c.u8(actor.address + 0x103)));
    c.put32(at(0x50), 0x43300000);
    const auto halved = (temperament + std::int32_t(temperament < 0)) >> 1;
    c.put32(at(0x4c), personality_low);
    c.put32(at(0x48), 0x43300000);
    const auto temperament_low = biased(halved + 10);
    c.put32(at(0x54), temperament_low);
    const double personality = fp.fsubs(staged(personality_low), coefficient(0x80));
    const double divisor = fp.fsubs(staged(temperament_low), coefficient(0x80));
    const double sum = fp.fadds(profile_value, personality);
    const double value = fp.fsubs(sum, fp.fdivs(c.f(27), divisor));
    publish(0xf8, fp.frsp(fp.multiply_add<0x1022ab00>(c.f(29), coefficient(0x28), value)));
}
}
