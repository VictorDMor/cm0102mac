#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

// A relationship query between the player's staff record and the side's club (controller: the side's
// controller record) of his side or the opposite one. Returns r3.
std::uint32_t PlayerInfluence::relationship_query(bool opposite, bool controller, std::uint32_t target, std::uint32_t back) {
    const auto side = std::int8_t(actor.side());
    if (controller) {
        const auto match = actor.match();
        c.set(4, c.u32(actor.address + 0x6c));
        const auto controller_side = opposite ? std::int32_t(side == 0) : std::int32_t(side);
        c.set(3, c.u32(match + std::uint32_t(controller_side) * 0xd8 + 0x7aac + 0x20));
    } else {
        const bool away = opposite ? side == 0 : side != 0;
        c.set(4, c.u32(c.u32(actor.match() + 0x3118) + (away ? 0x20 : 0x1c)));
        c.set(3, c.u32(actor.address + 0x6c));
    }
    return call(target, back);
}

std::uint32_t PlayerInfluence::captain_relationship(std::uint32_t lookup_back, std::uint32_t target, std::uint32_t back) {
    const auto side = actor.side();
    const auto match = actor.match();
    keep(c, {{19, side}, {17, match}});
    const auto slot = std::int8_t(select_captain(std::int8_t(side), match, lookup_back));
    c.set(4, c.u32(actor.address + 0x6c));
    const auto captain = match + std::uint32_t(std::int32_t(slot)) * 0x1c4 + std::uint32_t(std::int32_t(std::int8_t(side))) * 0x2350 + 0x311c;
    c.set(3, c.u32(captain + 0x6c));
    return call(target, back);
}

void PlayerInfluence::relationship_bonus() {
    c.put32(at(0x38), 0x43300000);
    publish(0xf8, fp.fadds(single(0x3c), rating(0xf8)));
    const double current = rating(0x78);
    const auto gap = biased(25 - std::int32_t(c.i8(c.u32(actor.address + 0x6c) + 0x67)));
    c.put32(at(0x3c), gap);
    publish(0x78, fp.fadds(current, fp.fdivs(fp.fsubs(staged(gap), coefficient(0x80)), single(0x3c))));
}

void PlayerInfluence::relationship_penalty(unsigned secondary_field, bool loyalty) {
    const unsigned denominator = loyalty ? 0x5c : 0x3c;
    const auto base = loyalty ? 50 : 25;
    const auto staff = c.u32(actor.address + 0x6c);
    const auto temperament = std::int32_t(std::int8_t(c.u8(staff + 0x67)));
    const auto trait = loyalty ? std::int32_t(std::int8_t(c.u8(c.u32(actor.address + 0x6c) + 0x65))) : 0;
    c.put32(at(0x38), 0x43300000);
    const auto first_low = biased(base - temperament - trait);
    const double current = rating(0xf8);
    c.put32(at(0x40), 0x43300000);
    c.put32(at(0x3c), first_low);
    const double first = fp.fdivs(fp.fsubs(staged(first_low), coefficient(0x80)), single(denominator));
    publish(0xf8, fp.fsubs(current, first));
    const double secondary = rating(secondary_field);
    const auto second_temperament = std::int32_t(c.i8(c.u32(actor.address + 0x6c) + 0x67));
    const auto second_trait = loyalty ? std::int32_t(std::int8_t(c.u8(c.u32(actor.address + 0x6c) + 0x65))) : 0;
    const auto second_low = biased(base - second_temperament - second_trait);
    c.put32(at(0x44), second_low);
    const double second = fp.fdivs(fp.fsubs(staged(second_low), coefficient(0x80)), single(denominator));
    publish(secondary_field, fp.fsubs(secondary, second));
}

void PlayerInfluence::contract_history() {
    const auto contract = c.r(27);
    if (contract == 0) return;
    for (unsigned field : {0x10u, 0x14u}) {
        if (std::int32_t(c.u32(contract + field)) <= -1 || std::int32_t(c.u32(contract + 0xc)) <= 0) continue;
        const auto part_low = c.u32(contract + field) ^ 0x80000000;
        const auto whole_low = c.u32(contract + 0xc) ^ 0x80000000;
        c.put32(at(0x38), 0x43300000); c.put32(at(0x3c), part_low);
        c.put32(at(0x44), whole_low); c.put32(at(0x40), 0x43300000);
        const double part = fp.fmuls(single(0x80), fp.fsubs(staged(part_low), coefficient(0x80)));
        const double share = fp.fdivs(part, fp.fsubs(staged(whole_low), coefficient(0x80)));
        if (!(share > coefficient(0x230))) continue;

        c.put32(at(0x38), 0x43300000);
        const auto gap = biased(25 - std::int32_t(c.i8(c.u32(actor.address + 0x6c) + 0x67)));
        const double current = rating(0xe4);
        c.put32(at(0x3c), gap);
        const double change = fp.fdivs(fp.fmuls(share, fp.fsubs(staged(gap), coefficient(0x80))), single(0x44));
        publish(0xe4, field == 0x10 ? fp.fsubs(current, change) : fp.fadds(current, change));
    }
}

void PlayerInfluence::relationship_adjustments() {
    if (c.i8(c.u32(actor.match() + 0x3118) + 0x40) == 0) return;
    const auto accepted = [](std::uint32_t answer) { return std::int8_t(answer) != 0; };

    if (accepted(relationship_query(true, false, 0x100da050, 0x1022b258))) relationship_bonus();
    else if (accepted(relationship_query(true, false, 0x100da0b0, 0x1022b2ec))) relationship_penalty(0x78, true);

    if (accepted(relationship_query(true, true, 0x100d9580, 0x1022b3c4))) relationship_bonus();
    else if (accepted(relationship_query(true, true, 0x100d9520, 0x1022b450))) relationship_penalty(0x78, true);

    if (accepted(relationship_query(false, false, 0x100da0b0, 0x1022b524))) publish(0xf8, fp.fadds(single(0x3c), rating(0xf8)));
    else if (accepted(relationship_query(false, false, 0x100da050, 0x1022b56c))) {
        c.put32(at(0x38), 0x43300000);
        const auto gap = biased(25 - std::int32_t(c.i8(c.u32(actor.address + 0x6c) + 0x67)));
        const double current = rating(0xf8);
        c.put32(at(0x3c), gap);
        publish(0xf8, fp.fsubs(current, fp.fdivs(fp.fsubs(staged(gap), coefficient(0x80)), single(0x3c))));
    }

    const auto own_bonus = [&] {
        publish(0xf8, fp.fadds(single(0x3c), rating(0xf8)));
        publish(0xe4, fp.fadds(single(0x3c), rating(0xe4)));
    };
    if (accepted(relationship_query(false, true, 0x100d9580, 0x1022b5d8))) relationship_penalty(0xe4, false);
    else if (accepted(relationship_query(false, true, 0x100d9520, 0x1022b688))) own_bonus();
    if (accepted(captain_relationship(0x1022b718, 0x100d9580, 0x1022b740))) relationship_penalty(0xe4, false);
    else if (accepted(captain_relationship(0x1022b834, 0x100d9520, 0x1022b85c))) own_bonus();
    contract_history();
}
}
