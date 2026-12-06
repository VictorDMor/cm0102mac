#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;
void PlayerInfluence::experience_penalty(std::int8_t status) {
    double f27 = c.f(27);
    if (status != 0 && std::int16_t(role(0x10228230)) != 1) { f27 = fp.fadds(single(0x3c), f27); c.set_f(27, f27); }
    const auto morale = std::int32_t(std::int8_t(c.u8(actor.address + 0x17)));
    const auto target = std::int32_t(std::int8_t(c.u8(actor.address + 0x11b)));
    const auto ability_low = biased(c.i16(actor.address + 0x3c));
    c.put32(at(0x40), 0x43300000);
    const auto adjustment = std::uint32_t(target) * std::uint32_t(morale - 10);
    c.put32(at(0x3c), ability_low);
    c.put32(at(0x38), 0x43300000);
    c.put32(at(0x44), adjustment ^ 0x80000000);
    const double ability = fp.fsubs(staged(ability_low), coefficient(0x80));
    const double change = fp.frsp(fp.fdiv(fp.fsubs(staged(adjustment ^ 0x80000000), coefficient(0x80)), coefficient(0x120)));
    c.put16(actor.address + 0x3c, truncate_to(0x48, 0, fp.fadds(ability, change)));

    // Young players at clubs far above their reputation lose more.
    const auto fixture = [&] { return c.u32(actor.match() + 0x3118); };
    if (fixture() == 0) return;
    if (c.u32(fixture() + 0x14) == 0) return;
    if (c.u8(fixture() + 0x3a) == 6) return;
    if (c.i16(c.u32(fixture() + 0x14) + 0x18) == 0) return;
    if (c.u32(actor.address + 0x6c) != 0) {
        const auto count = c.u32(staff_count);
        if (std::int32_t(c.u32(c.u32(actor.address + 0x6c))) >= std::int32_t(count)) return;
    }
    const auto staff_age = [&] { return std::int8_t(c.i16(c.u32(actor.address + 0x6c) + 0x5c)); };
    if (staff_age() >= 24) return;
    const auto staff = c.u32(actor.address + 0x6c);
    const auto rank = c.i16(c.u32(fixture() + 0x14) + 0x18);
    const auto profile = c.u32(actor.address + 0x70);
    const auto ambition = std::int32_t(std::int8_t(c.u8(staff + 0x66)));
    const auto reputation = c.i8(profile + 0xf);
    const auto competition = std::int32_t(std::int16_t(std::uint32_t(std::int32_t(rank)) * 500));
    auto expected = std::int32_t(std::int16_t(std::uint32_t(ambition) * 150));
    if (reputation != 20) {
        if (staff_age() > 21) expected = std::int16_t(expected + 750);
        else if (staff_age() > 18) expected = std::int16_t(expected + 250);
    }
    if (competition - expected <= 4500) return;
    if (std::int32_t(c.i16(c.u32(actor.address + 0x70) + 0xc)) >= competition - expected) return;
    const auto shortfall = std::uint32_t(std::int32_t(c.i16(c.u32(actor.address + 0x70) + 0xc))) - std::uint32_t(competition);
    const auto gap = std::uint32_t(expected) + shortfall;
    keep(c, {{20, gap}});
    const bool keeper = std::int16_t(role(0x1022840c)) == 1;
    unsigned offset;
    if (std::int32_t(gap) > 2500) offset = keeper ? 0x3c : 0x44;
    else if (keeper) offset = 0x40;
    else offset = std::int32_t(gap) > 1250 ? 0x3c : 0x40;
    c.set_f(27, fp.fadds(single(offset), f27));
}

void PlayerInfluence::limit_ability() {
    if (std::int16_t(role(0x10228470)) == 1) {
        // A keeper keeps at least 80% (doubles + 0x30) of the profile's ability.
        const auto minimum = [&] {
            const auto low = biased(c.i16(c.u32(actor.address + 0x70) + 4));
            c.put32(at(0x38), 0x43300000); c.put32(at(0x3c), low);
            return truncate_to(0x40, 0, fp.fmul(coefficient(0x30), fp.fsub(staged(low), coefficient(0x80))));
        };
        const auto profile = c.u32(actor.address + 0x70);
        const auto low = biased(c.i16(profile + 4));
        c.put32(at(0x38), 0x43300000); c.put32(at(0x3c), low);
        const auto current = std::int32_t(c.i16(actor.address + 0x3c));
        const auto floor = truncate_to(0x40, 0, fp.fmul(coefficient(0x30), fp.fsub(staged(low), coefficient(0x80))));
        if (current < std::int16_t(floor)) c.put16(actor.address + 0x3c, minimum());
        bool real_player = c.u32(actor.address + 0x6c) == 0;
        if (!real_player) {
            const auto count = c.u32(staff_count);
            real_player = std::int32_t(c.u32(c.u32(actor.address + 0x6c))) < std::int32_t(count);
        }
        if (real_player && c.i16(actor.address + 0x3c) < 8) c.put16(actor.address + 0x3c, 8);
    }
    if (std::int16_t(role(0x1022853c)) == 1) {
        const auto current = std::int32_t(c.i16(actor.address + 0x3c));
        const auto ceiling = std::int32_t(c.i16(c.u32(actor.address + 0x70) + 6));
        if (current > std::int16_t(ceiling + 10))
            c.put16(actor.address + 0x3c, std::uint32_t(std::int32_t(c.i16(c.u32(actor.address + 0x70) + 6))) + 10);
    } else {
        const auto current = c.i16(actor.address + 0x3c);
        const auto ceiling = c.i16(c.u32(actor.address + 0x70) + 6);
        if (current > ceiling)
            c.put16(actor.address + 0x3c, std::uint32_t(std::int32_t(c.i16(c.u32(actor.address + 0x70) + 6))));
    }
}

void PlayerInfluence::publish_ability() {
    const auto low = biased(c.i16(actor.address + 0x3c));
    c.put32(at(0x38), 0x43300000);
    const bool veteran = age > 36;
    c.put32(at(0x3c), low);
    const double scaled = fp.multiply_add<0x102285dc>(coefficient(0x28), fp.fsub(staged(low), coefficient(0x80)), coefficient(0x128));
    c.put16(actor.address + 0x3c, truncate_to(0x40, 0, scaled));
    // r28: whether the published ability is below 150 (the original's sign trick).
    const auto ability = std::uint32_t(std::int32_t(c.i16(actor.address + 0x3c)));
    const auto comparison = ability ^ 150u;
    const auto half = std::uint32_t(std::int32_t(comparison) >> 1);
    keep(c, {{28, (half - (comparison & ability)) >> 31}});
    const auto profile = c.u32(actor.address + 0x70);
    double endurance;
    if (veteran) {
        c.put32(at(0x48), 0x43300000);
        const auto endurance_low = biased(c.i8(profile + 0x1e));
        c.put32(at(0x4c), endurance_low);
        endurance = fp.frsp(fp.fmul(coefficient(0x30), fp.fsub(staged(endurance_low), coefficient(0x80))));
    } else {
        c.put32(at(0x50), 0x43300000);
        const auto endurance_low = biased(c.i8(profile + 0x1e));
        c.put32(at(0x54), endurance_low);
        endurance = fp.fsubs(staged(endurance_low), coefficient(0x80));
    }
    const auto published_low = biased(c.i16(actor.address + 0x3c));
    c.put32(at(0x58), 0x43300000); c.put32(at(0x5c), published_low);
    double value = fp.fsub(staged(published_low), coefficient(0x80));
    value = fp.multiply_add<0x10228694>(coefficient(0xc8), endurance, value);
    value = fp.frsp(fp.multiply_add<0x10228698>(coefficient(0x130), c.f(27), value));
    publish(0x80, fp.frsp(fp.fdiv(value, coefficient(0xb8))));
}
}
