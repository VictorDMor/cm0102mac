#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

void PlayerInfluence::ability_penalty() {
    const auto ability_low = biased(c.i16(actor.address + 0x3c));
    const auto tendency = biased(std::int8_t(c.u8(actor.address + 0x11c)));
    c.put32(at(0x40), 0x43300000); c.put32(at(0x44), ability_low);
    const double ability = fp.fsub(staged(ability_low), coefficient(0x80));
    c.put32(at(0x3c), tendency); c.put32(at(0x38), 0x43300000);
    const double tendency_value = fp.fsubs(staged(tendency), coefficient(0x80));
    double capped;
    if (ability > coefficient(0x120)) {
        const auto low = biased(c.i16(actor.address + 0x3c));
        c.put32(at(0x48), 0x43300000); c.put32(at(0x4c), low);
        capped = fp.fsub(staged(low), coefficient(0x80));
    } else capped = coefficient(0x120);
    c.set_f(27, fp.fdivs(fp.fmuls(tendency_value, fp.frsp(capped)), single(0x38)));
}

void PlayerInfluence::initial_ability() {
    const auto profile = c.u32(actor.address + 0x70);
    const auto staff = c.u32(actor.address + 0x6c);
    const auto trait = c.u8(profile + 0x21);
    c.put32(at(0x50), 0x43300000);
    bool ordinary = staff == 0;
    const auto trait_low = biased(std::int8_t(trait));
    c.put32(at(0x54), trait_low);
    const double f26 = fp.fsubs(staged(trait_low), coefficient(0x80));
    c.set_f(26, f26);
    const double f28 = c.f(28), f30 = c.f(30);
    if (!ordinary) {
        const auto count = c.u32(staff_count);
        ordinary = std::int32_t(c.u32(c.u32(actor.address + 0x6c))) < std::int32_t(count);
    }
    if (ordinary) {
        // The staff table byte goes to the stack unbiased: the original stages it with the bias already in place.
        const auto own_profile = c.u32(actor.address + 0x70);
        const auto id = c.u32(c.u32(actor.address + 0x6c));
        const auto ability_low = biased(c.i16(own_profile + 4));
        const auto personality = std::int32_t(std::int8_t(c.u8(actor.address + 0x103)));
        c.put32(at(0x5c), ability_low);
        const auto table = c.u32(staff_table);
        c.put32(at(0x58), 0x43300000);
        const double ability = fp.fsub(staged(ability_low), coefficient(0x80));
        const auto table_byte = c.u8(table + id * 100 + 0xa);
        c.put32(at(0x64), table_byte);
        const auto rounded = personality + std::int32_t(std::uint32_t(personality) >> 31);
        const auto half_low = biased(rounded >> 1);
        c.put32(at(0x60), 0x43300000);
        double value = fp.multiply_add<0x10227eec>(coefficient(0x118), f30, ability);
        c.put32(at(0x54), half_low);
        value = fp.fsub(value, f28);
        c.put32(at(0x50), 0x43300000);
        const double table_value = fp.fsub(staged(table_byte), coefficient(0xf0));
        value = fp.fsub(value, table_value);
        value = fp.fadd(fp.fsub(staged(half_low), coefficient(0x80)), value);
        c.put16(actor.address + 0x3c, truncate_to(0x68, 0, value));
    } else {
        const auto ability_low = biased(c.i16(c.u32(actor.address + 0x70) + 4));
        const double ability = fp.fsub(stage(0x38, ability_low), coefficient(0x80));
        const double value = fp.fsub(fp.multiply_add<0x102280ec>(coefficient(0x118), f30, ability), f28);
        c.put16(actor.address + 0x3c, truncate_to(0x40, 0, value));
    }
    const auto club = side_club(std::int8_t(actor.side()) != 0);
    c.set(3, c.u32(actor.address + 0x6c)); c.set(4, club);
    const auto result = std::int32_t(std::int8_t(call(0x100ca010, ordinary ? 0x10227f54 : 0x10228130)));
    const auto half_result = (result + std::int32_t(std::uint32_t(result) >> 31)) >> 1;
    if (ordinary) {
        // The sum of personality, morale, half the morale byte less five and half the answer, against the target.
        const auto personality_low = biased(c.i8(actor.address + 0x103));
        const auto morale_byte = std::int32_t(std::int8_t(c.u8(actor.address + 0x17)));
        c.put32(at(0x44), personality_low);
        const auto morale_low = biased(std::int8_t(c.r(28)));
        c.put32(at(0x40), 0x43300000);
        const auto half_morale_low = biased(((morale_byte + std::int32_t(std::uint32_t(morale_byte) >> 31)) >> 1) - 5);
        const auto result_low = biased(half_result);
        const double personality_value = fp.fsubs(staged(personality_low), coefficient(0x80));
        const double base = fp.fsubs(f26, f28);
        const auto target_low = biased(c.i8(actor.address + 0x11b));
        c.put32(at(0x4c), morale_low);
        double sum = fp.fadds(personality_value, base);
        c.put32(at(0x48), 0x43300000);
        c.put32(at(0x7c), half_morale_low);
        const double morale = fp.fsubs(staged(morale_low), coefficient(0x80));
        c.put32(at(0x78), 0x43300000);
        sum = fp.fadds(morale, sum);
        c.put32(at(0x74), result_low);
        sum = fp.fadds(fp.fsubs(staged(half_morale_low), coefficient(0x80)), sum);
        c.put32(at(0x70), 0x43300000);
        c.put32(at(0x3c), target_low);
        const double answer = fp.fsubs(staged(result_low), coefficient(0x80));
        c.put32(at(0x38), 0x43300000);
        sum = fp.fadds(sum, answer);
        if (sum < fp.fsubs(staged(target_low), coefficient(0x80))) ability_penalty();
    } else {
        const auto target_low = biased(c.i8(actor.address + 0x11b));
        const auto result_low = biased(half_result);
        c.put32(at(0x48), 0x43300000);
        const double base = fp.fsubs(f26, f28);
        c.put32(at(0x4c), result_low);
        c.put32(at(0x54), target_low);
        const double answer = fp.fsubs(staged(result_low), coefficient(0x80));
        c.put32(at(0x50), 0x43300000);
        const double sum = fp.fadds(base, answer);
        if (sum > fp.fsubs(staged(target_low), coefficient(0x80))) ability_penalty();
    }
}
}
