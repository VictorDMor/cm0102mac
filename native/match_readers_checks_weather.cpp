// cm-match-readers-checks, WEATHER.CPP's cases: the daily drift 0x10433080, the weather of a fixture 0x10433410, its zone value 0x104339b0, the
// postponement decision 0x10433da0 and the pitch code 0x10434ad0, against their generated bodies on the family's harness. The worlds are the runtime
// snapshots `weather_postpone` (the first dispatch of 0x10433da0 of ref-week: a real weather object, a league fixture with its stadium, home club and
// nation) and `weather_drift` (the first dispatch of 0x10433080, with the generated body), cut with `cm-world-replay CAPTURE --relax --snapshot-at`.
// The cases poke the real objects' fields (undone after each case): the fixture's stadium, club and nation links, the locators, the region's
// thresholds and the states' bytes, the pool's cursor, salt and samples, the date; the callees of other units (the pool's refill, KEY_NATION, the finance
// object and its check) are answered. Nothing is fabricated but the bytes a case writes, and the finance object (a block of the game's own allocator).
#include "match_readers_checks.hpp"
#include "weather.hpp"
#include "weather_adapter.hpp"
#include "routine_check.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <optional>
#include <string>

using namespace cm::aot;
namespace ce = cm::aot::competition_engine_checks;
using ce::Case;
using ce::w8;
using ce::w16;
using ce::w32;
using namespace cm::aot::weather;

namespace cm::aot::match_readers_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90, refill = 0x1077b770;
std::uint32_t r32(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<4>(at)); }
std::uint32_t r16(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<2>(at)); }
std::uint32_t r8(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<1>(at)); }
std::uint32_t toc_cell(State& s, std::int32_t slot) { return r32(s, program_toc + std::uint32_t(slot)); }
std::uint32_t reg(State& s, unsigned n) { guest::Cpu c(s); return c.r(n); }
std::string num(std::int64_t value) { return std::to_string(value); }
std::string hx(std::uint32_t value) { return ce::hex(value); }
using Memory = std::vector<ce::Write>;
using Answers = std::vector<std::pair<std::uint32_t, std::uint32_t>>;
Answers joined(Answers a, const Answers& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

// Outcome classes (indexes into the family's table, 512 and up).
constexpr unsigned outcome_postpone = 512;   // + 0 play, 1 code 5, 2 code 6, 3 code 9, 4 code 0x12, 5 any other value
constexpr unsigned outcome_gate = 520;       // + 0 stadium/locator/size missing, 1 no competition, 2 league missing, 3 league differs, 4 never postponed, 5 nation out of season (end > 60),
                                             //   6 nation out of season (end <= 60), 7 finance draw taken, 8 weather reached
constexpr unsigned outcome_branch = 530;     // the weather's branch (by the model): + 0 precipitation 5 with a temperature in 1..13, 1 precipitation 8, 2 precipitation 9 with sky 4, 3 precipitation 9 otherwise, 4 none
constexpr unsigned outcome_precip = 550;     // + the precipitation byte 0..9 written, 10 other
constexpr unsigned outcome_sky = 562;        // + sky 0..4, 5 other
constexpr unsigned outcome_wind = 570;       // + wind 0..2, 3 other
constexpr unsigned outcome_temperature = 575;  // + 0 negative, 1 zero, 2 positive
constexpr unsigned outcome_untouched = 580;  // the four bytes left as they were (no regions)
constexpr unsigned outcome_path = 582;       // + 0 stadium's locator, 1 club's stadium's, 2 nation's, 3 none, 4 own region, 5 owner's region, 6 first region, 7 null fixture
constexpr unsigned outcome_zone = 592;       // + zone 0..6, 7 other; 8 category 2 below 10, 9 category 2 from 10, 10 not category 2
constexpr unsigned outcome_pitch = 606;      // + the code: 0, 1, 2, 4, 8, 0x10, 0x20, 0x40 at 0..7, 8 other
constexpr unsigned outcome_drift = 620;      // + 0 clamped to 0, 1 clamped to 100, 2 redrawn, 3 not redrawn, 4 no states, 5 no slots, 6 refill

// A block of the game's own allocator (operator new), the way the family's prepare_world makes one.
std::uint32_t allocate(State& s, std::uint32_t size) {
    const auto registers = s.registers;
    const auto pc = s.pc;
    guest::Cpu c(s);
    c.set(2, program_toc);
    c.set(3, size);
    c.set_lr(return_sentinel);
    s.pc = 0x10773520;
    s.budget = s.executed + 4'000'000'000ULL;
    std::uint32_t block = 0;
    try { run_until(s, return_sentinel); block = c.r(3); } catch (const std::exception& error) { std::fprintf(stderr, "weather world: no block (%s)\n", error.what()); }
    s.registers = registers;
    s.pc = pc;
    return block;
}

struct Rng {
    std::uint32_t seed;
    std::uint32_t next() { seed = seed * 1103515245u + 12345u; return seed >> 8; }
    std::uint32_t below(std::uint32_t n) { return next() % n; }
    std::uint32_t pick(std::initializer_list<std::uint32_t> values) { return *(values.begin() + next() % values.size()); }
};

// The objects a state holds.
struct World {
    std::uint32_t object = 0, fixture = 0;
    std::uint32_t stadium = 0, home = 0, nation = 0, locator = 0, own_stadium = 0;
    std::uint32_t regions = 0, states = 0, slot_count_cell = 0, date = 0, nations = 0;
    std::int32_t region_count = 0, slots = 0;
    std::uint32_t pool_salt = 0, pool_cursor = 0, pool_end_cell = 0, pool_start = 0;
    std::uint32_t blocks[6] = {0, 0, 0, 0, 0, 0};   // allocator blocks of 0x200 bytes: the finance object and spare locators
    std::uint32_t out = ce::scratch_base + 0x20000;  // where the weather's four bytes go
    std::uint32_t doubles = 0;
    std::uint32_t locator_region() const { return std::uint32_t(0); }
};
World world_of(State& s) {
    World w;
    w.object = reg(s, 3);
    w.fixture = s.pc == 0x10433da0 ? reg(s, 4) : 0;
    w.regions = r32(s, w.object + object::regions);
    w.states = r32(s, w.object + object::states);
    w.region_count = std::int32_t(r32(s, w.object + object::region_count));
    w.slot_count_cell = toc_cell(s, -0x7558);
    w.slots = std::int32_t(r32(s, w.slot_count_cell));
    w.date = toc_cell(s, -0x7b80);
    w.nations = toc_cell(s, -0x7b44);
    w.pool_salt = toc_cell(s, -0x7b90);
    w.pool_start = toc_cell(s, -0x7b8c);
    w.pool_end_cell = toc_cell(s, -0x7b88);
    w.pool_cursor = toc_cell(s, -0x7b84);
    w.doubles = toc_cell(s, -0x4a9c);
    if (w.fixture) {
        w.stadium = r32(s, w.fixture + fixture::stadium);
        w.home = r32(s, w.fixture + fixture::home_club);
        w.nation = r32(s, w.home + club::nation);
        w.own_stadium = r32(s, w.home + club::stadium);
        w.locator = r32(s, w.stadium + stadium::locator);
        for (auto& block : w.blocks) block = allocate(s, 0x200);
    }
    return w;
}

// The pool as a case sets it: the cursor `before` samples before the last one (the next draws read the samples after it, wrapping to the first after a
// refill) with each sample a value that makes the draw (sample + salt) equal the value listed, in order; a refill answers as `answer_refill` does (the
// salt becomes 0x1234, then 0x5678).
const Answers answer_refill = {{refill, 0x1234}, {refill, 0xfedc5678u}};
Memory draws(const World& w, State& s, const std::vector<std::uint32_t>& values, std::uint32_t before) {
    const auto end = r32(s, w.pool_end_cell), start = w.pool_start;
    Memory writes{w32(w.pool_salt, 0), w32(w.pool_cursor, end - 2 * before)};
    std::uint32_t cursor = end - 2 * before, salt = 0, refills = 0;
    for (const auto value : values) {
        cursor += 2;
        if (cursor > end) {
            cursor = start;
            salt = refills++ == 0 ? 0x1234u : 0x5678u;
        }
        writes.push_back(w16(cursor, value - salt));
    }
    return writes;
}

// ---- the weather of a fixture: what a case controls -----------------------------------------------------------------------------
// The region the locator names (real: index 38 of 43 in the state's career) gets its four seasons' thresholds from a base, shifted by the season so a wrong
// season is visible; the state's bytes (slot of the locator) and the fixture's day.
struct Thresholds {
    std::int32_t starts[4] = {-32768, -32768, 32767, 32767};   // every day lands in season 1 (the day below 32767)
    std::int8_t sky_base = 10, precipitation_base = 10, temperature_base = 10;
    std::int8_t step = 10;
};
Memory region_pokes(std::uint32_t region_at, const Thresholds& t) {
    Memory m;
    for (unsigned k = 0; k < 4; ++k) {
        const auto season = region_at + region::seasons + k * region::season_size;
        m.push_back(w16(season + region::season_start, std::uint32_t(t.starts[k])));
        for (unsigned n = 0; n < 5; ++n) m.push_back(w8(season + region::sky + n, std::uint32_t(t.sky_base + t.step * int(n) + int(k))));
        for (unsigned n = 0; n < 5; ++n) m.push_back(w8(season + region::precipitation + n, std::uint32_t(t.precipitation_base + t.step * int(n) + int(k))));
        for (unsigned n = 0; n < 7; ++n) m.push_back(w8(season + region::temperature + n, std::uint32_t(t.temperature_base + t.step * int(n) + int(k))));
    }
    return m;
}

// ---- 0x10433080 ---------------------------------------------------------------------------------------------------------------------
void drift_cases(State& s, const World& w, std::vector<Case>& out) {
    Rng rng{123};
    const auto slot_at = [&](std::uint32_t n) { return w.states + n * state::size; };
    const auto expect = [](unsigned tag) { return [tag](State&) { count_outcome(outcome_drift + tag); return true; }; };
    // A. The real states: the whole table through the real pool (refills answered), then a short table at each place of the pool.
    {
        Case item{.entry = 0x10433080, .registers = {{3, w.object}}, .label = "drift the real table", .answers = answer_refill};
        item.verify = expect(6);
        out.push_back(std::move(item));
    }
    for (const std::int32_t slots : {1, 2, 3, 5}) {
        for (std::uint32_t before = 0; before < 12; ++before) {
            Case item{.entry = 0x10433080, .registers = {{3, w.object}}, .memory = {w32(w.slot_count_cell, std::uint32_t(slots))}, .label = "drift " + num(slots) + " slots, " + num(before) + " samples before the end"};
            ce::append(item.memory, draws(w, s, {}, before));
            item.memory.push_back(w32(w.pool_salt, 7 * before + 3));
            item.answers = answer_refill;
            item.verify = expect(slots == 1 && before == 0 ? 6 : 3);
            out.push_back(std::move(item));
        }
    }
    // B. No slots, negative counts, no states.
    for (const std::uint32_t slots : {0u, 0xffffffffu, 0x80000000u, 0x7fffffffu}) {
        Case item{.entry = 0x10433080, .registers = {{3, w.object}}, .memory = {w32(w.slot_count_cell, slots)}, .label = "drift count " + hx(slots)};
        if (slots == 0x7fffffffu) {
            // Bounded by the pool: the run is stopped by the harness's budget on both sides; the real table's length stands for it.
            continue;
        }
        item.verify = expect(5);
        out.push_back(std::move(item));
    }
    {
        Case item{.entry = 0x10433080, .registers = {{3, w.object}}, .memory = {w32(w.object + object::states, 0)}, .label = "drift with no states"};
        item.verify = expect(4);
        out.push_back(std::move(item));
    }
    // C. Each byte of a slot against the draw's remainder: the three bytes over their range (the clamps at 0 and 100, the halving's truncation toward zero for a
    // negative sum), the fourth's one-in-ten redraw (a draw multiple of 10, then its remainder below 3, negative as the original stores it).
    const std::int32_t bytes[] = {-128, -127, -100, -99, -50, -2, -1, 0, 1, 2, 50, 98, 99, 100, 101, 126, 127};
    const std::uint32_t remainders[] = {0, 1, 2, 49, 50, 98, 99, 100, 101, 149, 150, 199, 200, 0xfffffff0u, 0xffffff9cu, 0xffffff38u, 12345, 65535 + 0x5678};
    for (unsigned n = 0; n < 600; ++n) {
        std::int32_t b[3];
        std::vector<std::uint32_t> values;
        for (unsigned k = 0; k < 3; ++k) { b[k] = bytes[rng.below(std::size(bytes))]; values.push_back(remainders[rng.below(std::size(remainders))]); }
        const bool redraw = rng.below(3) == 0;
        values.push_back(redraw ? 10 * rng.below(5000) : 1 + 10 * rng.below(5000));
        if (redraw) values.push_back(rng.pick({0, 1, 2, 3, 4, 5, 65536 + 5, 0xfffffff0u, 0xfffffffeu, 7}));
        Case item{.entry = 0x10433080, .registers = {{3, w.object}}, .memory = {w32(w.slot_count_cell, 1)}, .label = "drift bytes " + num(b[0]) + "/" + num(b[1]) + "/" + num(b[2]) + " draws " + num(n)};
        for (unsigned k = 0; k < 3; ++k) item.memory.push_back(w8(slot_at(0) + k, std::uint32_t(b[k])));
        item.memory.push_back(w8(slot_at(0) + 3, 0x55));
        ce::append(item.memory, draws(w, s, values, rng.below(3) == 0 ? rng.below(4) : 50));
        item.answers = answer_refill;
        item.verify = expect(redraw ? 2 : 3);
        out.push_back(std::move(item));
    }
    // D. The doubles the unit's table holds (the half and the bias): other values, and the conversion's saturation and not-a-number.
    const std::uint64_t doubles[] = {0x3ff0000000000000ull, 0xbfe0000000000000ull, 0x4000000000000000ull, 0x4415af1d78b58c40ull, 0xc415af1d78b58c40ull, 0x7ff8000000000000ull,
                                     0x7ff0000000000000ull, 0xfff0000000000000ull, 0x0000000000000000ull, 0x3fd0000000000000ull};
    for (const auto half : doubles)
        for (const std::uint32_t before : {50u, 0u}) {
            Case item{.entry = 0x10433080, .registers = {{3, w.object}}, .memory = {w32(w.slot_count_cell, 2), w32(w.doubles, std::uint32_t(half >> 32)), w32(w.doubles + 4, std::uint32_t(half))},
                      .label = "drift half " + hx(std::uint32_t(half >> 32)), .answers = answer_refill};
            for (unsigned k = 0; k < 3; ++k) { item.memory.push_back(w8(slot_at(0) + k, 90 + 10 * k)); item.memory.push_back(w8(slot_at(1) + k, 5 * k)); }
            ce::append(item.memory, draws(w, s, {17, 83, 42, 7, 80, 99, 10, 1, 33}, before));
            item.verify = expect(2);
            out.push_back(std::move(item));
        }
    // E. The bias and the clamps with a whole real table and random salts.
    for (unsigned n = 0; n < 20; ++n) {
        Case item{.entry = 0x10433080, .registers = {{3, w.object}}, .memory = {w32(w.slot_count_cell, 40)}, .label = "drift 40 slots salt " + num(n), .answers = answer_refill};
        item.memory.push_back(w32(w.pool_salt, rng.below(1u << 16)));
        item.memory.push_back(w32(w.pool_cursor, r32(s, w.pool_end_cell) - 2 * rng.below(30)));
        item.verify = expect(3);
        out.push_back(std::move(item));
    }
}

// ---- a model of the weather bytes the structured cases ask for ---------------------------------------------------------------------
// The thresholds of `region_pokes` (season 1: base + step * n + 1) and the zone arms of 0x104339b0, written again from the listing's shapes for the cases
// that name the weather they want (the postponement's and the pitch code's), and to count the outcome classes.
struct Weather { std::int32_t sky, precipitation, temperature, wind; };
std::int32_t model_zone(std::uint32_t day_unsigned, std::int32_t zone, bool category_two) {
    static constexpr std::int32_t modulus[7] = {6, 6, 7, 8, 7, 6, 6}, offset[7] = {1, -5, 7, 14, 22, 29, 35};
    std::int32_t value = -100;
    if (zone >= 0 && zone <= 6) value = std::int8_t(std::int32_t(day_unsigned * std::uint32_t(zone)) % modulus[zone] + offset[zone]);
    if (!category_two) return value;
    return value < 10 ? std::int8_t(value - 2) : std::int32_t(0.8 * value);
}
Weather model_weather(const Thresholds& t, std::int32_t precipitation_byte, std::int32_t warmth_byte, std::int32_t wind_byte, std::uint32_t day_unsigned, bool category_two) {
    const auto below = [&](std::int32_t byte, std::int8_t base, int n) { return byte < std::int8_t(base + t.step * n + 1); };
    Weather m{0, 0, 0, wind_byte};
    for (int n = 0; n < 5; ++n) if (below(warmth_byte, t.sky_base, n)) { m.sky = n; break; }
    static constexpr std::int32_t precipitation_codes[5] = {0, 1, 2, 3, 5}, zones[7] = {1, 0, 2, 3, 4, 5, 6};
    for (int n = 0; n < 5; ++n) if (below(precipitation_byte, t.precipitation_base, n)) { m.precipitation = precipitation_codes[n]; break; }
    std::int32_t zone = 3;
    for (int n = 0; n < 7; ++n) if (below(warmth_byte, t.temperature_base, n)) { zone = zones[n]; break; }
    m.temperature = model_zone(day_unsigned, zone, category_two);
    if (std::int8_t(m.temperature) < 0) {
        const auto wind = std::int8_t(m.wind);
        if (m.precipitation == 1) m.precipitation = 6;
        else if (m.precipitation == 2 || m.precipitation == 3) m.precipitation = wind == 1 ? 7 : wind == 0 ? 6 : 8;
        else if (m.precipitation == 5) m.precipitation = wind == 1 ? 7 : wind == 0 ? 8 : 9;
    }
    return m;
}

// ---- 0x104339b0 ---------------------------------------------------------------------------------------------------------------------
void zone_cases(State&, const World& w, std::vector<Case>& out) {
    Rng rng{77};
    const std::uint32_t days[] = {0, 1, 2, 3, 5, 6, 7, 8, 13, 100, 150, 365, 366, 0x7ffe, 0x7fff, 0x8000, 0x8001, 0xfffe, 0xffff, 0x1234, 0x7f00, 0x00ff};
    const std::uint32_t zones[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0x7f, 0x80, 0xff, 0xfe, 0x100, 0x101, 0x106, 0xffffff06u};
    // The expectation: the model's value (the zone's arm, then the category's reduction), and the outcome classes by the arm and by the reduction.
    const auto count = [](std::uint32_t day, std::uint32_t zone_raw, bool two) {
        return [day, zone_raw, two](State& s) {
            const auto zone = std::int32_t(std::int8_t(zone_raw));
            const auto base = model_zone(day, zone, false);
            count_outcome(outcome_zone + (zone >= 0 && zone <= 6 ? unsigned(zone) : 7));
            count_outcome(outcome_zone + (!two ? 10 : base < 10 ? 8 : 9));
            return std::int32_t(guest::Cpu(s).r(3)) == model_zone(day, zone, two);
        };
    };
    // A. A fixture: its day halfword (unsigned) times the zone, with the category byte 2 or not.
    for (const auto zone : zones)
        for (const auto day : days)
            for (const std::uint32_t category : {2u, 0u, 1u, 0x82u}) {
                if (rng.below(3) != 0 && !(category == 2 || zone <= 7)) continue;
                Case item{.entry = 0x104339b0, .registers = {{3, w.object}, {4, zone}, {5, w.fixture}},
                          .memory = {w16(w.fixture + fixture::day, day), w8(w.fixture + fixture::category, category)},
                          .label = "zone " + num(std::int8_t(zone)) + " day " + num(day) + " category " + num(category)};
                item.verify = count(day, zone, category == 2);
                out.push_back(std::move(item));
            }
    // B. No fixture: the current day (a signed halfword) times the zone; the category byte is read at address 0x3f (the harness's null page, or the
    // fault both bodies take).
    for (const auto zone : zones)
        for (const std::uint32_t day : {0u, 1u, 5u, 0xffffu, 0xfff0u, 0x8000u, 0x7fffu, 0xff00u, 200u}) {
            Case item{.entry = 0x104339b0, .registers = {{3, w.object}, {4, zone}, {5, 0}}, .memory = {w16(w.date, day)}, .label = "zone " + num(std::int8_t(zone)) + " current day " + num(std::int16_t(day))};
            out.push_back(std::move(item));
        }
}

// ---- 0x10433410 ---------------------------------------------------------------------------------------------------------------------
std::function<bool(State&)> weather_outcome(const World& w, unsigned path, std::optional<Weather> model) {
    const auto out = w.out;
    return [out, path, model](State& s) {
        count_outcome(outcome_path + path);
        if (r32(s, out) == 0xaaaaaaaau) { count_outcome(outcome_untouched); return !model; }
        const auto sky = std::int8_t(r8(s, out + result::sky)), precipitation = std::int8_t(r8(s, out + result::precipitation));
        const auto temperature = std::int8_t(r8(s, out + result::temperature)), wind = std::int8_t(r8(s, out + result::wind));
        count_outcome(outcome_sky + (sky >= 0 && sky <= 4 ? unsigned(sky) : 5));
        count_outcome(outcome_precip + (precipitation >= 0 && precipitation <= 9 ? unsigned(precipitation) : 10));
        count_outcome(outcome_wind + (wind >= 0 && wind <= 2 ? unsigned(wind) : 3));
        count_outcome(outcome_temperature + (temperature < 0 ? 0 : temperature == 0 ? 1 : 2));
        if (!model) return true;
        return sky == model->sky && precipitation == model->precipitation && temperature == std::int8_t(model->temperature) && wind == std::int8_t(model->wind);
    };
}
// The pokes that make the locator `locator_at` the weather's source and state `slot` its bytes.
Memory state_pokes(const World& w, std::uint32_t slot, std::int32_t precipitation_byte, std::int32_t warmth_byte, std::int32_t wind_byte, std::int32_t first_byte = 0) {
    const auto at = w.states + slot * state::size;
    return {w8(at + state::unused, std::uint32_t(first_byte)), w8(at + state::precipitation, std::uint32_t(precipitation_byte)), w8(at + state::warmth, std::uint32_t(warmth_byte)),
            w8(at + state::wind, std::uint32_t(wind_byte))};
}
void fixture_cases(State& s, const World& w, std::vector<Case>& out) {
    Rng rng{9};
    const auto real_slot = r32(s, w.locator + locator::slot), real_region = r32(s, w.locator + locator::region);
    const auto region_at = [&](std::uint32_t index) { return w.regions + index * region::size; };
    const auto base = [&](std::uint32_t fx, std::uint32_t path, std::optional<Weather> model, Memory memory, const std::string& label, const Answers& answers = {}) {
        Case item{.entry = 0x10433410, .registers = {{3, w.object}, {4, w.out}, {5, fx}}, .memory = std::move(memory), .label = label, .answers = answers};
        item.memory.push_back(w32(w.out, 0xaaaaaaaau));
        item.verify = weather_outcome(w, path, model);
        return item;
    };
    // A. The real data: a sweep of the fixture's day over the year, the real thresholds.
    for (std::int32_t day = -3; day < 420; day += 7)
        out.push_back(base(w.fixture, 0, std::nullopt, {w16(w.fixture + fixture::day, std::uint32_t(day))}, "real region, day " + num(day)));
    for (const std::uint32_t category : {2u, 0u, 7u}) out.push_back(base(w.fixture, 0, std::nullopt, {w8(w.fixture + fixture::category, category)}, "real, category " + num(category)));
    // B. The objects missing: no regions, a region count of 0 or below, no regions with a count.
    for (const std::uint32_t count : {0u, 0xffffffffu, 0x80000000u})
        out.push_back(base(w.fixture, 3, std::nullopt, {w32(w.object + object::region_count, count)}, "region count " + hx(count)));
    out.push_back(base(w.fixture, 3, std::nullopt, {w32(w.object + object::regions, 0)}, "no regions"));
    out.push_back(base(w.fixture, 3, std::nullopt, {w32(w.object + object::regions, 0), w32(w.object + object::region_count, 0)}, "no regions, no count"));
    // C. The locator's source: the stadium's, the home club's stadium's (the fixture's stadium missing or without a locator), the nation's, none.
    const auto stadium_a = w.blocks[0], stadium_b = w.blocks[1], locator_a = w.blocks[2], locator_b = w.blocks[3], owner = w.blocks[4];
    const Memory zero_block_a = {w32(stadium_a + stadium::locator, 0)};
    for (const std::uint32_t variant : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u}) {
        Memory m;
        std::uint32_t path = 0;
        switch (variant) {
        case 0: path = 0; break;                                                                                   // the real stadium
        case 1: m = {w32(w.fixture + fixture::stadium, 0)}; path = 1; break;                                       // no stadium: the club's own
        case 2: m = {w32(w.fixture + fixture::stadium, stadium_a), w32(stadium_a + stadium::locator, 0)}; path = 1; break;   // a stadium without a locator
        case 3: m = {w32(w.fixture + fixture::stadium, 0), w32(w.home + club::stadium, 0), w32(w.nation + locator::owner_locator, w.locator)}; path = 2; break;  // the nation's
        case 4: m = {w32(w.fixture + fixture::stadium, 0), w32(w.home + club::stadium, stadium_b), w32(stadium_b + stadium::locator, 0), w32(w.nation + locator::owner_locator, w.locator)}; path = 2; break;
        case 5: m = {w32(w.fixture + fixture::stadium, 0), w32(w.home + club::stadium, 0), w32(w.nation + locator::owner_locator, 0)}; path = 3; break;       // none
        case 6: m = {w32(w.fixture + fixture::stadium, 0), w32(w.home + club::stadium, 0), w32(w.home + club::nation, 0)}; path = 3; break;                      // no nation
        case 7: m = {w32(w.fixture + fixture::stadium, 0), w32(w.home + club::stadium, 0), w32(w.home + club::nation, owner), w32(owner + locator::owner_locator, locator_a), w32(locator_a + locator::slot, real_slot), w32(locator_a + locator::region, 3)}; path = 2; break;
        }
        for (const std::uint32_t day : {10u, 200u}) {
            auto pokes = m;
            pokes.push_back(w16(w.fixture + fixture::day, day));
            out.push_back(base(w.fixture, path, std::nullopt, pokes, "source " + num(variant) + " day " + num(day)));
        }
    }
    (void)stadium_b; (void)locator_b; (void)zero_block_a;
    // D. The region: the locator's own index (valid, each edge, invalid), the owner's locator's, the first region.
    const std::int32_t indexes[] = {std::int32_t(real_region), 0, 1, w.region_count - 1, w.region_count, w.region_count + 1, -1, std::int32_t(0x80000000), 0x7fffffff, 2};
    for (const auto index : indexes) {
        const bool valid = index >= 0 && index < w.region_count;
        // The owner chain: none, an owner without a locator, an owner whose locator has a valid or an invalid index.
        for (unsigned chain = 0; chain < 5; ++chain) {
            Memory m = {w32(w.locator + locator::region, std::uint32_t(index))};
            switch (chain) {
            case 0: m.push_back(w32(w.locator + locator::owner, 0)); break;
            case 1: m.push_back(w32(w.locator + locator::owner, owner)); m.push_back(w32(owner + locator::owner_locator, 0)); break;
            case 2: m.push_back(w32(w.locator + locator::owner, owner)); m.push_back(w32(owner + locator::owner_locator, locator_a)); m.push_back(w32(locator_a + locator::region, 1)); break;
            case 3: m.push_back(w32(w.locator + locator::owner, owner)); m.push_back(w32(owner + locator::owner_locator, locator_a)); m.push_back(w32(locator_a + locator::region, std::uint32_t(w.region_count))); break;
            default: break;  // the real owner chain
            }
            for (const std::uint32_t day : {10u, 150u}) {
                auto pokes = m;
                pokes.push_back(w16(w.fixture + fixture::day, day));
                for (const auto fill : {0u, 1u}) {
                    if (fill) {
                        // Distinct thresholds in the regions the chain may reach, so the region used shows in the answer.
                        Thresholds t;
                        t.sky_base = 20; t.precipitation_base = 30; t.temperature_base = 5; t.step = 7;
                        for (const std::uint32_t r : {0u, 1u, 2u, real_region}) ce::append(pokes, region_pokes(region_at(r), t));
                    }
                    out.push_back(base(w.fixture, valid ? 4 : chain == 2 ? 5 : 6, std::nullopt, pokes, "region index " + num(index) + " chain " + num(chain) + " day " + num(day) + (fill ? " thresholds" : "")));
                }
            }
        }
    }
    // E. The structured world: the locator's region gets known thresholds; the states' bytes and the day choose each code (the model checks the four bytes).
    for (unsigned n = 0; n < 2400; ++n) {
        Thresholds t;
        t.sky_base = std::int8_t(std::int32_t(rng.pick({10u, 0u, 0xffffffecu, 40u})));
        t.precipitation_base = std::int8_t(std::int32_t(rng.pick({10u, 0u, 0xffffffe2u, 20u})));
        t.temperature_base = std::int8_t(std::int32_t(rng.pick({10u, 0xfffffff6u, 30u, 5u})));
        t.step = std::int8_t(std::int32_t(rng.pick({10u, 12u, 8u, 1u})));
        const std::int32_t bytes[] = {-128, -100, -50, -1, 0, 1, 5, 9, 10, 11, 14, 15, 19, 20, 21, 25, 30, 31, 35, 40, 41, 45, 50, 51, 55, 60, 61, 65, 70, 71, 75, 80, 99, 100, 127};
        const auto precipitation_byte = bytes[rng.below(std::size(bytes))], warmth_byte = bytes[rng.below(std::size(bytes))];
        const std::int32_t winds[] = {0, 1, 2, -1, 0x7f, -128, 3};
        const auto wind_byte = winds[rng.below(std::size(winds))];
        const std::uint32_t day = rng.below(4) == 0 ? rng.pick({0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}) : rng.below(400);
        const bool category_two = rng.below(3) == 0;
        Memory m = region_pokes(region_at(real_region), t);
        ce::append(m, state_pokes(w, real_slot, precipitation_byte, warmth_byte, wind_byte));
        m.push_back(w16(w.fixture + fixture::day, day));
        m.push_back(w8(w.fixture + fixture::category, category_two ? 2 : 1));
        const auto model = model_weather(t, precipitation_byte, warmth_byte, wind_byte, day, category_two);
        out.push_back(base(w.fixture, 0, model, m, "structured " + num(n) + " bytes " + num(precipitation_byte) + "/" + num(warmth_byte) + "/" + num(wind_byte) + " day " + num(day)));
    }
    // F. The seasons: the four starts in any order, the day on each side of each.
    for (unsigned n = 0; n < 500; ++n) {
        Thresholds t;
        for (auto& start : t.starts) start = std::int32_t(std::int16_t(rng.pick({0u, 50u, 100u, 150u, 200u, 0xffffu, 0x8000u, 0x7fffu, 300u, rng.next() & 0xffff})));
        t.step = 3;
        Memory m = region_pokes(region_at(real_region), t);
        const auto day = std::int32_t(std::int16_t(rng.pick({0u, 49u, 50u, 51u, 99u, 100u, 101u, 149u, 150u, 151u, 199u, 200u, 201u, 0xffffu, 0x8000u, 0x7fffu, 299u, 300u, 301u, rng.next() & 0xffff})));
        ce::append(m, state_pokes(w, real_slot, rng.below(40), rng.below(60), rng.below(3)));
        m.push_back(w16(w.fixture + fixture::day, std::uint32_t(day)));
        out.push_back(base(w.fixture, 0, std::nullopt, m, "seasons " + num(n) + " day " + num(day)));
    }
    // G. No fixture: the current day and no locator (the zone-2 value), the null page's reads at 0x1c and 0x3f.
    for (const std::uint32_t day : {0u, 10u, 0xffffu, 0x8000u, 0x7fffu, 100u, 200u, 365u})
        out.push_back(base(0, 7, std::nullopt, {w16(w.date, day)}, "no fixture, day " + num(std::int16_t(day))));
}

// ---- 0x10434ad0 ---------------------------------------------------------------------------------------------------------------------
void pitch_cases(State&, const World& w, std::vector<Case>& out) {
    Rng rng{31};
    const auto expect = [](State& s) {
        const auto code = reg(s, 3);
        unsigned index = 8;
        constexpr std::uint32_t codes[8] = {0, 1, 2, 4, 8, 0x10, 0x20, 0x40};
        for (unsigned n = 0; n < 8; ++n) if (codes[n] == code) index = n;
        count_outcome(outcome_pitch + index);
        return index < 8;
    };
    const std::int32_t capacities[] = {0, 1, 0x30d4, 0x30d5, 0x445c, 0x445d, 0x6b6c, 0x6b6d, 30000, 30001, 20000, 20001, 35000, 35001, 45000, 45001, 10000, 37390, -1,
                                       std::int32_t(0x80000000), 0x7fffffff, -45000, 0x6b6b, 0x6b6e, 0x445b};
    const std::int32_t types[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, -1, 0x7f, -128, 0x85, 0x89};
    const std::int32_t temperatures[] = {-128, -100, -5, -1, 0, 1, 2, 13, 14, 27, 28, 29, 30, 127, 40, 3};
    // A. The gates: no fixture, no stadium, a stadium that is never postponed (any nonzero byte).
    out.push_back(Case{.entry = 0x10434ad0, .registers = {{3, w.object}, {4, w.out}, {5, 0}}, .memory = {w32(w.out, 0x01010101u)}, .label = "pitch, no fixture", .verify = expect});
    out.push_back(Case{.entry = 0x10434ad0, .registers = {{3, w.object}, {4, w.out}, {5, w.fixture}}, .memory = {w32(w.fixture + fixture::stadium, 0)}, .label = "pitch, no stadium", .verify = expect});
    for (const std::uint32_t flag : {1u, 0x80u, 0xffu, 0x100u, 2u})
        out.push_back(Case{.entry = 0x10434ad0, .registers = {{3, w.object}, {4, w.out}, {5, w.fixture}}, .memory = {w8(w.stadium + stadium::never_postponed, flag), w32(w.out, 0x01050101u)},
                           .label = "pitch, never postponed " + hx(flag), .verify = expect});
    // B. Every precipitation type against the temperature, the stadium's protection and size, and the salt (the words and the day modulo 20, signed).
    for (unsigned n = 0; n < 6000; ++n) {
        const auto type = types[rng.below(std::size(types))], temperature = temperatures[rng.below(std::size(temperatures))];
        const auto capacity = capacities[rng.below(std::size(capacities))];
        const std::uint32_t protect = rng.below(3) == 0 ? 0 : rng.pick({1u, 0x80u, 0xffu, 0x100u});
        Case item{.entry = 0x10434ad0, .registers = {{3, w.object}, {4, w.out}, {5, w.fixture}}, .label = "pitch type " + num(type) + " temperature " + num(temperature) + " capacity " + num(capacity) + " " + num(n)};
        item.memory = {w8(w.out + result::sky, rng.below(5)), w8(w.out + result::precipitation, std::uint32_t(type)), w8(w.out + result::temperature, std::uint32_t(temperature)),
                       w8(w.out + result::wind, rng.below(3)), w32(w.stadium + stadium::capacity, std::uint32_t(capacity)), w8(w.stadium + stadium::protected_pitch, protect)};
        const std::uint32_t salt = rng.pick({0u, 1u, 2u, 3u, 4u, 5u, 6u, 19u, 20u, 21u, 0xfffffff0u, 0xffffffffu, 0xfffffff5u, 0x80000000u, 0x7fffffffu, rng.next()});
        item.memory.push_back(w32(w.fixture + fixture::first, salt));
        item.memory.push_back(w32(w.fixture + fixture::word_0c, rng.below(3) == 0 ? rng.next() : 0));
        item.memory.push_back(w32(w.fixture + fixture::word_10, rng.below(3) == 0 ? rng.next() : 0));
        item.memory.push_back(w16(w.fixture + fixture::day, rng.below(2) ? rng.below(400) : rng.next() & 0xffff));
        item.verify = expect;
        out.push_back(std::move(item));
    }
}

// ---- 0x10433da0 ---------------------------------------------------------------------------------------------------------------------
void postponement_cases(State& s, const World& w, std::vector<Case>& out) {
    Rng rng{55};
    const auto real_slot = r32(s, w.locator + locator::slot), real_region = r32(s, w.locator + locator::region);
    const auto region_at = [&](std::uint32_t index) { return w.regions + index * region::size; };
    const auto finance_object = w.blocks[5];
    const auto classify = [&](unsigned gate_tag) {
        return [gate_tag](State& st) {
            const auto code = guest::Cpu(st).r(3);
            count_outcome(outcome_postpone + (code == 0 ? 0 : code == 5 ? 1 : code == 6 ? 2 : code == 9 ? 3 : code == 0x12 ? 4 : 5));
            count_outcome(outcome_gate + gate_tag);
            return code == 0 || code == 5 || code == 6 || code == 9 || code == 0x12;
        };
    };
    const Answers key_answers = {{0x10191fd0, 0}};
    // The real fixture is not a match of its home club's league (its competition word differs from the club's league): every case but the gate's own makes it one.
    const auto league = r32(s, w.home + club::league);
    const auto call = [&](Memory memory, const Answers& answers, unsigned gate_tag, const std::string& label) {
        Memory pokes = {w32(w.fixture + fixture::competition, league)};
        ce::append(pokes, memory);
        Case item{.entry = 0x10433da0, .registers = {{3, w.object}, {4, w.fixture}}, .memory = std::move(pokes), .label = label, .answers = joined(answer_refill, answers)};
        item.verify = classify(gate_tag);
        return item;
    };
    const auto key = [](std::int32_t value) { return Answers{{0x10191fd0, std::uint32_t(value)}}; };
    // The nation rows of the keys below, in another year than the date's: out of the season-end test.
    const auto other_year = [&](std::int32_t k) {
        return w16(w.nations + std::uint32_t(k) * nation_row::size + nation_row::year, r16(s, w.date + date::year) + 1);
    };
    // A. The gates, one at a time and over the real objects: the stadium, its locator and size, the competition, the club's league and the league being the fixture's.
    out.push_back(call({w32(w.fixture + fixture::stadium, 0)}, {}, 0, "no stadium"));
    out.push_back(call({w32(w.stadium + stadium::locator, 0)}, {}, 0, "no locator"));
    out.push_back(call({w32(w.stadium + stadium::capacity, 0)}, {}, 0, "no size"));
    out.push_back(call({w32(w.fixture + fixture::competition, 0)}, {}, 1, "no competition"));
    out.push_back(call({w32(w.home + club::league, 0)}, {}, 2, "no league"));
    for (const std::uint32_t other : {league + 4, league ^ 0x80000000u, 1u})
        out.push_back(call({w32(w.fixture + fixture::competition, other)}, key(5), 3, "another competition " + hx(other)));
    for (const std::uint32_t flag : {1u, 0x80u, 0xffu, 0x100u})
        out.push_back(call({w8(w.stadium + stadium::never_postponed, flag)}, key(5), 4, "never postponed " + hx(flag)));
    // B. The nation's season: the key (-128..127, out of the table), the row's last day (each side of 60, negative), the year, the current day.
    const std::int32_t keys[] = {-1, 0, 1, 5, 33, 34, 35, 127, -2, -128};
    const std::uint32_t ends[] = {0x3c, 0x3d, 0x3b, 0, 0x7fff, 0x8000, 0xffff, 0x154, 0x155, 0x100, 0x78, 200, 365};
    const std::uint32_t days[] = {0, 1, 2, 59, 60, 61, 62, 100, 200, 339, 340, 341, 0x153, 0x154, 0x155, 0x7fff, 0x8000, 0xffff, 365, 366};
    for (const auto k : keys)
        for (const auto end : ends)
            for (const auto day : days) {
                if (rng.below(4) != 0) continue;
                const std::uint32_t row = w.nations + std::uint32_t(k) * nation_row::size;
                for (const std::uint32_t same_year : {1u, 0u}) {
                    Memory m = {w16(w.date + date::day, day)};
                    if (k >= 0 && k < 34) { m.push_back(w16(row + nation_row::end_day, end)); m.push_back(w16(row + nation_row::year, same_year ? r16(s, w.date + date::year) : r16(s, w.date + date::year) + 1)); }
                    out.push_back(call(std::move(m), key(k), end > 0x3c && end < 0x8000 ? 5 : 6, "nation key " + num(k) + " end " + hx(end) + " day " + num(std::int16_t(day)) + (same_year ? "" : " other year")));
                }
            }
    // C. The finances: the category byte 2, the object (none, one with each byte at +0x166), its check's answer, and the draw of the first one.
    for (const std::uint32_t category : {2u, 1u, 0x82u, 0u})
        for (const std::uint32_t object : {0u, 1u})
            for (const std::int32_t level : {-128, 0, 15, 16, 127, -1})
                for (const std::int32_t check : {-1, -2, -3, 0, 1, 127, -128, 0x1ff, -0x100}) {
                    if (category != 2 && (object || level != 0 || check != -1)) continue;
                    for (const std::uint32_t draw : {0u, 1u, 2500u, 5000u, 1000u, 10000u, 7500u, 3000u, 4999u}) {
                        Memory m = {w8(w.fixture + fixture::category, category), w8(finance_object + 0x166, std::uint32_t(level)), other_year(5)};
                        ce::append(m, draws(w, s, {draw}, rng.below(3) == 0 ? 0 : 50));
                        Answers answers = key(5);
                        answers.push_back({0x10103510, object ? finance_object : 0});
                        answers.push_back({0x100f55b0, std::uint32_t(check)});
                        auto item = call(std::move(m), answers, 7, "finance category " + num(category) + " object " + num(object) + " level " + num(level) + " check " + num(check) + " draw " + num(draw));
                        out.push_back(std::move(item));
                    }
                }
    // D. The weather's branches: the structured weather (thresholds known; the model names the bytes), the stadium's size, protection and the club's flag, and draws that
    // do and do not divide.
    for (unsigned n = 0; n < 5000; ++n) {
        Thresholds t;
        // The sky's thresholds and the temperature's apart, so a sky of 4 can come with a frozen temperature.
        t.sky_base = std::int8_t(rng.below(2) ? 10 : -20);
        t.temperature_base = std::int8_t(rng.below(2) ? 10 : 30);
        const std::int32_t precipitation_values[] = {5, 15, 25, 35, 45, 55, 8, 0, 9};
        const std::int32_t warmth_values[] = {5, 15, 25, 35, 45, 55, 65, 75, 0, -1, 100};
        const auto precipitation_byte = precipitation_values[rng.below(std::size(precipitation_values))], warmth_byte = warmth_values[rng.below(std::size(warmth_values))];
        const std::int32_t winds[] = {0, 1, 2, -1, 0, 2};
        const auto wind_byte = winds[rng.below(std::size(winds))];
        const std::uint32_t day = rng.below(3) == 0 ? rng.below(12) : rng.below(366);
        const bool category_two = rng.below(8) == 0;
        Memory m = region_pokes(region_at(real_region), t);
        ce::append(m, state_pokes(w, real_slot, precipitation_byte, warmth_byte, wind_byte));
        m.push_back(w16(w.fixture + fixture::day, day));
        m.push_back(w8(w.fixture + fixture::category, category_two ? 2 : 1));
        const std::int32_t capacities[] = {5000, 5001, 4999, 12500, 12501, 12000, 20000, 20001, 7500, 7501, 15000, 15001, 10000, 10001, 3000, 0x1388, 0x30d4, 0x30d5, 0x1d4c, 0x1d4d, 0x3a98, 0x3a99, 0x2710, 0x2711, 0x4e20, 0x4e21, 100000, -1};
        m.push_back(w32(w.stadium + stadium::capacity, std::uint32_t(capacities[rng.below(std::size(capacities))])));
        m.push_back(w8(w.stadium + stadium::protected_pitch, rng.below(4) == 0 ? 1 : 0));
        m.push_back(w8(w.home + club::small_club, rng.below(2) ? 1 : rng.pick({0u, 2u, 0x80u, 0x101u})));
        // Two draws; each is a multiple of the divisors the branches test, or one more.
        const std::uint32_t divisors[] = {10, 20, 50, 30, 150, 250, 4, 15, 25, 3, 8, 2500, 5000, 1000};
        std::vector<std::uint32_t> values;
        for (unsigned k = 0; k < 3; ++k) values.push_back(rng.below(2) ? divisors[rng.below(std::size(divisors))] * rng.below(40) : 1 + rng.below(1000));
        ce::append(m, draws(w, s, values, rng.below(3) == 0 ? rng.below(4) : 50));
        const auto chosen = std::int32_t(rng.pick({5u, 5u, 0u, 7u}));
        Answers answers = key(chosen);
        m.push_back(other_year(chosen));
        m.push_back(w16(w.date + date::day, 100));
        auto item = call(std::move(m), answers, 8, "weather branches " + num(n) + " bytes " + num(precipitation_byte) + "/" + num(warmth_byte) + "/" + num(wind_byte) + " day " + num(day));
        const auto model = model_weather(t, precipitation_byte, warmth_byte, wind_byte, day, category_two);
        const unsigned branch = model.precipitation == 5 && model.temperature >= 1 && model.temperature < 14 ? 0 : model.precipitation == 8 ? 1 : model.precipitation == 9 ? (model.sky == 4 ? 2 : 3) : 4;
        item.verify = [previous = item.verify, branch](State& st) { count_outcome(outcome_branch + branch); return previous(st); };
        out.push_back(std::move(item));
    }
}

// ==== TAIL ====
void weather_cases(State& s, std::vector<Case>& out) {
    if (s.pc != 0x10433da0 && s.pc != 0x10433080) return;
    const auto w = world_of(s);
    drift_cases(s, w, out);
    if (s.pc != 0x10433da0) return;
    zone_cases(s, w, out);
    fixture_cases(s, w, out);
    pitch_cases(s, w, out);
    postponement_cases(s, w, out);
}
const bool registered = [] {
    registry().blocks.emplace_back("weather", weather_cases);
    return true;
}();
}
void print_weather_outcomes() {
    std::cout << "\nweather postponement (play, 5, 6, 9, 0x12, other):";
    for (unsigned n = 0; n < 6; ++n) std::cout << ' ' << outcome_count(outcome_postpone + n);
    std::cout << "\nweather gates (stadium or size missing, no competition, no league, league differs, never postponed, nation season end > 60, <= 60, finance draw, weather reached):";
    for (unsigned n = 0; n < 9; ++n) std::cout << ' ' << outcome_count(outcome_gate + n);
    std::cout << "\nweather branches (precipitation 5, 8, 9 with sky 4, 9 otherwise, none):";
    for (unsigned n = 0; n < 5; ++n) std::cout << ' ' << outcome_count(outcome_branch + n);
    std::cout << "\nweather bytes written: precipitation 0..9 | sky 0..4 | wind 0 1 2 other | temperature <0 0 >0 | untouched:";
    for (unsigned n = 0; n < 10; ++n) std::cout << ' ' << outcome_count(outcome_precip + n);
    std::cout << " |";
    for (unsigned n = 0; n < 5; ++n) std::cout << ' ' << outcome_count(outcome_sky + n);
    std::cout << " |";
    for (unsigned n = 0; n < 4; ++n) std::cout << ' ' << outcome_count(outcome_wind + n);
    std::cout << " |";
    for (unsigned n = 0; n < 3; ++n) std::cout << ' ' << outcome_count(outcome_temperature + n);
    std::cout << " | " << outcome_count(outcome_untouched);
    std::cout << "\nweather source (stadium's locator, club's stadium's, nation's, none, own region, owner's region, first region, no fixture):";
    for (unsigned n = 0; n < 8; ++n) std::cout << ' ' << outcome_count(outcome_path + n);
    std::cout << "\nweather zone (0..6, other; category 2 below 10, from 10, not 2):";
    for (unsigned n = 0; n < 11; ++n) std::cout << ' ' << outcome_count(outcome_zone + n);
    std::cout << "\npitch code (0 1 2 4 8 0x10 0x20 0x40, other):";
    for (unsigned n = 0; n < 9; ++n) std::cout << ' ' << outcome_count(outcome_pitch + n);
    std::cout << "\nweather drift (clamped to 0, to 100, redrawn, not redrawn, no states, no slots, refill):";
    for (unsigned n = 0; n < 7; ++n) std::cout << ' ' << outcome_count(outcome_drift + n);
    std::cout << '\n';
}
}
