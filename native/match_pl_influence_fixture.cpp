#include "match_pl_influence.hpp"

namespace cm::aot::match_pl {
using namespace guest;

std::int16_t PlayerInfluence::age_and_fixture_ratings() {
    using influence_detail::multiply_add_at;
    const auto first_low = biased(std::int8_t(c.u8(c.u32(actor.address + 0x70) + 0x3d)));
    const bool oldest = age > 38;
    const double first = fp.fsub(stage(0x38, first_low), coefficient(0x80));
    publish(0xdc, fp.frsp(fp.multiply_add<0x1022a3f0>(first, coefficient(0x28), c.f(25))));

    unsigned age_offset;
    std::uint32_t age_site;
    if (oldest) { age_offset = 0x1f8; age_site = 0x1022a430; }
    else if (age > 35) { age_offset = 0x208; age_site = 0x1022a47c; }
    else if (age > 33) { age_offset = 0x210; age_site = 0x1022a4c8; }
    else if (age < 20) { age_offset = 0x218; age_site = 0x1022a514; }
    else if (age < 24) { age_offset = 0x220; age_site = 0x1022a560; }
    else if (age < 30) { age_offset = 0x228; age_site = 0x1022a5ac; }
    else { age_offset = 0x70; age_site = 0x1022a5ec; }

    const auto ability_low = biased(c.i8(c.u32(actor.address + 0x70) + 0x3c));
    const double ability = fp.fsub(stage(0x38, ability_low), coefficient(0x80));
    publish(0xd8, fp.frsp(multiply_add_at<0x1022a430, 0x1022a47c, 0x1022a4c8, 0x1022a514, 0x1022a560, 0x1022a5ac, 0x1022a5ec>(
                      age_site, coefficient(0x200), ability, coefficient(age_offset))));

    const auto kind = c.i8(actor.match() + 1);
    unsigned fixture_penalty = 0;
    if (kind == 8) fixture_penalty = 0x30;
    else if (kind < 8) { if (kind == 1) fixture_penalty = 0x28; }
    else if (kind == 32) fixture_penalty = 0x110;
    if (fixture_penalty) publish(0xd8, fp.frsp(fp.fsub(rating(0xd8), coefficient(fixture_penalty))));

    // Young players gain when the fixture's club (+0x14) is the one its competition record (+0x1c) points to (+0x30)
    // and that club's rank is below 9.
    const bool young = age < 32;
    const auto fixture = c.u32(actor.match() + 0x3118);
    keep(c, {{20, fixture}});
    if (young && fixture != 0 && c.u32(fixture + 0x1c) != 0 && c.u32(c.u32(fixture + 0x1c) + 0x30) != 0 &&
        c.u32(fixture + 0x14) == c.u32(c.u32(fixture + 0x1c) + 0x30)) {
        const auto read_rank = [&] { return c.i16(c.u32(c.u32(fixture + 0x1c) + 0x30) + 0x18); };
        unsigned bonus = 0;
        if (read_rank() < 5) bonus = 0x168;
        else if (read_rank() < 9) bonus = 0x10;
        if (bonus) publish(0xd8, fp.frsp(fp.fadd(coefficient(bonus), rating(0xd8))));
    }

    const auto trait_low = biased(c.i8(c.u32(actor.address + 0x70) + 0x3f));
    publish(0xe4, fp.fsubs(stage(0x38, trait_low), coefficient(0x80)));

    const auto live_kind = c.i8(actor.match() + 1);
    auto capped = c.i8(c.u32(actor.address + 0x70) + 0x40);
    if (live_kind == 8) { if (capped > 17) capped = 17; }
    else if (live_kind < 8) {
        if (live_kind == 1) {
            if (capped == 20) capped = 19;
            else if (capped > 18) capped = 18;
        }
    } else if (live_kind == 32) { if (capped > 15) capped = 15; }

    const auto capped_low = biased(capped);
    c.put32(at(0x3c), capped_low);
    c.put32(at(0x38), 0x43300000);
    c.put32(at(0x40), 0x43300000);
    publish(0xe8, fp.fsubs(staged(capped_low), coefficient(0x80)));
    const auto last_low = biased(c.i8(c.u32(actor.address + 0x70) + 0x42));
    c.put32(at(0x44), last_low);
    publish(0xf0, fp.fsubs(staged(last_low), coefficient(0x80)));
    return std::int16_t(role(0x1022a814));
}
}
