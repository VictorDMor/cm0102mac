#pragma once
#include <array>
#include <bit>
#include <stdexcept>
#include "match_pl_detail.hpp"
#include "native_fp.hpp"

namespace cm::aot::match_pl {
// Guest activation for 0x10227460, also called by PlayerResponse. Native-first (2026-12-06): see
// match_pl_influence.cpp for what it still leaves.
class PlayerInfluence {
    guest::Cpu& c;
    guest::Frame frame;
    native_fp::Arithmetic fp;
    Player actor;
    const std::uint32_t floats, doubles;
    // TOC words the original keeps in r17-r19 and r22-r25 from its prologue on.
    std::uint32_t staff_table = 0, captain_list = 0, staff_count = 0;
    std::uint32_t pool_end = 0, pool_begin = 0, pool_seed = 0, pool_cursor = 0;
    std::int8_t age = 0;  // r26

    std::uint32_t at(unsigned offset) const { return frame.at(offset); }
    // The double an int-to-double staging pair (0x43300000, low) holds.
    static double staged(std::uint32_t low) { return std::bit_cast<double>(UINT64_C(0x4330000000000000) | low); }
    static std::uint32_t biased(std::int32_t value) { return std::uint32_t(value) ^ 0x80000000u; }
    // Both staging words at sp+slot, as the original stores them; returns the double they hold.
    double stage(unsigned slot, std::uint32_t low) {
        c.put32(at(slot), 0x43300000);
        c.put32(at(slot + 4), low);
        return staged(low);
    }
    // fctiwz stored to sp+slot (both words reach the stack image); returns the low word.
    std::uint32_t truncate_to(unsigned slot, unsigned fpr, double value) {
        const auto bits = fp.fctiwz(fpr, value);
        c.put64(at(slot), bits);
        return std::uint32_t(bits);
    }
    double coefficient(unsigned offset) const { return c.f64(doubles + offset); }
    double single(unsigned offset) const { return c.f32(floats + offset); }
    double rating(unsigned offset) const { return c.f32(actor.address + offset); }
    void publish(unsigned offset, double value) { c.put_f32(actor.address + offset, float(value)); }
    // `bl` to a generated routine; returns r3.
    std::uint32_t call(std::uint32_t target, std::uint32_t back) { c.call(target, back); return c.r(3); }
    // pow(base, exponent) through the glue; reloads r2 as the original does after it.
    double power(double base, double exponent, std::uint32_t back) {
        c.set_f(1, base); c.set_f(2, exponent);
        c.call(0x10780fc0, back);
        c.set(2, c.u32(at(0x14)));
        return c.f(1);
    }
    std::uint32_t role(std::uint32_t back);
    std::uint32_t other_role(std::uint32_t back);
    std::uint32_t roles_masked(std::uint32_t back);
    std::int8_t readiness(std::uint32_t back, std::uint32_t player);
    std::uint32_t side_club(bool away);

    std::uint32_t select_captain(std::int8_t side, std::uint32_t match, std::uint32_t back);
    void captain_effects();
    void contract_and_morale(std::int8_t status);
    void fixture_pressure();
    void initial_ability();
    void ability_penalty();
    void experience_penalty(std::int8_t status);
    void limit_ability();
    void publish_ability();
    void coaching_effects(std::int8_t status);
    void technical_attributes(std::int8_t status);
    void positional_attribute(double power_result);
    void leadership_attribute(std::int8_t status);
    std::int8_t late_ratings(double power_result);  // returns 0x101fedd0's answer
    void profile_ratings(std::int8_t status);
    std::int8_t fixture_rating(std::int8_t rating, std::int8_t kind, bool secondary);
    void publish_fixture_rating(std::int8_t rating, unsigned offset, std::uint32_t back, double base);
    void base_profile_ratings(double base);
    std::int16_t age_and_fixture_ratings();  // returns the role it reads last
    void contextual_ratings(std::int16_t role_now);
    void limit_contextual_ratings();
    void personality_rating();
    bool ordinary_player();
    void contract_adjustments();
    void relationship_adjustments();
    void contract_history();
    void scale_rating(unsigned field, unsigned coefficient);
    void scale_six(const std::array<unsigned, 6>& fields, const std::array<unsigned, 6>& coefficients);
    void contract_composure_penalty();
    bool contract_random_test(unsigned bound, std::uint32_t back);
    std::int8_t staff_trait(unsigned field);
    std::uint32_t relationship_query(bool opposite, bool controller, std::uint32_t target, std::uint32_t back);
    std::uint32_t captain_relationship(std::uint32_t lookup_back, std::uint32_t target, std::uint32_t back);
    void relationship_bonus();
    void relationship_penalty(unsigned secondary_field, bool loyalty);
    double aged_profile_rating(unsigned profile_offset);
    void weighted_coaching(std::int8_t status, unsigned player_offset, unsigned coefficient_register, unsigned base_offset,
        unsigned fallback_offset, std::uint32_t coefficient_site, std::uint32_t rating_back, std::uint32_t adjustment_site);
    void derived_attribute(unsigned profile_offset, unsigned player_offset, std::uint32_t multiply_site, unsigned penalty_weight = 0,
        bool subtract_penalty = true);
    void floor_attribute(unsigned player_offset);
    void role_attribute_scale(unsigned player_offset, std::uint32_t first_back, std::uint32_t second_back);
    void soften_attribute(unsigned player_offset, unsigned threshold, unsigned exponent, std::uint32_t power_back, bool club_gate = false);
public:
    PlayerInfluence(guest::Cpu&, std::uint32_t player);
    void run();
};

namespace influence_detail {
// A multiply-add whose site is chosen at run time among Sites, each with its own kind
// (native_fp::Arithmetic::multiply_add caches it per site).
template <std::uint32_t... Sites>
double multiply_add_at(std::uint32_t site, double a, double c, double b) {
    double result = 0;
    const bool found = ((site == Sites ? (result = native_fp::Arithmetic::multiply_add<Sites>(a, c, b), true) : false) || ...);
    if (!found) throw std::logic_error("MATCH_PL PlayerInfluence: unlisted multiply-add site");
    return result;
}
}
}
