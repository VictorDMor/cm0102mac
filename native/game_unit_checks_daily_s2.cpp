// Cases of 0x1011c330's section `s2` (game_unit_daily_s2.cpp): windows that visit one person (the people before are skipped, the game
// date is the person's own cycle day so the day's test passes) with the person's, the player's, the club's and the contract's bytes,
// the answers of the callees and the pooled generator's samples chosen to reach the section's outcomes. Most windows are drawn from a
// fixed generator over the edges of every comparison the section makes; the rest are directed (the clause blocks one at a time, the
// refill at each draw). Run them with CM_GAME_UNIT_BLOCK="daily s2" while writing, then with every block.
#include "game_unit_checks_daily.hpp"
#include <bit>
#include <cstdlib>
#include <random>

using namespace cm::aot::game_unit_checks;
using namespace cm::aot::game_unit_checks::daily_cases;

namespace {
// Scratch records (0x10082f90's answer, the day's query answer, the club's record the rating reads).
constexpr std::uint32_t scratch_contract = scratch_base + 0x50000, scratch_query = scratch_base + 0x51000, scratch_record = scratch_base + 0x52000;
constexpr std::uint32_t frame_size = 0x340, carry_at = 0x294;
// The contract's fields (game_unit_daily_s2.cpp).
namespace contract_at { inline constexpr std::uint32_t level = 0x46, value = 0x4c, clauses = 0x50, state = 0x60; }
namespace person_field { inline constexpr std::uint32_t same_word = 0x0c, age = 0x5d, form = 0x64, drive = 0x65, bearing = 0x66, ambition = 0x67; }
namespace player_field { inline constexpr std::uint32_t current = 0x04, rating_a = 0x0a, rating_c = 0x0c, kind = 0x0f, attribute_11 = 0x11, condition = 0x45; }

// The clause bits the section tests (the table's), for the directed windows.
constexpr std::uint32_t clause_bits[] = {0x1, 0x2, 0x8, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000, 0x10000,
                                         0x20000, 0x40000, 0x80000, 0x200000, 0x400000, 0x1000000, 0x800000};

struct Recipe {
    unsigned index = 0;                  // the person
    int query = 0;                       // the day's query answer: 0 none, 1 the person's own record, 2 another
    bool has_contract = true;
    std::uint32_t level = 0, value = 0, clauses = 0, state = 0;
    std::int32_t form = 0, drive = 0, bearing = 0, ambition = 0, age = 20;
    std::uint32_t current = 0, rating_a = 0, rating_c = 0, kind = 0, attribute_11 = 0, condition = 1;
    std::uint32_t row = 0, carry = 0;
    bool has_club_record = true;
    std::uint32_t club_byte = 0, club_strength = 0;
    std::vector<std::uint32_t> samples;  // the sums the first draws are to give (salt 0), then random
    int refill_at = -1;                  // the draw (0-based) that refills the pool, or -1
    std::uint32_t fill_seed = 1;
    std::vector<std::uint32_t> answers_100d3150, answers_10187650, answers_1037fa70, answers_103f43b0, answers_1014c2e0, answers_10303090;
};
}

GAME_UNIT_CASES("daily s2") {
    const auto seen = visited(scenario);
    if (seen.size() < 700) return;
    const auto contracts = scenario.global(-0x7b9c);
    const auto cells = pool(scenario);
    const auto table = scenario.toc(-0x54f4);
    const auto date = scenario.toc(-0x7b80);
    const auto cn = [&](unsigned n) { return std::bit_cast<double>(std::uint64_t(scenario.r32(table + 8 * n)) << 32 | scenario.r32(table + 8 * n + 4)); };
    std::vector<unsigned> players;
    for (const auto index : seen) {
        if (index >= 652) break;
        const auto person = scenario.person(index);
        if (scenario.r32(person + person_at::player) != 0 && scenario.r32(person + person_at::club) != 0) players.push_back(index);
    }
    if (players.size() < 8) return;

    // Trace every window (CM_GAME_UNIT_TRACE_ALL=1: the coverage check) or a fixed share of them.
    const bool trace_every = std::getenv("CM_GAME_UNIT_TRACE_ALL") != nullptr;
    // One window from a recipe.
    const auto build = [&](const Recipe& r, const std::string& label) {
        const auto person = scenario.person(r.index);
        const auto id = scenario.r32(person + person_at::id);
        const auto player = scenario.r32(person + person_at::player);
        const auto club = scenario.r32(person + person_at::club);
        const auto row = contracts + id * 0x64 + 0xa;
        auto memory = skipping(scenario, 0, r.index);
        const auto put = [&](Write w) { memory.push_back(w); };
        put(w16(date, std::uint32_t(std::int32_t(id) % 365)));
        put(w8(contract_at::level + scratch_contract, r.level));
        put(w8(contract_at::value + scratch_contract, r.value));
        put(w32(contract_at::clauses + scratch_contract, r.clauses));
        put(w8(contract_at::state + scratch_contract, r.state));
        put(w32(scratch_query + 0xc, r.query == 1 ? scenario.r32(person + person_field::same_word) : scenario.r32(person + person_field::same_word) ^ 1));
        put(w8(person + person_field::form, r.form));
        put(w8(person + person_field::drive, r.drive));
        put(w8(person + person_field::bearing, r.bearing));
        put(w8(person + person_field::ambition, r.ambition));
        put(w8(person + person_field::age, r.age));
        put(w16(player + player_field::current, r.current));
        put(w16(player + player_field::rating_a, r.rating_a));
        put(w16(player + player_field::rating_c, r.rating_c));
        put(w8(player + player_field::kind, r.kind));
        put(w8(player + player_field::attribute_11, r.attribute_11));
        put(w8(player + player_field::condition, r.condition));
        put(w8(row, r.row));
        put(w16(scenario.sp() - frame_size + carry_at, r.carry));
        put(w32(club + 0x2c, r.has_club_record ? scratch_record : 0));
        put(w8(scratch_record + 0x11f, r.club_byte));
        put(w16(club + 0x1ec, r.club_strength));
        // The pool: the first samples are the recipe's (read after the cursor), the cursor placed so that draw `refill_at` refills.
        const auto first = r.refill_at < 0 ? cells.start - 2 : cells.end - 2 * std::uint32_t(r.refill_at);
        put(w32(cells.cursor_cell, first));
        put(w32(cells.salt_cell, 0));
        std::mt19937 fill(r.fill_seed);
        for (std::uint32_t n = 0; n < 40; ++n) {
            const auto sum = n < r.samples.size() ? r.samples[n] : std::uint32_t(fill());
            // draw n reads cursor + 2 (n + 1) while that is within the pool, then (after the refill) from the start
            const std::uint32_t at = r.refill_at < 0 ? cells.start + 2 * n
                                     : (n < std::uint32_t(r.refill_at) ? first + 2 * (n + 1) : cells.start + 2 * (n - r.refill_at));
            put(w16(at, sum));
        }
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{file_answer, archive_answer};
        // A person without a contract has no club either (the original sets r28 to 0 whenever r27 is 0): 0x10082f20 answers 0 and the job
        // is neither 5 nor 12, which would give the person's own club.
        if (r.has_contract) answers.emplace_back(0x10082f90, scratch_contract);
        else { answers.emplace_back(0x10082f20, 0); put(w8(person + person_at::job, 7)); }
        answers.emplace_back(0x100dc4d0, r.query == 0 ? 0 : scratch_query);
        // The loop's injury update 0x10187450 draws once before the section: answered, the recipe's first sample is the section's first draw.
        answers.emplace_back(0x10187450, 0);
        const auto add = [&](std::uint32_t entry, const std::vector<std::uint32_t>& values) { for (const auto v : values) answers.emplace_back(entry, v); };
        add(0x100d3150, r.answers_100d3150);
        add(0x10187650, r.answers_10187650);
        add(0x1037fa70, r.answers_1037fa70);
        add(0x103f43b0, r.answers_103f43b0);
        add(0x1014c2e0, r.answers_1014c2e0);
        add(0x10303090, r.answers_10303090);
        auto item = window(scenario, r.index, label, memory, answers);
        // A case with a poke is traced (--call-trace pairs every callee's arguments and registers): an empty poke on the loop's first callee.
        if (trace_every) item.pokes.push_back({0x10082f20, {}});
        return item;
    };

    // A recipe whose fields are drawn from the edges of every comparison; `rng` is the generator's state.
    std::mt19937 rng(0x5eed);
    const auto pick = [&](auto... values) {
        const std::int32_t list[] = {std::int32_t(values)...};
        return list[rng() % sizeof...(values)];
    };
    const auto small_bytes = [&]() { return rng() % 3 ? pick(-128, -100, -5, -1, 0, 1, 2, 5, 20, 100, 127) : std::int32_t(rng() % 256) - 128; };
    const auto sample_value = [&]() {
        switch (rng() % 8) {
            case 0: return std::uint32_t(0);
            case 1: return std::uint32_t(rng() % 5);
            case 2: return std::uint32_t(rng() % 20) * 20;
            case 3: return std::uint32_t(200 * (rng() % 300));
            case 4: return std::uint32_t(1 + rng() % 100);
            case 5: return std::uint32_t(rng() % 1000);
            default: return std::uint32_t(rng() % 0x10000);
        }
    };
    const auto answers_of = [&](unsigned n, auto make) {
        std::vector<std::uint32_t> values;
        for (unsigned i = 0; i < n; ++i) values.push_back(make());
        return values;
    };
    const auto random_recipe = [&]() {
        Recipe r;
        r.index = players[rng() % players.size()];
        r.query = int(rng() % 3);
        r.has_contract = rng() % 8 != 0;
        r.level = rng() % 256;
        r.value = rng() % 4 ? std::uint32_t(rng() % 256) : pick(0, 55, 56, 127, 128, 255, 0x38);
        r.clauses = rng() % 5 == 0 ? 0 : (rng() % 3 ? std::uint32_t(rng()) & std::uint32_t(rng()) : std::uint32_t(rng()));
        if (rng() % 4 == 0) r.clauses |= 0x30321 & std::uint32_t(rng());
        if (rng() % 3 == 0) r.clauses |= 0x100000;
        r.state = pick(0, 4, 5, 6, 7, 0x15, 0x26);
        r.form = small_bytes(); r.drive = small_bytes(); r.bearing = small_bytes(); r.ambition = small_bytes();
        r.age = pick(10, 16, 17, 18, 19, 20, 23, 24, 25, 30);
        r.row = rng() % 3 ? std::uint32_t(rng() % 50) : pick(0, 14, 15, 16, 49);
        // the player's current ability: the leave test compares the row byte with the scaled ability's low byte (signed)
        const auto wanted = std::int32_t(r.row) + 1 + std::int32_t(rng() % (rng() % 2 ? 6 : 120));
        r.current = rng() % 12 == 0 ? std::uint32_t(rng() % 0x10000) : std::uint32_t(std::int32_t(wanted / cn(12)) + std::int32_t(rng() % 3) - 1);
        r.rating_a = pick(0, 0x109a, 0x109b, 0x2000, 0x7fff, 0xffff);
        r.rating_c = pick(0, 0xea5, 0xea6, 0xea7, 0x4000, 0xffff);
        r.kind = pick(0, 0xe, 0xf, 0x20, 0x80);
        r.attribute_11 = pick(0, 0xe, 0xf, 0x20, 0x80);
        r.condition = std::uint32_t(pick(0, 1, 1, 5, -1, -5, 127, -128)) & 0xff;
        r.carry = rng() % 3 ? std::uint32_t(rng() % 0x10000) : pick(0, 1, 0xffff, 0x8000, 0x7fff);
        r.has_club_record = rng() % 5 != 0;
        r.club_byte = rng() % 256;
        r.club_strength = rng() % 3 ? std::uint32_t(rng() % 0x10000) : pick(0, 1000, 5000, 0x7fff, 0x8000);
        for (unsigned n = 0; n < 40; ++n) r.samples.push_back(n == 0 ? (rng() % 3 ? 0 : 1) : sample_value());
        r.refill_at = rng() % 3 == 0 ? int(rng() % 30) : -1;
        r.fill_seed = rng();
        r.answers_100d3150 = answers_of(6, [&]() { return std::uint32_t(rng() % 2); });
        r.answers_10187650 = answers_of(4, [&]() { return rng() % 2 ? std::uint32_t(rng() % 0x10000) : pick(0xf830, 0x8000, 0xe000, 0xfc18, 0xffff, 0, 1); });
        r.answers_1037fa70 = answers_of(3, [&]() { return std::uint32_t(rng() % 256); });
        r.answers_103f43b0 = answers_of(2, [&]() { return std::uint32_t(rng() % 2); });
        r.answers_1014c2e0 = answers_of(2, [&]() { return std::uint32_t(rng() % 2); });
        r.answers_10303090 = answers_of(2, [&]() { return std::uint32_t(rng() % 256); });
        return r;
    };
    // The clause blocks one at a time, success and failure of the modulus draw, with the refill at each of the block's draws.
    const auto reaching = [&](unsigned index) {
        // A person who reaches the clause blocks: no event, no state rule, a row byte above the low one, the leave test passed, no
        // young person's rating, no condition draw. The leave test needs the row byte below the scaled ability's low byte.
        Recipe r;
        r.index = index;
        r.has_contract = true;
        r.level = 10;
        r.value = 10;
        r.row = 20;
        r.age = 20;
        r.current = std::uint32_t(60 / cn(12)) + 1;
        r.clauses = 0x4;  // a bit no clause block tests: the section goes on to the condition draw and the blocks
        r.condition = 0;
        r.kind = 0;
        r.attribute_11 = 0;
        r.answers_100d3150 = {1, 1};
        r.samples = {1};
        return r;
    };
    for (const auto bit : clause_bits)
        for (const int mode : {0, 2}) {
            if (mode == 2 && bit != 0x20 && bit != 0x20000) continue;
            Recipe r = reaching(players[bit % players.size()]);
            r.clauses = bit;
            r.query = mode == 2 ? 1 : 0;
            r.answers_100d3150 = {1, 0};
            r.answers_103f43b0 = {0};
            for (const int success : {0, 1})
                for (const int refill : {-1, 1, 2, 3}) {
                    Recipe x = r;
                    x.samples = {1, 3u, success ? 0xffffu : 0u, 7u + std::uint32_t(refill + 1)};
                    x.refill_at = refill;
                    cases.push_back(build(x, "daily s2 clause " + hex(bit) + " mode " + std::to_string(mode) + (success ? " success" : " failure") + " refill " + std::to_string(refill)));
                }
        }
    // The guards: 0x1 skipped by 0x100d3150, the blocks that test a query's answer, 0x800000 skipped by 0x103f43b0, several blocks in a row.
    {
        Recipe r = reaching(players[1]);
        r.clauses = 0x1 | 0x2;
        r.answers_100d3150 = {1, 1};
        r.samples = {1, 3, 0xffff, 5, 3, 0xffff, 6};
        cases.push_back(build(r, "daily s2 first block skipped"));
        r.clauses = 0x800000 | 0x1000000;
        r.answers_103f43b0 = {1};
        r.samples = {1, 3, 0xffff, 5, 3, 0xffff, 6};
        cases.push_back(build(r, "daily s2 last block skipped"));
        for (const std::uint32_t answer : {0x8u, 0x20u, 0x28u, 0x100u, 0x7u})
            for (const int success : {0, 1})
                for (const int refill : {-1, 1, 2, 3, 4, 5, 6}) {
                    r = reaching(players[2]);
                    r.clauses = 0x4;
                    r.answers_1037fa70 = {answer, answer};
                    const std::uint32_t pass = success ? 0xffffu : 0u;
                    r.samples = {1, 3, pass, 5, 3, pass, 6};
                    r.refill_at = refill;
                    cases.push_back(build(r, "daily s2 query blocks " + hex(answer) + (success ? " success" : " failure") + " refill " + std::to_string(refill)));
                }
    }
    // The rest of the section, block by block, from the same base person: edges of every comparison, the callees' answers around them.
    const auto add = [&](const Recipe& r, const std::string& label) { cases.push_back(build(r, "daily s2 " + label)); };
    const auto half = [](std::int32_t value) { return std::uint32_t(value) & 0xffff; };
    {   // A: the day's event (one draw in 200), the injury manager's two answers, the limit
        for (const std::uint32_t second_sum : {0u, 4999u})
            for (const int delta : {-1, 0, 1})
                for (const int x : {1000, 0, -32768, 32767, 1050}) {
                    Recipe r = reaching(players[0]);
                    const auto threshold = -1000 - std::int32_t(second_sum % 5000);
                    r.samples = {0, second_sum, 12345, 7};
                    r.answers_10187650 = {half(threshold + delta), half(x)};
                    add(r, "event delta " + std::to_string(delta) + " x " + std::to_string(x) + " sum " + std::to_string(second_sum));
                }
        for (int refill = 0; refill < 4; ++refill) {
            Recipe r = reaching(players[0]);
            r.samples = {0, 0, 12345, 7};
            r.answers_10187650 = {half(-1001), half(0)};
            r.refill_at = refill;
            add(r, "event refill " + std::to_string(refill));
        }
        // The large arm of the limit's draw (a limit beyond +-0xffff): the constants cn(10) and cn(11) set so that a halfword answer reaches it.
        for (const int x : {-32768, 32767, -13103, -13104, 13111, 13112, 13107, 100})
            for (const int refill : {-1, 2, 3}) {
                Recipe r = reaching(players[3]);
                r.samples = {0, 0, 54321, 7777, 9};
                r.answers_10187650 = {half(-2000), half(x)};
                r.refill_at = refill;
                auto item = build(r, "daily s2 event large x " + std::to_string(x) + " refill " + std::to_string(refill));
                const auto high = [](double v) { return std::uint32_t(std::bit_cast<std::uint64_t>(v) >> 32); };
                const auto low = [](double v) { return std::uint32_t(std::bit_cast<std::uint64_t>(v)); };
                item.memory.push_back(w32(table + 88, high(5.0)));
                item.memory.push_back(w32(table + 92, low(5.0)));
                cases.push_back(item);
            }
    }
    {   // B: the contract's bonus clause: a draw below the bearing plus 5
        for (const int bearing : {-6, -5, -4, 0, 100, 122})
            for (const std::uint32_t pass : {0u, 1u}) {
                Recipe r = reaching(players[1]);
                r.clauses = 0x100000;
                r.bearing = bearing;
                r.samples = {1, pass, 7, 3};
                add(r, "bonus clause bearing " + std::to_string(bearing) + " draw " + std::to_string(pass));
            }
        for (const int refill : {1, 2}) {
            Recipe r = reaching(players[1]);
            r.clauses = 0x100000;
            r.bearing = 0;
            r.samples = {1, 0, 7};
            r.refill_at = refill;
            add(r, "bonus clause refill " + std::to_string(refill));
        }
    }
    {   // C: the contract's state nibble 5 or 6 for a person above 23, the club query's answer
        for (const std::uint32_t state : {0u, 4u, 5u, 6u, 7u, 0x15u, 0x16u, 0x36u})
            for (const int age : {23, 24})
                for (const std::uint32_t answer : {0u, 1u, 0x100u}) {
                    Recipe r = reaching(players[2]);
                    r.state = state;
                    r.age = age;
                    r.answers_1014c2e0 = {answer};
                    add(r, "state " + hex(state) + " age " + std::to_string(age) + " answer " + hex(answer));
                }
    }
    {   // D: a low row byte: one day in 20, a draw below the ambition, the second draw and the statistics query's reading
        for (const int ambition : {0, 5, -3})
            for (const std::uint32_t limit_sum : {0u, 3u})
                for (const std::uint32_t r13_sum : {0u, 7u, 19u})
                    for (const int delta : {34, 35, 36, 0x80}) {
                        Recipe r = reaching(players[3]);
                        r.row = 5;
                        r.ambition = ambition;
                        r.samples = {1, 0, limit_sum, r13_sum, 9, 3};
                        r.answers_10303090 = {std::uint32_t(r13_sum % 20 + std::uint32_t(delta)) & 0x1ff};
                        add(r, "low row ambition " + std::to_string(ambition) + " sums " + std::to_string(limit_sum) + "," + std::to_string(r13_sum) + " delta " + std::to_string(delta));
                    }
        for (const std::uint32_t row : {0u, 14u, 15u, 16u})
            for (const std::uint32_t first : {0u, 1u, 20u}) {
                Recipe r = reaching(players[4]);
                r.row = row;
                r.samples = {1, first, 0, 0, 9};
                r.answers_10303090 = {100};
                add(r, "low row " + std::to_string(row) + " first " + std::to_string(first));
            }
        for (int refill = 1; refill <= 5; ++refill) {
            Recipe r = reaching(players[4]);
            r.row = 5;
            r.ambition = 5;
            r.samples = {1, 0, 0, 7, 9};
            r.answers_10303090 = {100};
            r.refill_at = refill;
            add(r, "low row refill " + std::to_string(refill));
        }
    }
    {   // E: the leave test, row byte against the scaled ability's low byte (signed)
        for (const std::uint32_t row : {20u, 0u, 49u}) {
            std::vector<std::uint32_t> values;
            if (row == 20) values = {0, 132, 133, 134, 140, 141, 853, 854, 1700};
            if (row == 0) values = {0, 6, 7, 8};
            if (row == 49) values = {326, 327, 333, 334};
            for (const auto current : values) {
                Recipe r = reaching(players[5]);
                r.row = row;
                r.current = current;
                r.samples = {1, 1};
                add(r, "leave row " + std::to_string(row) + " current " + std::to_string(current));
            }
        }
    }
    {   // F: the base value from the gap between the ability and the row byte, against the ambition plus 0x50, 0x7d (a contract) or 0x8c
        struct Arm { const char* name; bool contract; std::uint32_t flags; std::uint32_t answer; std::int32_t upper; };
        const Arm arms[] = {{"contract 1", true, 0x1, 0, 0x7d}, {"contract 20000", true, 0x20000, 0, 0x7d}, {"contract 20", true, 0x20, 0, 0x7d},
                            {"contract 200", true, 0x200, 0, 0x7d}, {"contract 10000", true, 0x10000, 0, 0x7d},
                            {"answer 1", true, 0x1, 1, 0x8c}, {"no bits", true, 0x40, 0, 0x8c}, {"no contract", false, 0, 0, 0x8c}};
        for (const auto& arm : arms)
            for (const unsigned person : {0u, 2u}) {
                const auto probes = std::string(arm.name) == "contract 1" || std::string(arm.name) == "no contract" || std::string(arm.name) == "answer 1" || std::string(arm.name) == "no bits" ? 6u : 2u;
                for (unsigned probe = 0; probe < probes; ++probe) {
                    const std::int32_t gap = 100, delta = std::int32_t(probe % 3) - 1;
                    Recipe r = reaching(players[person]);
                    r.row = 0;
                    r.current = std::uint32_t(gap);
                    r.has_contract = arm.contract;
                    r.clauses = arm.flags;
                    r.answers_100d3150 = {arm.answer, 1};
                    r.ambition = (probe < 3 ? gap - 0x50 : gap - arm.upper) - delta;
                    r.form = std::int32_t(7 * person) - 4;
                    r.drive = 3 + std::int32_t(probe);
                    r.bearing = -2 * std::int32_t(probe);
                    r.samples = {1, 1};
                    add(r, std::string("base ") + arm.name + " person " + std::to_string(person) + " probe " + std::to_string(probe));
                }
            }
    }
    {   // G: the carry and the query's answer
        const int drives[] = {-128, -3, 0, 7, 127};
        const std::uint32_t carries[] = {0, 5, 0xfffb, 0x7fff, 0x8000, 1, 0xffff};
        for (unsigned n = 0; n < 70; ++n) {
            Recipe r = reaching(players[n % players.size()]);
            r.query = 1 + int(n % 2);
            r.clauses = pick(0x20, 0x20000, 0x40, 0x20020, 4);
            r.carry = carries[rng() % 7];
            r.drive = drives[rng() % 5];
            r.age = pick(23, 24, 20);
            r.rating_a = pick(0, 0x109a, 0x109b);
            r.samples = {1, sample_value(), sample_value(), sample_value(), 3, 0xffff, 3, 0xffff};
            add(r, "carry " + std::to_string(n));
        }
        for (const int refill : {1, 2}) {
            Recipe r = reaching(players[6]);
            r.query = 1;
            r.clauses = 0x40;
            r.carry = 5;
            r.age = 30;
            r.samples = {1, 2, 3};
            r.refill_at = refill;
            add(r, "carry refill " + std::to_string(refill));
        }
    }
    {   // H: a young person with a rating below the threshold: the contract's level against the club's
        const std::uint32_t bytes[] = {0, 100, 200, 255, 0x7f, 0x80};
        const std::uint32_t strengths[] = {0, 1000, 3000, 5000, 8000, 12000, 20000, 0x8000, 0xffff};
        for (unsigned n = 0; n < 110; ++n) {
            Recipe r = reaching(players[n % players.size()]);
            r.clauses = 0x4;
            r.rating_c = pick(0xea5, 0xea6);
            r.age = pick(16, 17, 18, 19, 12);
            r.bearing = small_bytes();
            r.drive = small_bytes();
            r.has_club_record = n % 7 != 0;
            r.club_byte = bytes[rng() % 6];
            r.club_strength = strengths[rng() % 9];
            r.level = std::uint32_t(pick(-128, -1, 0, 3, 5, 7, 8, 100, 127)) & 0xff;
            r.samples = {1, sample_value(), sample_value(), 4};
            add(r, "raised " + std::to_string(n));
        }
        for (const int refill : {1, 2}) {
            Recipe r = reaching(players[7]);
            r.clauses = 0x4;
            r.rating_c = 0;
            r.age = 16;
            r.level = 100;
            r.samples = {1, 4, 5};
            r.refill_at = refill;
            add(r, "raised refill " + std::to_string(refill));
        }
    }
    {   // I: the caps on the running value (the clause 0x40000), the player's kind and its eleventh attribute
        const int bearings[] = {-128, 0, 25, 30, 127, 5, -5};
        for (unsigned n = 0; n < 50; ++n) {
            Recipe r = reaching(players[n % players.size()]);
            r.clauses = n % 2 ? 0x40000 : 0x4;
            r.bearing = bearings[rng() % 7];
            r.ambition = small_bytes();
            r.form = small_bytes();
            r.kind = pick(0, 0xe, 0xf, 0x80);
            r.attribute_11 = pick(0, 0xe, 0xf, 0x80);
            r.row = rng() % 3 ? 0 : 20;
            r.current = std::uint32_t(std::int32_t(r.row) + 50 + std::int32_t(rng() % 300));
            r.samples = {1, 1, 3, 0xffff, 5};
            add(r, "caps " + std::to_string(n));
        }
    }
    {   // the condition draw after the caps (a nonzero draw ends the section), with and without a clause after it
        for (const std::int32_t condition : {0, 1, -1, 5, 127, -128})
            for (const std::uint32_t draw : {0u, 3u})
                for (const std::uint32_t clauses : {4u, 6u}) {
                    Recipe r = reaching(players[2]);
                    r.condition = std::uint32_t(condition) & 0xff;
                    r.clauses = clauses;
                    r.samples = {1, draw, 3, 0xffff, 5};
                    add(r, "condition " + std::to_string(condition) + " draw " + std::to_string(draw) + " clauses " + hex(clauses));
                }
        for (const int refill : {1, 2}) {
            Recipe r = reaching(players[2]);
            r.condition = 5;
            r.samples = {1, 3, 4};
            r.refill_at = refill;
            add(r, "condition refill " + std::to_string(refill));
        }
    }
    constexpr unsigned random_windows = 300;
    for (unsigned n = 0; n < random_windows; ++n) {
        const auto recipe = random_recipe();
        cases.push_back(build(recipe, "daily s2 random " + std::to_string(n)));
    }
}
