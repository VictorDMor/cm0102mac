#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;
namespace {
// The original's signed division by ten (multiply-high by 0x66666667, shift, add the sign).
std::uint32_t divide_ten(std::uint32_t value) {
    const auto high = std::int32_t(std::uint64_t(std::int64_t(std::int32_t(value)) * 0x66666667) >> 32);
    const auto shifted = high >> 2;
    return std::uint32_t(shifted) + unsigned(shifted < 0);
}
}

void PlayerInfluence::contract_and_morale(std::int8_t status) {
    if (status == 0) {
        const auto club = side_club(std::int8_t(actor.side()) != 0);
        c.set(3, c.u32(c.toc(-0x7b7c))); c.set(4, c.u32(actor.address + 0x6c)); c.set(5, club);
        keep(c, {{27, call(0x10082f90, 0x10227918)}});
    } else keep(c, {{27, 0}});
    // The side's goal difference (match + 0x1e8 + side * 2) scales F30.
    const auto side = std::int32_t(std::int8_t(actor.side()));
    const auto confidence = c.i16(actor.address + 0x34);
    c.put32(at(0x50), 0x43300000);
    const auto difference = std::int32_t(c.i16(actor.match() + std::uint32_t(side * 2) + 0x1e8));
    const bool confident = confidence > 10;
    const auto low = biased(difference - 100);
    c.put32(at(0x54), low);
    const double factor = fp.frsp(fp.fadd(coefficient(0x10), fp.fdiv(fp.fsubs(staged(low), coefficient(0x80)), coefficient(0x100))));
    c.set_f(30, fp.fmuls(c.f(30), factor));

    auto morale = c.r(28);
    const auto temperament_adjustment = [&](unsigned field, bool deficit) {
        const auto staff = c.u32(actor.address + 0x6c);
        const bool composure = std::int8_t(c.u8(staff + 0x66)) > c.i8(staff + 0x64);
        const auto current = std::uint32_t(std::int32_t(c.i16(actor.address + field)));
        const auto amount = deficit ? 10u - current : 0u - current;
        const auto trait = std::uint32_t(std::int32_t(c.i8(c.u32(actor.address + 0x6c) + (composure ? 0x66 : 0x64))));
        morale += std::uint32_t(std::int32_t(std::int8_t(divide_ten(amount * (trait - 10)))));
    };
    if (confident) {
        // srawi/addze: the confidence divided by four, toward zero.
        const auto value = c.i16(actor.address + 0x34);
        const auto rounded = std::uint32_t(value >> 2) + unsigned(value < 0 && (std::uint32_t(value) & 3));
        morale += std::uint32_t(std::int32_t(std::int8_t(rounded)));
    } else temperament_adjustment(0x34, true);
    if (c.i16(actor.address + 0x32) < 0) temperament_adjustment(0x32, false);
    else {
        const auto pressure_adjustment = [&] {
            const auto staff = c.u32(actor.address + 0x6c);
            const auto pressure = std::uint32_t(std::int32_t(c.i16(actor.address + 0x32)));
            return divide_ten((std::uint32_t(std::int32_t(c.i8(staff + 0x67))) - 10) * pressure);
        };
        auto adjustment = pressure_adjustment();
        if (std::int32_t(adjustment) > 10) adjustment = 10;
        else adjustment = pressure_adjustment(); // The original repeats live reads.
        morale += std::uint32_t(std::int32_t(std::int8_t(adjustment)));
    }
    keep(c, {{28, morale}});
    const bool keeper = std::int16_t(role(0x10227af8)) == 1;
    const auto current = std::int8_t(morale);
    const auto lowest = keeper ? -5 : -10, highest = keeper ? 15 : 10;
    const auto clamped = current < lowest ? lowest : current <= highest ? std::int32_t(current) : highest;
    keep(c, {{28, std::uint32_t(std::int32_t(std::int8_t(clamped)))}});
}

void PlayerInfluence::fixture_pressure() {
    const auto side = std::int8_t(actor.side());
    if (c.i8(actor.match() + std::uint32_t(std::int32_t(side)) + 0x1c6) == 0) return;
    bool special = c.u32(actor.match() + 0x3118) != 0;
    if (special) {
        special = c.u8(c.u32(actor.match() + 0x3118) + 0x3a) == 8;
        if (!special) special = c.u8(c.u32(actor.match() + 0x3118) + 0x3a) == 10;
    }
    // Ordinary fixtures divide the result by a divisor that late-season ranks raise.
    double divisor = 0;
    if (!special) {
        divisor = single(0x24);
        bool increase = c.i8(actor.match()) == 0;
        if (increase) increase = c.i16(c.u32(c.u32(actor.match() + 0x3118) + 0x14) + 0x18) > 12;
        if (increase) {
            const auto match = actor.match();
            c.put32(at(0x50), 0x43300000);
            const auto low = biased(std::int32_t(c.i16(c.u32(c.u32(match + 0x3118) + 0x14) + 0x18)) - 10);
            c.put32(at(0x54), low);
            divisor = fp.fadds(divisor, fp.fdivs(fp.fsubs(staged(low), coefficient(0x80)), single(0x28)));
        }
    }
    // The two fixture kinds have the same integer staging and stack slots,
    // but retain distinct fused-operation sites.
    const auto staff = c.u32(actor.address + 0x6c);
    const auto live_side = std::int32_t(std::int8_t(actor.side()));
    const auto temperament = c.u8(staff + 0x67);
    const auto profile = c.u32(actor.address + 0x70);
    const auto match = actor.match();
    const auto profile_trait = c.u8(profile + 0x2c);
    const auto temperament_low = biased(std::int32_t(std::int8_t(temperament)) - 10);
    c.put32(at(0x64), temperament_low);
    const auto pressure_byte = c.u8(match + std::uint32_t(live_side) + 0x1c6);
    const auto profile_low = biased(std::int32_t(std::int8_t(profile_trait)) - 10);
    c.put32(at(0x60), 0x43300000);
    const auto pressure = biased(std::int8_t(pressure_byte));
    const double temperament_value = fp.fsubs(staged(temperament_low), coefficient(0x80));
    c.put32(at(0x5c), pressure);
    c.put32(at(0x58), 0x43300000);
    const double temperament_term = fp.fdiv(temperament_value, coefficient(0x48));
    c.put32(at(0x54), profile_low);
    const double pressure_value = fp.fsub(staged(pressure), coefficient(0x80));
    c.put32(at(0x50), 0x43300000);
    const double raised = fp.fadd(coefficient(0xb8), pressure_value);
    const double profile_value = fp.fsubs(staged(profile_low), coefficient(0x80));
    const double weighted = fp.fadd(coefficient(special ? 0x108 : 0xc0), fp.fmuls(single(0x20), fp.frsp(raised)));
    double x = fp.fsub(weighted, temperament_term);
    double f28;
    if (special) {
        x = fp.multiply_add<0x10227c70>(profile_value, coefficient(0x110), x);
        f28 = fp.frsp(fp.multiply_add<0x10227c74>(c.f(30), coefficient(0x28), x));
    } else {
        x = fp.multiply_add<0x10227da4>(profile_value, coefficient(0x110), x);
        f28 = fp.fdivs(fp.frsp(fp.multiply_add<0x10227da8>(c.f(30), coefficient(0x28), x)), divisor);
    }
    // Half the side's pressure (toward zero) joins it.
    const auto raw_pressure = c.i8(actor.match() + std::uint32_t(std::int32_t(std::int8_t(actor.side()))) + 0x1c6);
    c.put32(at(0x50), 0x43300000);
    const auto rounded = std::int32_t(raw_pressure) + std::int32_t(raw_pressure < 0);
    const auto half_low = biased(rounded >> 1);
    c.put32(at(0x54), half_low);
    const double half = fp.frsp(fp.fadd(coefficient(0xc0), fp.fsub(staged(half_low), coefficient(0x80))));
    f28 = fp.fmuls(fp.fadds(f28, half), single(0x2c));
    c.set_f(28, f28);
    if (std::int16_t(role(0x10227e14)) == 1) { f28 = fp.fdivs(f28, single(0x30)); c.set_f(28, f28); }
    if (f28 < coefficient(0x10)) c.set_f(28, single(0x34));
}
}
