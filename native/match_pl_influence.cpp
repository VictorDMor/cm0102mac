#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

// 0x10227460, native-first (2026-12-06): native locals and native_fp arithmetic, the same operations in the same
// order and precision (multiply-adds rounded once at their original sites), no CR, XER, FPSCR status or volatile
// register images. What it still leaves, for the per-reader stack contract:
// - The 0x100 frame with the original's prologue saves (r17-r31, f25-f31), LR word and back chain.
// - Every staging and fctiwz word in its frame, as the original stores them.
// - r17-r31 and f25-f31 hold the original's values at each call out: callees save them where stale readers find
//   them (the role lookups' saves reach BlockMoveData; rating_c and MAIN read the frames of 0x100ca010 and
//   0x100d9520, which run at the original stack pointer).
// - Each call out gets the argument registers its callee reads (tools/register_contract.py); the MATCH_PL
//   rewrites it calls directly get r3 and the link register (enter).
// Its caller reads nothing it leaves in volatile registers (register_contract.py --after).
PlayerInfluence::PlayerInfluence(Cpu& cpu, std::uint32_t player)
    : c(cpu), frame(c, 0x10227460, 0x100, {.first_gpr = 17, .gpr_offset = -0x7c, .first_fpr = 25}),
      fp(c), actor{c, player}, floats(c.toc(-0x51e0)), doubles(c.toc(-0x51e8)) {
    staff_table = c.toc(-0x7b9c); captain_list = c.toc(-0x7a6c); staff_count = c.toc(-0x7be4);
    pool_seed = c.toc(-0x7b90); pool_begin = c.toc(-0x7b8c); pool_end = c.toc(-0x7b88); pool_cursor = c.toc(-0x7b84);
    keep(c, {{31, player}, {29, floats}, {28, 0}});
    const auto staff = c.u32(player + 0x6c);
    keep(c, {{21, actor.side()}});
    age = std::int8_t(c.i16(staff + 0x5c));
    keep(c, {{17, staff_table}, {18, captain_list}, {26, std::uint32_t(std::int32_t(age))}, {19, staff_count},
        {30, doubles}, {24, pool_seed}, {23, pool_begin}, {22, pool_end}, {25, pool_cursor}});
    const double zero = single(0);
    for (unsigned reg : {31u, 30u, 29u, 28u, 27u}) c.set_f(reg, zero);
    keep(c, {{20, actor.match()}});
}

std::uint32_t PlayerInfluence::role(std::uint32_t back) {
    enter(c, back, {actor.address}); current_role(c, actor.address);
    return c.r(3);
}
std::uint32_t PlayerInfluence::other_role(std::uint32_t back) {
    enter(c, back, {actor.address}); secondary_role(c, actor.address);
    return c.r(3);
}
std::uint32_t PlayerInfluence::roles_masked(std::uint32_t back) {
    enter(c, back, {actor.address}); both_roles_masked(c, actor.address);
    return c.r(3);
}
std::int8_t PlayerInfluence::readiness(std::uint32_t back, std::uint32_t player) {
    enter(c, back, {player}); readiness_rating(c, player);
    return std::int8_t(c.r(3));
}
// The side's club in the live fixture (home 0x1c, away 0x20).
std::uint32_t PlayerInfluence::side_club(bool away) {
    return c.u32(c.u32(actor.match() + 0x3118) + (away ? 0x20 : 0x1c));
}

std::uint32_t PlayerInfluence::select_captain(std::int8_t side, std::uint32_t match, std::uint32_t back) {
    // Each lookup rereads the fixture and side-specific status/club. The second
    // lookup may select a different record after the intervening readiness call.
    const auto unset = c.i8(c.u32(match + 0x3118) + (side ? 0x41 : 0x40)) == 0;
    const auto club = c.u32(c.u32(match + 0x3118) + (side != 0 ? 0x20 : 0x1c));
    c.set(3, c.u32(captain_list)); c.set(4, club); c.set(5, unset); c.set(6, 0);
    return call(0x103b0a00, back);
}

void PlayerInfluence::captain_effects() {
    const auto first = std::int8_t(select_captain(std::int8_t(c.r(21)), c.r(20), 0x1022752c));
    const auto candidate = c.r(20) + std::uint32_t(std::int32_t(first)) * 0x1c4 +
                           std::uint32_t(std::int32_t(std::int8_t(c.r(21)))) * 0x2350 + 0x311c;
    keep(c, {{27, candidate}});
    if (candidate == 0 || c.u32(candidate + 0x70) == 0) return;

    // The captain's readiness against the ability of the side's selected captain.
    const auto readiness_low = biased(readiness(0x10227564, candidate));
    c.put32(at(0x78), 0x43300000); keep(c, {{20, actor.side()}}); c.put32(at(0x7c), readiness_low);
    const double captain_readiness = fp.fsub(staged(readiness_low), coefficient(0x80));
    keep(c, {{21, actor.match()}});
    double f30 = fp.frsp(fp.fdiv(fp.fsub(captain_readiness, coefficient(0xd0)), coefficient(0xf8)));
    c.set_f(30, f30);

    const auto slot = std::int8_t(select_captain(std::int8_t(c.r(20)), c.r(21), 0x10227600));
    const auto side = std::int8_t(c.r(20));
    const auto leadership = biased(c.i8(c.u32(candidate + 0x70) + 0x39));
    c.put32(at(0x70), 0x43300000);
    c.put32(at(0x68), 0x43300000);
    const auto selected = c.r(21) + std::uint32_t(std::int32_t(side)) * 0x2350 + std::uint32_t(std::int32_t(slot)) * 0x1c4 + 0x311c;
    c.put32(at(0x74), leadership);
    const auto ability = c.i16(c.u32(selected + 0x70) + 4);
    const double leadership_value = fp.fsub(staged(leadership), coefficient(0x80));
    c.put32(at(0x6c), biased(ability));
    const double ability_value = fp.fsub(staged(biased(ability)), coefficient(0x80));
    const double weighted = fp.frsp(fp.multiply_add<0x10227674>(coefficient(0xc8), leadership_value, ability_value));
    double f26 = fp.frsp(fp.fdiv(weighted, coefficient(0xb8)));
    if (coefficient(0x88) > f26) f26 = coefficient(0x88);
    else if (coefficient(0x40) < f26) f26 = coefficient(0x40);
    f26 = fp.frsp(f26);
    c.set_f(26, f26);

    const auto second_low = biased(readiness(0x102276b0, candidate));
    c.put32(at(0x60), 0x43300000); c.put32(at(0x64), second_low);
    double f31 = fp.frsp(fp.fdiv(fp.fmuls(f26, fp.fsubs(staged(second_low), coefficient(0x80))), coefficient(0x38)));
    c.set_f(31, f31);
    double f29;
    enter(c, 0x102276e8, {candidate}); current_role(c, candidate);
    if (std::int16_t(c.r(3)) == 1) {
        const auto low = biased(readiness(0x102276fc, candidate) - 20);
        c.put32(at(0x58), 0x43300000); c.put32(at(0x5c), low);
        f29 = fp.frsp(fp.fmul(fp.fsubs(staged(low), coefficient(0x80)), coefficient(0x28)));
    } else {
        const auto own = readiness(0x10227738, candidate);
        c.put32(at(0x50), 0x43300000);
        const auto composure = c.i8(c.u32(candidate + 0x70) + 0x44);
        const auto product = std::uint32_t(std::int32_t(composure)) * std::uint32_t(std::int32_t(own));
        c.put32(at(0x54), product ^ 0x80000000);
        const double scaled = fp.fdiv(fp.fsubs(staged(product ^ 0x80000000), coefficient(0x80)), coefficient(0x40));
        f29 = fp.frsp(fp.fmul(fp.frsp(fp.fsub(scaled, coefficient(0xd0))), coefficient(0x28)));
    }
    c.set_f(29, f29);
    const auto candidate_age = std::int32_t(std::int8_t(c.i16(c.u32(candidate + 0x6c) + 0x5c)));
    unsigned first_weight = 0, second_weight = 0;
    if (candidate_age < 18) { first_weight = 8; second_weight = 0xc; }
    else if (candidate_age < 21) { first_weight = 0xc; second_weight = 0x10; }
    else if (candidate_age < 24) { first_weight = second_weight = 0x14; }
    if (first_weight) {
        const double a = single(first_weight), b = single(second_weight), d = single(second_weight);
        f30 = fp.fmuls(f30, a); f29 = fp.fmuls(f29, b); f31 = fp.fmuls(f31, d);
        c.set_f(30, f30); c.set_f(29, f29); c.set_f(31, f31);
    } else if (candidate_age > 30 && candidate_age < 36) {
        f30 = fp.fmuls(f30, single(0x18)); c.set_f(30, f30);
    }
    const auto candidate_staff = c.u32(candidate + 0x6c);
    c.set(3, c.toc(-0x7b80)); c.set(4, c.u32(candidate_staff + 0x4c)); c.set(5, c.u32(candidate_staff + 0x50));
    const auto days = std::int32_t(call(0x10718130, 0x10227840));
    const auto loyalty = c.i8(c.u32(candidate + 0x6c) + 0x65);
    if (days < 500 - std::int32_t(loyalty) * 10) { f30 = fp.fmuls(f30, single(0x14)); c.set_f(30, f30); }
    if (c.i8(c.u32(candidate + 0x6c) + 0x67) >= 10) return;
    c.put32(at(0x50), 0x43300000);
    const auto temperament = biased(c.i8(c.u32(candidate + 0x6c) + 0x67));
    c.put32(at(0x54), temperament);
    const double factor = fp.fadds(single(0x14), fp.fdivs(fp.fsubs(staged(temperament), coefficient(0x80)), single(0x1c)));
    c.set_f(30, fp.fmuls(f30, factor));
}

void PlayerInfluence::run() {
    captain_effects();
    c.set(3, side_club(std::int8_t(actor.side()) != 0));
    contract_and_morale(std::int8_t(call(0x100c7d00, 0x102278dc)));
    fixture_pressure(); initial_ability();
    c.set(3, c.u32(actor.address + 0xfc));
    experience_penalty(std::int8_t(call(0x100c7d00, 0x10228220)));
    limit_ability(); publish_ability();
    c.set(3, side_club(std::int8_t(actor.side()) != 0));
    c.set({{4, 0}, {5, 1}, {6, 0}, {7, 0}});
    coaching_effects(std::int8_t(call(0x1014c2e0, 0x102286e4)));
    const auto opponent = std::int8_t(actor.side()) == 0;
    c.set(3, actor.match()); c.set(4, opponent);
    technical_attributes(std::int8_t(call(0x101fee30, 0x102288bc)));
    positional_attribute(power(rating(0xb8), coefficient(0x198), 0x10228e18));
    const auto opposite = std::int8_t(actor.side()) == 0;
    c.set(3, actor.match()); c.set(4, opposite);
    leadership_attribute(std::int8_t(call(0x101fee30, 0x102293f8)));
    profile_ratings(late_ratings(power(rating(0xd0), coefficient(0x198), 0x1022987c)));
    contextual_ratings(age_and_fixture_ratings());
    if (!ordinary_player()) return;
    contract_adjustments();
    relationship_adjustments();
}
}
