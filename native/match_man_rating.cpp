// MATCH_MAN.CPP rating block (match_man_rating.hpp).
#include "match_man_rating.hpp"
#include "match_man_rating_detail.hpp"
#include "guest_values.hpp"
#include "native_fp.hpp"
#include <bit>

namespace cm::aot::match_man {
namespace {
using guest::Frame;

// The values as registers hold them after extsb, extsh.
constexpr std::int32_t s8(std::uint32_t value) { return std::int8_t(value); }
constexpr std::int32_t s16(std::uint32_t value) { return std::int16_t(value); }
constexpr std::uint32_t reg(std::int32_t value) { return std::uint32_t(value); }

// The pool at TOC -0x5278 (r31): double constants, read by offset.
namespace pool {
constexpr std::uint32_t conversion = 0x90;       // 2^52 + 2^31, for the int-to-double idiom
constexpr std::uint32_t rounding = 0x210;        // added to the scaled judging value before truncation (inferred)
constexpr std::uint32_t noise_divisor = 0x2a8;   // the noise is the seed's remainder over this (inferred)
}
// The pool at TOC -0x527c: a single-precision tuning value, read at +0x24.
constexpr std::uint32_t lucky_scale = 0x24;

constexpr std::uint32_t known_scale = 50;
// 0x100cdef0 and 0x100d2f50 (DATABASE.CPP).
constexpr std::uint32_t estimate_of = 0x100cdef0, attribute_rating = 0x100d2f50;

// The common ending of the blend: the true value `base` of the player and the
// judge's `estimate` are mixed by the skill, with a noise whose span narrows as
// the skill rises, and the divisions by 20 are the original's mulhw idiom.
// Wrapping 32-bit arithmetic, as the registers.
std::int32_t blend(std::int32_t seed, std::uint32_t skill, std::uint32_t estimate, std::int32_t base) {
    const std::int32_t level = s8(skill);                  // 1 to 20 (or any lower byte)
    const std::int32_t room = 21 - level;                  // subfic r10
    const std::int32_t span = room * 2;                    // rlwinm r9: always 2 or more
    const std::int32_t remainder = seed % span;            // divw, mullw, subf
    const std::int32_t weight = s8(reg(level / 2 + 10));   // srawi 1 with the sign added: rounds to zero
    const std::int32_t noise = s16(reg(remainder - room));
    const std::uint32_t mixed = reg(weight) * reg(base + noise) + reg(s16(estimate)) * reg(20 - weight);
    return s16(reg(std::int32_t(mixed) / 20));             // mulhw by 0x66666667, srawi 3: a division
}
}

// Native-first (2026-12-05): native locals and native_fp arithmetic, the same operations in the same order and
// precision, no CR, FPSCR status or register images. What stale-stack readers need stays: the original frame
// (0x80) with its prologue saves of r23-r31 and f31, and the conversion and truncation words at sp+0x38/0x40 as
// the original writes them (stack_contract.py: readers in SPAIN_RULES, SHORTLIST_MANAGER, BlockMoveData and
// rating_c). Before each call out r23-r31 (and f31 for the third) hold the original's values: the callees save
// them where stale readers find them. Callers read r3 (register_contract.py --after).
std::int32_t judged_ability(Cpu& c, std::uint32_t judge, std::uint32_t person_record, std::uint32_t kind,
                            std::int16_t known, std::uint32_t club) {
    constexpr std::uint32_t entry = 0x10219e40;
    // r23-r31 at -0x34 (not the stmw default: a word of padding under f31).
    Frame frame(c, entry, 0x80, {.first_gpr = 23, .gpr_offset = -0x34, .first_fpr = 31});
    native_fp::Arithmetic fp(c);
    const auto pool_address = c.toc(-0x5278);
    const auto seed_global = c.toc(-0x7450);
    const bool current = s8(kind) == std::int32_t(current_kind);
    // The noise seed: the person's id plus a global word (inferred: the day), plus the judge's id below.
    auto seed = c.u32(person_record + person::id) + c.u32(seed_global);
    std::uint32_t estimate = c.r(26), age_penalty = c.r(27), staff = 0;  // r26/r27 keep the caller's values until set
    // r23-r31 as the original holds them at a call out.
    const auto hold = [&] {
        c.set(23, judge); c.set(24, person_record); c.set(25, kind); c.set(26, estimate); c.set(27, age_penalty);
        c.set(28, seed); c.set(29, 1); c.set(30, staff); c.set(31, pool_address);
    };

    // The estimate: the given one, else the judge's (or the club's judge's) own, over 50.
    if (known > -1) {
        estimate = reg(known / std::int32_t(known_scale));
    } else {
        const std::uint32_t asked = judge ? judge : c.u32(club + rating_club::default_judge);
        hold();
        c.set({{3, person_record}, {4, asked}, {5, 0}});
        c.call(estimate_of, judge ? 0x10219eb0 : 0x10219ee4);
        estimate = reg(s16(c.r(3)) / std::int32_t(known_scale));  // mulhw by 0x51eb851f, srawi 4
    }

    const auto data = [&] { return c.u32(person_record + person::player); };
    if (current) {
        age_penalty = 0;
    } else {
        // Years past 26 (goalkeepers) or 23, as signed bytes: used only to lower a potential estimate below.
        const bool goalkeeper = c.u8(data() + player_data::goalkeeper_rating) == 20;
        const auto age = std::int8_t(c.i16(person_record + person::age));
        age_penalty = reg(std::int8_t(age - (goalkeeper ? 0x1a : 0x17)));
    }

    if (judge) {
        staff = c.u32(judge + person::staff);
        seed += c.u32(judge + person::id);
        // A judge of a current ability whose estimate is above 50 sometimes sees the true value: when the judging
        // skill, as a bonus over 10, raises the estimate above the seed's remainder over 200 (inferred reading).
        if (staff && current && s16(estimate) > 50) {
            hold();
            c.set({{3, staff}, {4, c.u8(staff + staff_data::judging_current)}});
            c.call(attribute_rating, 0x10219f8c);
            const std::int32_t bonus = s8(c.r(3)) - 10;
            if (s16(estimate) + bonus * 10 > std::int32_t(seed) % 200)
                return std::int32_t(guest::result(c, reg(c.i16(data() + player_data::current))));
        }
    }

    // The noise in [0, 1): the seed's remainder over 101, divided by the pool's divisor (a double division,
    // rounded to single).
    const auto conversion = c.f64(pool_address + pool::conversion);
    const auto converted = [&](std::uint32_t at, std::int32_t value) {
        const auto low = reg(value) ^ 0x80000000u;
        c.put32(at, 0x43300000);
        c.put32(at + 4, low);
        return fp.fsubs(std::bit_cast<double>(UINT64_C(0x4330000000000000) | low), conversion);
    };
    const double numerator = converted(frame.at(0x40), std::int32_t(seed) % 101);
    const double noise = fp.frsp(fp.fdiv(numerator, c.f64(pool_address + pool::noise_divisor)));

    // The judge's effective skill, from the judging attribute scaled by the noise.
    std::uint32_t skill = 1;
    if (staff) {
        const auto rounding = c.f64(pool_address + pool::rounding);
        // fctiwz, stored with stfd (both words reach the stack image); the low word is the skill.
        const auto truncated = [&](std::uint32_t at, double value) {
            const auto bits = fp.fctiwz(0, value);
            c.put64(at, bits);
            return std::uint32_t(bits);
        };
        if (std::int32_t(seed) % 10 == 0) {
            // One roll in ten: the tuning value instead of the attribute.
            const double scaled = fp.fmuls(double(c.f32(c.toc(-0x527c) + lucky_scale)), noise);
            skill = truncated(frame.at(0x40), fp.fadd(rounding, scaled));
        } else {
            // The attribute is read from +0x37 for a current ability, +0x38 for the potential. The stack words used
            // by the conversion and by the result swap places between the two cases.
            hold();
            c.set_f(31, noise);
            c.set({{3, staff}, {4, c.u8(staff + (current ? staff_data::judging_current : staff_data::judging_potential))}});
            c.call(attribute_rating, current ? 0x1021a084 : 0x1021a0cc);
            const double attribute = converted(frame.at(current ? 0x40 : 0x38), s8(c.r(3)));
            skill = truncated(frame.at(current ? 0x38 : 0x40), fp.fadd(rounding, fp.fmuls(noise, attribute)));
        }
        if (s8(skill) > 20) skill = 20;
    }

    // A current ability keeps its estimate; a potential first loses the square of the years past prime. Each then
    // blends with the true value.
    if (current) return std::int32_t(guest::result(c, reg(blend(std::int32_t(seed), skill, estimate, c.i16(data() + player_data::current)))));
    if (s8(age_penalty) > 0) estimate = estimate - reg(s16(reg(s8(age_penalty) * s8(age_penalty))));
    return std::int32_t(guest::result(c, reg(blend(std::int32_t(seed), skill, estimate, c.i16(data() + player_data::potential)))));
}
}
