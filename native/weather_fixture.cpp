// WEATHER.CPP, the weather of a fixture: 0x10433410 (the four bytes), 0x104339b0 (the zone's temperature value) and 0x10434ad0 (the pitch
// code), native-first.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module WEATHER.CPP`, ref-week: 0 routines of the unit leave bytes a reader reads;
// three reader sites, all of them reads of the fixture row's halfword +0x2a and byte +0x3f, which lie in a caller's frame, were never written
// there and hold what QSORT4X once left (710 reads each at sp+546/1154 and sp+567/1175)):
// - 0x1043355c (0x10433410, effect: memory) reads the fixture's day halfword at +0x2a: kept, read from guest memory where the original reads it.
// - 0x104339bc (0x104339b0, not reached in ref-week) reads the same halfword: kept the same way.
// - 0x10433b18 (0x104339b0, effect: none) reads the fixture's byte +0x3f, also when the fixture is null (address 0x3f): kept the same way.
// The routines run no sort and write no stack bytes a reader reads: the frame of 0x10433410 has the original's size (0x40, with r31's save and the
// link register), so its callee's frame falls where the original's does; every other local is native. 0x104339b0 and 0x10434ad0 are
// frameless.
#include "weather.hpp"
#include "weather_detail.hpp"
#include "guest_fpu.hpp"
#include "guest_values.hpp"
#include <bit>

namespace cm::aot::weather {
namespace {
using guest::Frame;
using namespace detail;

double biased(std::int32_t value) {
    return std::bit_cast<double>((std::uint64_t(0x43300000u) << 32) | (std::uint32_t(value) ^ 0x80000000u));
}
}

// ---- 0x104339b0 ---------------------------------------------------------------------------------------------------------------------
std::int32_t zone_temperature(Cpu& c, std::int8_t zone, std::uint32_t fixture) {
    // The day times the zone: the fixture's day halfword unsigned, or the current day signed.
    const std::int32_t product = fixture != 0 ? std::int32_t(std::uint32_t(c.u16(fixture + fixture::day)) * std::uint32_t(std::int32_t(zone)))
                                              : std::int32_t(std::uint32_t(std::int32_t(zone)) * std::uint32_t(std::int32_t(c.i16(c.toc(toc::date)))));
    // Seven arms (the jump table's targets): the product's signed remainder by the zone's modulus plus its offset; any other zone gives -100.
    struct Arm { std::int32_t modulus, offset; };
    static constexpr Arm arms[7] = {{6, 1}, {6, -5}, {7, 7}, {8, 14}, {7, 22}, {6, 29}, {6, 35}};
    std::int8_t value = -100;
    if (std::uint32_t(std::int32_t(zone)) <= 6) {
        const auto& arm = arms[zone];
        value = std::int8_t(product % arm.modulus + arm.offset);
    }
    // What the original leaves in r6 and r7, which its caller 0x10433410 carries to its own return (its callers read them): r7 the arm's value, r6 the zone
    // (sign-extended) when there is no fixture.
    c.set(7, std::uint32_t(std::int32_t(value)));
    if (fixture == 0) c.set(6, std::uint32_t(std::int32_t(zone)));
    if (c.u8(fixture + fixture::category) != 2) return value;
    if (value < 10) return std::int8_t(value - 2);
    // Four fifths of it, truncated (the unit's 0.8, with the original's rounding and status).
    guest::Fpu fp(c);
    const auto doubles = c.toc(toc::doubles);
    const auto bias = c.f64(doubles + 8);
    const auto scale = c.f64(doubles + 0x18);
    const auto bits = fp.fctiwz(0, fp.fmul(scale, fp.fsub(biased(value), bias)));
    return std::int32_t(std::uint32_t(bits));
}

// ---- 0x10433410 ---------------------------------------------------------------------------------------------------------------------
void fixture_weather(Cpu& c, std::uint32_t object, std::uint32_t out, std::uint32_t fixture) {
    Frame frame(c, 0x10433410, 0x40, {.first_gpr = 31});
    // Registers (the callers read r6-r10 after the call, through the screens' text routine): the original's r6 is the locator, from `li r6,0`; the other
    // volatile registers are set where the original's chain of compares leaves them (below: r8-r10 with a locator, r7 and r6 by the zone value's callee).
    c.set(6, 0);
    const auto regions = [&] { return c.u32(object + object::regions); };
    if (regions() == 0) return;
    if (c.i32(object + object::region_count) == 0) return;
    // The locator: the stadium's, else the home club's stadium's, else its nation's.
    std::uint32_t locator = 0;
    if (fixture != 0) {
        if (const auto stadium = c.u32(fixture + fixture::stadium)) locator = c.u32(stadium + stadium::locator);
    }
    if (locator == 0) {
        if (const auto home = c.u32(fixture + fixture::home_club)) {
            std::uint32_t found = 0;
            if (const auto own = c.u32(home + club::stadium)) found = c.u32(own + stadium::locator);
            if (found != 0) {
                locator = found;
            } else if (const auto nation = c.u32(home + club::nation)) {
                if (const auto inherited = c.u32(nation + locator::owner_locator)) locator = inherited;
            }
        }
    }
    const auto state_at = [&](std::uint32_t byte) { return c.u32(object + object::states) + c.u32(locator + locator::slot) * state::size + byte; };
    c.put8(out + result::wind, locator == 0 ? 0 : c.u8(state_at(state::wind)));
    // The region: the locator's own index when it is valid, else the owner's locator's, else the first region.
    const auto valid = [&](std::int32_t index) { return index >= 0 && index < c.i32(object + object::region_count); };
    std::uint32_t region = 0;
    bool found = false;
    if (locator != 0) {
        const auto index = c.i32(locator + locator::region);
        if (valid(index)) { region = regions() + std::uint32_t(index) * region::size; found = true; }
    }
    if (!found) {
        region = regions();
        if (locator != 0) {
            if (const auto owner = c.u32(locator + locator::owner)) {
                if (const auto other = c.u32(owner + locator::owner_locator)) {
                    const auto index = c.i32(other + locator::region);
                    if (valid(index)) region = regions() + std::uint32_t(index) * region::size;
                }
            }
        }
    }
    // The season by the day: the fixture's (a signed halfword) or the current one.
    const std::int32_t day = fixture != 0 ? std::int32_t(std::int16_t(c.u16(fixture + fixture::day))) : std::int32_t(c.i16(c.toc(toc::date)));
    const auto season_start = [&](unsigned n) { return std::int32_t(c.i16(region + region::seasons + n * region::season_size + region::season_start)); };
    const unsigned season = day < season_start(0) ? 3 : day < season_start(1) ? 0 : day < season_start(2) ? 1 : day < season_start(3) ? 2 : 3;
    const auto season_at = region + region::seasons + season * region::season_size;
    if (locator != 0) {
        // r8 and r10 hold the season's offset (0x13 each) and r9 the precipitation's state byte, sign-extended, from the second code's chain.
        c.set({{8, season * region::season_size}, {9, std::uint32_t(std::int32_t(c.i8(state_at(state::precipitation))))}, {10, season * region::season_size}});
    }
    // The code of a state's byte: the index of the first of `count` thresholds above it, else `otherwise`; the codes are `codes`.
    const auto threshold = [&](std::uint32_t at) { return std::int32_t(c.i8(season_at + at)); };
    if (locator == 0) {
        c.put8(out + result::sky, 0);
    } else {
        const auto byte = std::int32_t(c.i8(state_at(state::warmth)));
        std::uint32_t code = 0;
        for (unsigned n = 0; n < 5; ++n) if (byte < threshold(region::sky + n)) { code = n; break; }
        c.put8(out + result::sky, code);
    }
    if (locator == 0) {
        c.put8(out + result::precipitation, 0);
    } else {
        const auto byte = std::int32_t(c.i8(state_at(state::precipitation)));
        static constexpr std::uint8_t codes[5] = {0, 1, 2, 3, 5};
        std::uint32_t code = 0;
        for (unsigned n = 0; n < 5; ++n) if (byte < threshold(region::precipitation + n)) { code = codes[n]; break; }
        c.put8(out + result::precipitation, code);
    }
    if (locator == 0) {
        c.put8(out + result::temperature, std::uint32_t(zone_temperature(c, 2, fixture)));
    } else {
        const auto byte = std::int32_t(c.i8(state_at(state::warmth)));
        c.set(6, std::uint32_t(byte));
        // The zones in the order of the thresholds: 1, 0, 2, 3, 4, 5, 6, and 3 beyond the last.
        static constexpr std::int8_t zones[7] = {1, 0, 2, 3, 4, 5, 6};
        std::int8_t zone = 3;
        for (unsigned n = 0; n < 7; ++n) if (byte < threshold(region::temperature + n)) { zone = zones[n]; break; }
        c.put8(out + result::temperature, std::uint32_t(zone_temperature(c, zone, fixture)));
    }
    // Below zero the precipitation takes its frozen form.
    if (c.i8(out + result::temperature) >= 0) return;
    const auto precipitation = c.i8(out + result::precipitation);
    const auto wind = c.i8(out + result::wind);
    if (precipitation == 1) {
        c.put8(out + result::precipitation, 6);
    } else if (precipitation == 2 || precipitation == 3) {
        c.put8(out + result::precipitation, wind == 1 ? 7 : wind >= 0 && wind < 1 ? 6 : 8);
    } else if (precipitation == 5) {
        c.put8(out + result::precipitation, wind == 1 ? 7 : wind >= 0 && wind < 1 ? 8 : 9);
    }
}

// ---- 0x10434ad0 ---------------------------------------------------------------------------------------------------------------------
std::uint32_t pitch_code(Cpu& c, std::uint32_t, std::uint32_t weather, std::uint32_t fixture) {
    if (fixture == 0) return 0;
    // The stadium: tested for null once (the listing's later tests of it are dead: r3 is not written before them).
    const auto stadium = c.u32(fixture + fixture::stadium);
    if (stadium == 0) return 0;
    if (c.i8(stadium + stadium::never_postponed) != 0) return 0;
    const std::int32_t type = c.i8(weather + result::precipitation);
    // The salt: the fixture's words and day halfword, modulo 20 (signed).
    const auto total = std::int32_t(c.u32(fixture + fixture::first) + (std::uint32_t(c.u16(fixture + fixture::day)) + c.u32(fixture + fixture::word_10) + c.u32(fixture + fixture::word_0c)));
    const std::int32_t rest = total % 20;
    // r6 the salt, r7 the fixture's first word, r8 the precipitation byte (unsigned) and r9 the fixture's word +0xc stay in the registers the callers read.
    c.set({{6, std::uint32_t(total)}, {7, c.u32(fixture + fixture::first)}, {8, std::uint32_t(c.u8(weather + result::precipitation))}, {9, c.u32(fixture + fixture::word_0c)}});
    const auto temperature = [&] { return std::int32_t(c.i8(weather + result::temperature)); };
    const auto in_season = [&] { const auto t = temperature(); return t >= 1 && t < 0x1d; };
    const auto capacity = [&] { return c.i32(stadium + stadium::capacity); };
    const bool protected_pitch = c.i8(stadium + stadium::protected_pitch) != 0;
    if (type == 5 && in_season()) {
        if (protected_pitch) {
            const auto x = capacity();
            const auto t = std::uint32_t(x) ^ 0x6b6c;
            const auto v = std::uint32_t((std::int32_t(t) >> 1) - std::int32_t(t & std::uint32_t(x)));
            return 1 + (v >> 31);
        }
        return capacity() > 0x445c ? 1 : 8;
    }
    if (type == 1 && in_season()) {
        if (!protected_pitch) return 2;
        return rest < (capacity() > 0x6b6c ? 4 : 6) ? 2 : 0;
    }
    if ((type == 2 || type == 3) && in_season()) {
        if (protected_pitch) return capacity() > 0x6b6c ? (rest == 0 ? 2 : 0) : (rest < 4 ? 2 : 0);
        return rest >= 3 ? 0 : 2;
    }
    if (type == 4 && in_season()) {
        if (protected_pitch) return capacity() > 0x6b6c ? (rest < 3 ? 2 : 0) : 2;
        return capacity() > 0x445c ? 2 : 1;
    }
    if (temperature() < 1 && (type == 1 || type == 8)) {
        if (protected_pitch) return 2;
        if (capacity() > 45000) return 2;
        return capacity() > 0x30d4 ? 1 : 0x10;
    }
    if (type == 9) {
        if (protected_pitch && capacity() > 30000) return 2;
        if (protected_pitch) return 1;
        return capacity() > 20000 ? 1 : 0x20;
    }
    if (type == 0 && temperature() >= 0x1d) return capacity() > 35000 ? 4 : 0x40;
    return 0;
}
}
