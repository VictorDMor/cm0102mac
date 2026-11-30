// Cases of 0x1011c330's section `s3` (game_unit_daily_s3.cpp): short windows on single people (the walk skips everyone before the person), with the person's
// bytes, the contract record, the club's ratings row, the singles and the date set so that every outcome of the section's chain of conditions is reached; the
// generated callees run (some answered where a value the snapshot cannot produce is needed). Run them with CM_GAME_UNIT_BLOCK="daily s3" while writing.
#include "game_unit_checks_daily.hpp"
#include <cstring>
#include <functional>
#include <random>

namespace {
using namespace cm::aot::game_unit_checks;
using namespace cm::aot::game_unit_checks::daily_cases;

std::uint32_t float_bits(float value) {
    std::uint32_t bits;
    std::memcpy(&bits, &value, 4);
    return bits;
}
std::vector<Write> double_write(std::uint32_t at, double value) {
    std::uint64_t bits;
    std::memcpy(&bits, &value, 8);
    return {w32(at, std::uint32_t(bits >> 32)), w32(at + 4, std::uint32_t(bits))};
}

// The record of a person's contract at its club (the contract index's row names it, the manager's table holds it: 0x10082f90's direct hit), or 0.
struct Target {
    unsigned index;
    std::uint32_t person, id, club, club_id, row, record, player, stats_row;
};
bool target_of(const Scenario& scenario, unsigned index, Target& out) {
    const auto person = scenario.person(index);
    const auto id = scenario.r32(person);
    const auto club = scenario.r32(person + 0x24);
    const auto player = scenario.r32(person + 0x14);
    if (club == 0 || player == 0) return false;
    const auto row = scenario.global(-0x7b9c) + id * 0x64;
    const auto slot = scenario.r32(row);
    if (std::int32_t(slot) < 0) return false;
    const auto record = scenario.r32(scenario.global(-0x7b7c)) + slot * 0x64;
    if (scenario.r32(record + 4) != scenario.r32(club)) return false;
    out = {index, person, id, club, scenario.r32(club), row, record, player, 0};
    return true;
}
}

GAME_UNIT_CASES("daily s3") {
    const auto seen = visited(scenario);
    if (seen.size() < 700) return;
    // People before index 652 with a club, a record and a direct contract; the small ids let the date poke make `id + day` cancel (id 0 with day 0, 2..9 with day -id).
    std::vector<Target> targets, small_ids;
    for (const auto index : seen) {
        Target target;
        if (index >= 652) break;
        if (!target_of(scenario, index, target)) continue;
        targets.push_back(target);
        // Ids 3 and 6 are left out: their moved dates fault in the generated code before this section (a table indexed by the day), on both sides.
        if (target.id < 10 && target.id != 3 && target.id != 6) small_ids.push_back(target);
    }
    if (targets.size() < 20 || small_ids.size() < 3) return;
    const auto date = scenario.toc(-0x7b80);
    const auto ratings = scenario.global(-0x7984);
    const auto singles = scenario.toc(-0x54f8);
    const auto constants = scenario.toc(-0x54f4);
    const auto stats = scenario.global(-0x7b3c);
    const auto pool_cells = pool(scenario);
    const auto size = (pool_cells.end - pool_cells.start) / 2 + 1;

    std::mt19937 random(0x53330001);
    const auto pick = [&](auto&&... values) {
        const std::uint32_t options[] = {std::uint32_t(values)...};
        return options[random() % sizeof...(values)];
    };
    const auto chance = [&](unsigned percent) { return random() % 100 < percent; };

    // One case on one person: the person's own bytes, the contract record, the club's ratings row and the thresholds set from the generator, the date and the
    // pool's samples chosen by `mode`.
    unsigned made = 0;
    std::string tags;
    const auto make = [&](const Target& t, bool staff_route, bool date_poke, unsigned mode) {
        tags.clear();
        std::vector<Write> writes = skipping(scenario, 0, t.index);
        // The level byte of the contract row: 0x32 and over goes straight to the section's second entry; below it the generated section 2 runs first and, for a job-11
        // person, the section's first entry follows it.
        if (!staff_route) writes.push_back(w8(t.row + 0x0a, pick(0x80, 0x32, 0xff, 0x40)));
        else if (chance(50)) writes.push_back(w8(t.row + 0x0a, pick(1, 5, 20, 0x31, 0xe)));
        if (chance(10)) { writes.push_back(w8(t.person + 0x62, pick(0, 5, 7, 12))); tags += " job"; }  // not a job-11 person: the first entry's test fails
        if (date_poke) tags += " date";
        if (date_poke) writes.push_back(w16(date, t.id == 0 ? 0 : std::uint32_t(-std::int32_t(t.id))));
        // The person's character bytes (+0x63 steadiness, +0x65 drive, +0x66 bearing, +0x67 ambition): the bands' edges and the 0x14 special case.
        for (const std::uint32_t at : {0x63u, 0x65u, 0x66u, 0x67u})
            if (chance(80)) writes.push_back(w8(t.person + at, pick(0, 1, 2, 5, 6, 0xa, 0xb, 0xf, 0x10, 0x14, 0x15, 0x80, 0xff, 0x7f, 0xf6, random() % 21)));
        // The player's mood (+0x45) and reputation (+0xa).
        if (chance(60)) writes.push_back(w8(t.player + 0x45, pick(0, 1, 0xff, 0x7f, 0x80, 0xfb, 10, 20)));
        // The contract: flags +0x48 (query bits 0x10, 0x1000, 0x200, 0x4) and +0x50 (cleared bits 0x40000000, 0x20000000, 0x80000000, 0x400000), the bytes the chain reads.
        std::uint32_t queried = 0, held = 0;
        for (const std::uint32_t bit : {0x10u, 0x1000u, 0x200u, 0x4u}) if (chance(50)) queried |= bit;
        for (const std::uint32_t bit : {0x40000000u, 0x20000000u, 0x80000000u, 0x400000u}) if (chance(70)) held |= bit;
        if (chance(10)) held = 0;
        if (chance(85)) writes.push_back(w32(t.record + 0x48, queried));
        if (chance(85)) writes.push_back(w32(t.record + 0x50, held));
        for (const std::uint32_t at : {0x44u, 0x46u, 0x4cu})
            if (chance(70)) writes.push_back(w8(t.record + at, pick(0, 1, 2, 3, 0x64, 0x9c, 0x80, 0xff, 0x62, 0x5f, random() % 120)));
        if (chance(60)) writes.push_back(w8(t.record + 0x5c, (scenario.u8(t.record + 0x5c) & ~8u) | (chance(70) ? 8u : 0u)));
        if (chance(60)) writes.push_back(w8(t.record + 0x60, pick(1, 2, 3, 7, 0xa1, 0x17, 0x40, 0)));
        // The club's ratings row (8 bytes by club id: +4 and +5 signed bytes).
        if (chance(85)) writes.push_back(w8(ratings + 8 * t.club_id + 4, pick(0, 1, 2, 3, 4, 0xff, 0x7f, 5, 10, 0xf0, 0x80, 0xf6)));
        if (chance(85)) writes.push_back(w8(ratings + 8 * t.club_id + 5, pick(0, 1, 2, 3, 4, 0xff, 0x7f, 5, 10)));
        // The thresholds of the first block's floating-point chain.
        if (chance(40)) append(writes, double_write(constants + 8 * 21, pick(0, 1) ? 6.65 : pick(0, 1) ? 1e9 : -1e9));
        if (chance(30)) writes.push_back(w32(singles + 0x18, float_bits(pick(0, 1, 2) == 0 ? 1e9f : pick(0, 1) ? 0.0f : -3.0f)));
        if (chance(25)) writes.push_back(w32(singles + 0x14, float_bits(pick(0, 1) ? 6.5f : 0.0f)));
        if (chance(25)) append(writes, double_write(stats + 0x18, pick(0, 1) ? 0.0 : 171.0));
        if (chance(25)) append(writes, double_write(constants + 8 * 24, pick(0, 1) ? 0.0 : 171.0));
        // The pool: a refill at the n-th draw of the call, constant samples (every remainder 0), or a seeded set.
        if (mode % 3 == 0) append(writes, cursor_back(scenario, random() % 40));
        else if (mode % 3 == 1) append(writes, constant_samples(scenario, pick(0, 1, 0x7fff, 0xffff), pick(0, 0, 1, 0x1234)));
        else append(writes, samples(scenario, random(), random() & 0xffff));
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{file_answer};
        // The first block's statistics (0x10303560 answered: the double stays the argument, the table's single at +0x10) and the large arm's limits.
        if (chance(35)) {
            answers.push_back({0x10303560, 0}); tags += " stats";
            writes.push_back(w32(singles + 0x10, float_bits(pick(0, 1, 2, 3, 4, 5) == 0 ? 70000.5f : pick(0, 1, 2) == 0 ? -70000.5f : pick(0, 1, 2) == 0 ? 0.5f : pick(0, 1) ? 3.5f : 2e10f)));
        }
        if (chance(10)) { answers.push_back({0x10082f20, 0}); tags += " nocontract"; }  // no contract found: the club comes from the job (5, 12) or none
        ++made;
        return window(scenario, t.index, "daily s3 #" + std::to_string(t.index) + " n" + std::to_string(made) + (staff_route ? " staff" : "") + tags, std::move(writes), std::move(answers));
    };

    // The chains of conditions, one case per outcome: every condition true (a base) and each in turn false, on the people with a small id. `conditions` are
    // functions that add the writes and answers making one condition true or false; the pool's samples are constant (every remainder the same).
    struct Plan {
        std::vector<Write> writes;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{file_answer};
        std::vector<Case::Poke> pokes;
        std::string tag;
    };
    using Condition = std::function<void(Plan&, bool)>;
    const auto run_chain = [&](const Target& t, bool staff, std::uint32_t value, const std::vector<Condition>& conditions, const std::string& name,
                               const std::function<void(Plan&)>& common, bool flips = true) {
        for (unsigned flip = flips ? 0 : unsigned(conditions.size()); flip <= conditions.size(); ++flip) {
            Plan plan;
            plan.writes = skipping(scenario, 0, t.index);
            append(plan.writes, constant_samples(scenario, value, 0));
            plan.writes.push_back(w16(date, t.id == 0 ? 0 : std::uint32_t(-std::int32_t(t.id))));
            if (!staff) plan.writes.push_back(w8(t.row + 0x0a, 0x80));
            common(plan);
            for (unsigned n = 0; n < conditions.size(); ++n) conditions[n](plan, n != flip);
            auto item = window(scenario, t.index, "daily s3 " + name + " #" + std::to_string(t.index) + (flip == conditions.size() ? " all true" : " false " + std::to_string(flip)),
                               std::move(plan.writes), std::move(plan.answers));
            item.pokes = std::move(plan.pokes);
            cases.push_back(std::move(item));
            // The base again with the pool's cursor n draws before its end, for the first person: the refill 0x1077b770 then falls at the n-th draw of the call, each
            // site of the chain in turn (after it the salt is new and the remainders change; the draws' count and order are what is compared).
            if (flip == conditions.size() && t.index == small_ids.front().index) {
                const Case base_case = cases.back();
                for (unsigned n = 0; n < 11; ++n) {
                    auto moved = base_case;
                    append(moved.memory, cursor_back(scenario, n));
                    moved.label += " cursor " + std::to_string(n);
                    cases.push_back(std::move(moved));
                }
            }
        }
    };
    // The chains run on the first and last of those people (the others add nothing the chains do not reach; the runs below use all of them).
    const std::vector<Target> chain_targets{small_ids.front(), small_ids.back()};
    const auto other_club = scenario.club(7) == small_ids[0].club ? scenario.club(8) : scenario.club(7);
    for (const auto& t : chain_targets) {
        // The club's two objects (+0x80 and +0x94, each holding a record at +0x1c) are built in spare contract records (the manager's table has thousands).
        const auto spare = [&](unsigned k) { return scenario.r32(scenario.global(-0x7b7c)) + 0x64 * (100 + k); };
        const auto board = spare(0), board_object = spare(1), scouts = spare(2), scouts_object = spare(3);
        const auto objects = [&](Plan& p) {
            p.writes.push_back(w32(t.club + 0x80, board));
            p.writes.push_back(w32(board + 0x1c, board_object));
            p.writes.push_back(w32(t.club + 0x94, scouts));
            p.writes.push_back(w32(scouts + 0x1c, scouts_object));
            p.writes.push_back(w16(scouts_object + 0x24, 100));
        };
        const std::vector<Condition> a5{
            [&](Plan& p, bool v) { if (!v) p.writes.push_back(w32(t.person + 0x24, other_club)); },
            [&](Plan& p, bool v) { p.writes.push_back(w16(date, v ? (t.id == 0 ? 0 : std::uint32_t(-std::int32_t(t.id))) : 10)); },
            [&](Plan& p, bool v) { p.answers.push_back({0x1014c2e0, v ? 1u : 0u}); if (v) p.answers.push_back({0x1014c2e0, 0}); },
            [&](Plan& p, bool v) { p.answers.push_back({0x10187680, v ? 0u : 2u}); },
            [&](Plan& p, bool v) { p.answers.push_back({0x10003dc0, v ? 0u : 1u}); },
            [&](Plan& p, bool v) { p.answers.push_back({0x100d3150, v ? 0u : 1u}); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.row + 0x0a, v ? 5 : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w32(singles + 0x18, float_bits(v ? 1.0f : 1e9f))); },
            [&](Plan& p, bool v) { append(p.writes, double_write(stats + 0x10, v ? 1144.0 : 1.0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x44, v ? 100 : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w16(t.player + 0x0a, v ? 0x7000 : 0)); },
            [&](Plan& p, bool v) { if (!v) p.writes.push_back(w32(t.club + 0x94, 0)); },
            [&](Plan& p, bool v) { p.answers.push_back({0x100d2f50, v ? 100u : 0u}); },
            [&](Plan& p, bool v) { p.writes.push_back(w16(scouts_object + 0x24, v ? 100 : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x15, v ? 1 : 0)); p.answers.push_back({0x103d4390, v || true ? t.record : 0u}); },
        };
        const auto a5_common = [&](Plan& p) {
            p.answers.push_back({0x10303560, 0});
            p.answers.push_back({0x100eba60, 0});
            objects(p);
        };
        for (const auto value : {0u, 3u}) run_chain(t, true, value, a5, "a5 v" + std::to_string(value), a5_common);
        // The day's remainder of 14 cancels the id on other days than -id (id 0: day 14; else -id - 14): the base only.
        {
            auto day14 = a5;
            day14[1] = [&](Plan& p, bool) { p.writes.push_back(w16(date, t.id == 0 ? 14 : std::uint32_t(-std::int32_t(t.id) - 14))); };
            run_chain(t, true, 0, day14, "a5 day14", a5_common, false);
        }
        run_chain(t, true, 0, {a5[0]}, "a5 no contract", [&](Plan& p) { p.answers.push_back({0x10082f20, 0}); });
        // The statistics block: the table's single at +0x10 is the answered statistic; the limits of the draw below it, the thresholds, the board's bytes.
        const std::vector<Condition> a3{
            [&](Plan& p, bool v) { if (!v) p.writes.push_back(w32(t.club + 0x80, 0)); },
            [&](Plan& p, bool v) { if (!v) p.writes.push_back(w32(board + 0x1c, 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w32(singles + 0x14, float_bits(v ? 0.0f : 6.5f))); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(board_object + 0x3d, v ? 0x80 : 0x20)); },
            [&](Plan& p, bool v) { append(p.writes, double_write(constants + 8 * 21, v ? 1e9 : -1e9)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(board_object + 0x36, v ? 3 : 0)); p.writes.push_back(w8(board_object + 0x3d, v ? 0x80 : 0xd3)); },
        };
        // The pool starts at 0 (the first draw of the section comes out 0) and changes at the first statistics call: constant samples of 3, or (the limit
        // 196604 and the sum 1900514) the draw whose sum goes past the limit and is held at it.
        // The second statistic equal to the threshold (the table's double 21 is 6.65: set to the answered statistic 6.5) must not pass `less than`.
        run_chain(t, true, 0, {a3[2], a3[3], [&](Plan& p, bool) { append(p.writes, double_write(constants + 8 * 21, 6.5)); }}, "a3 equal", [&](Plan& p) {
            p.answers.push_back({0x10303560, 0});
            objects(p);
            p.writes.push_back(w32(singles + 0x10, float_bits(6.5f)));
            p.pokes.push_back({0x10303560, constant_samples(scenario, 3, 0)});
        }, false);
        for (const auto limit : {6.5f, 70000.5f, -70000.5f, 0.5f, 2e10f, 196604.0f, -3.5f})
            run_chain(t, true, 0, a3, "a3 " + std::to_string(int(limit)), [&](Plan& p) {
                p.answers.push_back({0x10303560, 0});
                objects(p);
                p.writes.push_back(w32(singles + 0x10, float_bits(limit)));
                auto later = constant_samples(scenario, limit == 196604.0f ? 0 : 3, limit == 196604.0f ? 1900514 : 0);
                p.pokes.push_back({0x10303560, later});
            });
        for (const auto limit : {6.5f, 70000.5f}) {
            // The same with nothing answered: the statistics the game computes (the thresholds of the chain are then the table's).
            (void)limit;
        }
    }
    // The watched list's moves (B1), the row byte's draws (B2), the pending review (B3), the statistics row's draw and the mood's move (B4): from the second entry.
    for (const auto& t : chain_targets) {
        // A competition pointer (a club's +0x30: the address of a word holding the competition's id) whose table slot holds an object.
        const auto table = scenario.global(-0x7b5c);
        std::uint32_t comp_ptr = 0, comp_id = 0;
        for (unsigned i = 0; i < 400 && comp_ptr == 0; ++i)
            if (const auto candidate = scenario.r32(scenario.club(i) + 0x30); candidate != 0 && scenario.r32(table + 4 * scenario.r32(candidate)) != 0) {
                comp_ptr = candidate;
                comp_id = scenario.r32(candidate);
            }
        const auto watched = scenario.toc(-0x7484);
        const std::vector<Condition> b1{
            [&](Plan& p, bool v) { if (!v) p.writes.push_back(w32(watched, 0)); },
            [&](Plan& p, bool v) { p.answers.push_back({0x1070c3f0, v ? 1u : 0u}); },
            [&](Plan& p, bool v) { p.answers.push_back({0x1070c710, v ? t.club_id : t.club_id + 1}); },
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x48, v ? 0 : 0x10)); },
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x50, v ? 0 : 1)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x4c, v ? 5 : 0)); },
            [&](Plan& p, bool v) { if (!v) p.answers.push_back({0x10082f90, 0}); },
        };
        run_chain(t, false, 0, b1, "b1", [&](Plan& p) { p.answers.push_back({0x1070d650, 0}); p.answers.push_back({0x1070c7f0, 0}); });
        // No club (no contract found): the watched list's other arm.
        run_chain(t, false, 0, {b1[0], b1[1]}, "b1 no contract", [&](Plan& p) { p.answers.push_back({0x10082f20, 0}); p.answers.push_back({0x1070c7f0, 0}); });
        // The row byte's draws and the review flag.
        const std::vector<Condition> b2{
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.row + 0x0a, v ? 0x80 : 0)); },
            [&](Plan& p, bool v) { p.answers.push_back({0x10187680, v ? 0u : 2u}); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.player + 0x45, v ? 0x14 : 0xfb)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x5c, v ? 8 : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x50, v ? 0 : 1)); },
            [&](Plan& p, bool v) { p.answers.push_back({0x1037f110, v ? 0u : 1u}); },
            [&](Plan& p, bool v) { p.answers.push_back({0x1014c2e0, v ? 0u : 1u}); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x60, v ? 0x21 : 7)); },
        };
        for (const auto value : {0u, 9u, 39u, 100u, 45u}) run_chain(t, false, value, b2, "b2 v" + std::to_string(value), [&](Plan&) {});
        // The statistics row's draw (B4): one draw in ten (the sums are multiples of ten), the competition's row, the answers of 0x100d9480 / 0x100d94d0, the mood.
        const std::vector<Condition> b4{
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.club + 0x30, v ? comp_ptr : 0)); },
            [&](Plan& p, bool v) { if (comp_id != 0 && !v) p.writes.push_back(w32(table + 4 * comp_id, 0)); },
            [&](Plan& p, bool v) { p.answers.push_back({0x10459b50, v ? t.record : 0u}); p.writes.push_back(w8(t.record + 4 + 0, scenario.u8(t.record + 4))); },
            [&](Plan& p, bool v) { p.answers.push_back({0x100d9480, v ? 1u : 0u}); },
            [&](Plan& p, bool v) { p.answers.push_back({0x100d94d0, v ? 1u : 0u}); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.player + 0x45, v ? 3 : 13)); },
        };
        for (const auto value : {0u, 10u, 7u}) run_chain(t, false, value, b4, "b4 v" + std::to_string(value), [&](Plan&) {});
    }

    // The bit 0x80000000 of +0x50 (a draw below the bearing byte, one in 15; or the wish above 2, the day's remainder and the morale), with the samples 0, 1, 15.
    for (const auto& t : chain_targets) {
        const std::vector<Condition> third{
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x50, v ? 0x80000000u : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x66, v ? 2 : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x46, v ? 5 : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x44, v ? 100 : 0)); },
        };
        for (const auto value : {0u, 1u, 15u}) run_chain(t, false, value, third, "third v" + std::to_string(value), [&](Plan&) {});
        // The wish exactly 2 (not above 2): no second draw.
        auto wish2 = third;
        wish2[2] = [&](Plan& p, bool) { p.writes.push_back(w8(t.record + 0x46, 2)); };
        run_chain(t, false, 1, wish2, "third wish2", [&](Plan&) {}, false);
    }

    // The renew flag's clearing (bit 0x10 of +0x48 clear: the age against the drive, the club's rating against the score, the kind, the character bytes, the
    // draw) and the bonus flag's (bit 4: set, the draws compared; clear, the bearing's band against the club's rating, one draw).
    for (const auto& t : chain_targets) {
        const std::vector<Condition> renew{
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x48, 0)); p.writes.push_back(w8(t.person + 0x65, 5)); p.answers.push_back({0x10718130, v ? 300u : 5u}); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(ratings + 8 * t.club_id + 4, v ? 0xf0 : 0x7f)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x60, v ? 0xa1 : 0x17)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x67, v ? 5 : 0x14)); },
        };
        for (const auto value : {0u, 1u}) run_chain(t, false, value, renew, "renew v" + std::to_string(value), [&](Plan&) {});
        const std::vector<Condition> bonus{
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x48, v ? 0 : 4)); p.writes.push_back(w8(t.person + 0x66, 5)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x63, v ? 15 : 3)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x67, v ? 15 : 3)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(ratings + 8 * t.club_id + 5, v ? 0x7f : 0)); },
        };
        for (const auto value : {0u, 1u, 3u}) run_chain(t, false, value, bonus, "bonus v" + std::to_string(value), [&](Plan&) {});
        const std::vector<Condition> bonus_set{
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x48, v ? 4 : 0)); p.writes.push_back(w8(ratings + 8 * t.club_id + 5, 6)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x66, v ? 5 : 0)); },
        };
        for (const auto value : {0u, 1u, 4u, 9u}) run_chain(t, false, value, bonus_set, "bonus set v" + std::to_string(value), [&](Plan&) {});
    }

    // The unhappy and transfer flags and the two bit-clearing chains of +0x50 (0x40000000, 0x20000000), for a club rating above 2, in 1..2 and below 1: every draw of
    // the flag part on its way, the date making the id and the day cancel (and `% 7` hold).
    for (const auto& t : chain_targets) {
        for (const std::uint32_t standing : {5u, 1u, 0u}) {
            const std::vector<Condition> flag_part{
                [&, standing](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x48, v ? 0x1200 : 0)); p.writes.push_back(w8(ratings + 8 * t.club_id + 4, standing)); },
                [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x66, v ? 5 : 0xc)); p.writes.push_back(w8(t.person + 0x63, 12)); p.writes.push_back(w8(t.record + 0x46, 5)); },
                [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x50, v ? 0x60000000u : 0)); },
            };
            for (const auto value : {0u, 1u, 7u}) run_chain(t, false, value, flag_part, "flags r" + std::to_string(standing) + " v" + std::to_string(value), [&](Plan&) {});
        }
    }

    // The renew flag set (bit 0x10 of +0x48): the club's rating against the score of -2 (steadiness 0x14, ambition 0 or 0x14 for -5): equal, above, below.
    for (const auto& t : chain_targets) {
        for (const std::uint32_t standing : {0xfeu, 0xffu, 0xfdu, 0xfbu, 0xfau}) {
            const std::vector<Condition> renew_set{
                [&, standing](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x48, v ? 0x10 : 0)); p.writes.push_back(w8(ratings + 8 * t.club_id + 4, standing)); },
                [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x63, 0x14)); p.writes.push_back(w8(t.person + 0x67, v ? 0 : 0x14)); },
            };
            run_chain(t, false, 0, renew_set, "renew set r" + std::to_string(standing), [&](Plan&) {});
        }
    }

    // Runs: both routes, date pokes for the people whose id is small, every pool mode.
    // The bit 0x80000000 of +0x50 (a draw below the bearing byte, one in 15; or the wish above 2, the day's remainder and the morale), with the samples 0, 1, 15.
    for (const auto& t : small_ids) {
        const std::vector<Condition> third{
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x50, v ? 0x80000000u : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x66, v ? 2 : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x46, v ? 5 : 0)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x44, v ? 100 : 0)); },
        };
        for (const auto value : {0u, 1u, 15u}) run_chain(t, false, value, third, "third v" + std::to_string(value), [&](Plan&) {});
        // The wish exactly 2 (not above 2): no second draw.
        auto wish2 = third;
        wish2[2] = [&](Plan& p, bool) { p.writes.push_back(w8(t.record + 0x46, 2)); };
        run_chain(t, false, 1, wish2, "third wish2", [&](Plan&) {}, false);
    }

    // The renew flag's clearing (bit 0x10 of +0x48 clear: the age against the drive, the club's rating against the score, the kind, the character bytes, the
    // draw) and the bonus flag's (bit 4: set, the draws compared; clear, the bearing's band against the club's rating, one draw).
    for (const auto& t : small_ids) {
        const std::vector<Condition> renew{
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x48, 0)); p.writes.push_back(w8(t.person + 0x65, 5)); p.answers.push_back({0x10718130, v ? 300u : 5u}); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(ratings + 8 * t.club_id + 4, v ? 0xf0 : 0x7f)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.record + 0x60, v ? 0xa1 : 0x17)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x67, v ? 5 : 0x14)); },
        };
        for (const auto value : {0u, 1u}) run_chain(t, false, value, renew, "renew v" + std::to_string(value), [&](Plan&) {});
        const std::vector<Condition> bonus{
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x48, v ? 0 : 4)); p.writes.push_back(w8(t.person + 0x66, 5)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x63, v ? 15 : 3)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x67, v ? 15 : 3)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(ratings + 8 * t.club_id + 5, v ? 0x7f : 0)); },
        };
        for (const auto value : {0u, 1u, 3u}) run_chain(t, false, value, bonus, "bonus v" + std::to_string(value), [&](Plan&) {});
        const std::vector<Condition> bonus_set{
            [&](Plan& p, bool v) { p.writes.push_back(w32(t.record + 0x48, v ? 4 : 0)); p.writes.push_back(w8(ratings + 8 * t.club_id + 5, 6)); },
            [&](Plan& p, bool v) { p.writes.push_back(w8(t.person + 0x66, v ? 5 : 0)); },
        };
        for (const auto value : {0u, 1u, 4u, 9u}) run_chain(t, false, value, bonus_set, "bonus set v" + std::to_string(value), [&](Plan&) {});
    }

    // Runs: both routes, date pokes for the people whose id is small, every pool mode.
    for (unsigned round = 0; round < 2; ++round)
        for (const auto& t : small_ids) {
            for (unsigned mode = 0; mode < 6; ++mode) cases.push_back(make(t, false, true, mode));
            for (unsigned mode = 0; mode < 6; ++mode) cases.push_back(make(t, true, true, mode));
        }
    for (unsigned n = 0; n < 40; ++n) {
        const auto& t = targets[random() % targets.size()];
        cases.push_back(make(t, n % 2 == 0, false, n));
    }
    (void)size;
}
