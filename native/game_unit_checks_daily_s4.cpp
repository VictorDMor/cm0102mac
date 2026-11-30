// Cases of 0x1011c330's section `s4` (game_unit_daily_s4.cpp): windows that visit one person (everyone before is skipped) with the person's
// contract, record, club and the game date poked so that each of the section's blocks, conditions and draw sites is reached and each
// comparison is taken both ways, under several pool states (the samples, the cursor that puts a refill at each draw). Built with
// game_unit_checks_daily.hpp. Run them with CM_GAME_UNIT_BLOCK="daily s4" while writing, then with every block.
//
// The pokes come from a fixed-seed generator over the fields the section reads, so the cases are the same on every run.
#include "game_unit_checks_daily.hpp"
#include <bit>
#include <optional>
#include <random>

namespace {
using namespace cm::aot::game_unit_checks;
using namespace cm::aot::game_unit_checks::daily_cases;

// A person whose day reaches section s4: a player with a club and a contract with it (the contract index row names the contract, whose +4 is
// the club).
struct Subject {
    unsigned index;
    std::uint32_t id, person, player, row, contract, club;
};

std::optional<Subject> subject_of(const Scenario& scenario, unsigned index) {
    const auto person = scenario.person(index);
    Subject found{index, scenario.r32(person + person_at::id), person, scenario.r32(person + person_at::player), 0, 0, 0};
    if (found.player == 0 || scenario.r32(person + 0xc) == 0) return std::nullopt;
    found.row = scenario.global(-0x7b9c) + found.id * 0x64;
    const auto slot = std::int32_t(scenario.r32(found.row));
    if (slot < 0 || (scenario.u8(found.row + 0xc) >> 2 & 3) == 2) return std::nullopt;
    found.contract = scenario.r32(scenario.global(-0x7b7c)) + std::uint32_t(slot) * 0x64;
    const auto club_index = scenario.r32(found.contract + 4);
    found.club = scenario.club(club_index);
    if (scenario.r32(found.club) != club_index || scenario.r32(found.club + 0x2c) == 0) return std::nullopt;
    if (scenario.r32(person + person_at::club) != found.club || scenario.r32(found.club + 0x90) == 0) return std::nullopt;
    return found;
}

Write wd(std::uint32_t at, double value, unsigned half) {
    const auto bits = std::bit_cast<std::uint64_t>(value);
    return w32(at + 4 * half, half == 0 ? std::uint32_t(bits >> 32) : std::uint32_t(bits));
}
void put_double(std::vector<Write>& to, std::uint32_t at, double value) {
    to.push_back(wd(at, value, 0));
    to.push_back(wd(at, value, 1));
}

// The values a case may give the fields the section reads. An arm fixes a base value for the fields that steer the section into it; a case gives
// each field its base value, or (one time in eight) another from its list, so that single conditions break one by one.
constexpr std::uint32_t traits[] = {0, 1, 3, 5, 8, 0xe, 0xf, 0x10, 0x14, 0x7f, 0x80, 0xf6, 0xfb, 0x20, 0x40};
constexpr std::uint32_t ratings[] = {0x1676, 0x1677, 0x1000, 0x2000, 0x7000, 0x7ffd, 0x8000, 0x1388, 0x1387, 0x1482, 0x1483, 0x500, 0x1770, 0x1fff, 0};
constexpr double doubles[] = {-1e30, -1000.0, -1.0, 0.0, 0.5, 1.0, 3.0, 7.0, 1e6, 1e30};
constexpr float singles_values[] = {-1e9f, -3.0f, 0.0f, 1.0f, 5.0f, 1e9f};

struct Arm {
    const char* name;
    std::uint32_t conditions, status;
    // Base values by offset (person, contract, record, club): 0 means "random".
    std::vector<std::pair<std::uint32_t, std::uint32_t>> person, contract, record;
    std::uint32_t club_standing;
    // The day condition the arm needs: (add, modulus, target), (id + add + day) % modulus == target; modulus 0: any day.
    int add, modulus, target;
    bool statistics = false;   // some cases answer the statistics queries
};

// One case's pokes for `subject` in `arm`.
std::vector<Write> pokes(const Scenario& scenario, const Subject& subject, const Arm& arm, std::mt19937& random) {
    std::vector<Write> w;
    // About half the cases keep every base value; the others change one or two fields (counted in the order they are drawn below).
    const unsigned first = random() % 80, second = random() % 80;
    unsigned drawn = 0;
    const auto vary = [&] { const auto at = drawn++; return at == first || at == second; };
    const auto choose = [&](const std::vector<std::pair<std::uint32_t, std::uint32_t>>& base, std::uint32_t offset, std::vector<std::uint32_t> options, std::uint32_t fallback) {
        std::uint32_t value = fallback;
        for (const auto& [at, v] : base) if (at == offset) value = v;
        if (value == 0xffffffffu) return options[random() % options.size()];  // a base of -1: a different value every case
        return vary() ? options[random() % options.size()] : value;
    };
    const auto person = subject.person, contract = subject.contract, record = subject.player, club = subject.club;
    w.push_back(w32(contract + 0x50, vary() ? std::uint32_t(random()) & 0x1e0d0011u : arm.conditions));
    std::uint32_t status = arm.status;
    if (vary()) status = std::uint32_t(random()) & 0x1e0;
    w.push_back(w32(contract + 0x48, status));
    const std::vector<std::uint32_t> trait_options(std::begin(traits), std::end(traits)), rating_options(std::begin(ratings), std::end(ratings));
    for (const std::uint32_t offset : {0x63u, 0x65u, 0x66u, 0x67u, 0x68u, 0x69u}) w.push_back(w8(person + offset, choose(arm.person, offset, trait_options, 5)));
    w.push_back(w8(person + person_at::job, choose(arm.person, 0x62, {0xb, 5, 7}, 0xb)));
    w.push_back(w8(person + 0x5e, choose(arm.person, 0x5e, {0, 1, 2, 0xa, 0x14, 0x7f}, 0)));
    w.push_back(w8(person + 0x5d, choose(arm.person, 0x5d, {0x10, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1f, 0x20, 0x21, 0x22}, 0x20)));
    w.push_back(w8(contract + 0x4c, choose(arm.contract, 0x4c, {0, 1, 0x40, 0x60, 0x69, 0x6a, 0x9c, 0x9b, 0xa0, 0x7f, 0x80, 0xfb}, 0x30)));
    for (const std::uint32_t offset : {0x44u, 0x45u}) w.push_back(w8(contract + offset, choose(arm.contract, offset, {0, 1, 2, 0x15, 0x14, 0xf0, 0x7f, 5, 3}, 2)));
    w.push_back(w8(contract + 0x46, choose(arm.contract, 0x46, {0, 1, 3, 5}, 0)));
    w.push_back(w8(contract + 0x5c, choose(arm.contract, 0x5c, {0, 1}, 0)));
    {
        // The pay is compared with a number the club's table gives: small and large each time.
        const std::uint32_t pays[] = {0, 1, 100, 100000, 0x7fffffff, 0xffffff00, 0x20000};
        w.push_back(w32(contract + 0x0c, pays[random() % 7]));
    }
    for (const std::uint32_t offset : {0xau, 0xcu, 0x4u, 0x6u}) {
        // The ratings the draws are compared with (up to 4,499) come out above and below on different cases.
        const std::uint32_t ups[] = {0x7000, 0x1000, 0x1200, 0x1500, 0x1800};
        std::uint32_t base = choose(arm.record, offset, rating_options, 0x2000);
        if (base == 0x7000 && random() % 2) base = ups[random() % 5];
        w.push_back(w16(record + offset, base));
    }
    for (const std::uint32_t offset : {0x14u, 0x15u}) w.push_back(w8(record + offset, choose(arm.record, offset, {0x14, 0, 0x13}, 0x14)));
    w.push_back(w16(club + 0x1ec, vary() ? rating_options[random() % rating_options.size()] : arm.club_standing));
    w.push_back(w8(subject.row + 0xc, (scenario.u8(subject.row + 0xc) & 0xf) | (random() % 8 == 0 ? 0x10 : 0)));
    // The club moved (the loop's byte): person +0x24 names another club than the contract's.
    if (random() % 10 == 0) w.push_back(w32(person + person_at::club, scenario.club(1) == club ? scenario.club(2) : scenario.club(1)));
    // The game date: the day the arm's remainder condition needs, or another.
    const auto id = std::int32_t(subject.id);
    const auto reaching = [&](int add, int modulus, int target) { return std::uint32_t((target - (id + add) % modulus + modulus) % modulus); };
    std::uint32_t day = arm.modulus == 7 ? std::uint32_t(-(id % 7)) & 0xffff : arm.modulus ? reaching(arm.add, arm.modulus, arm.target) + std::uint32_t(arm.modulus) * (random() % (350 / arm.modulus)) : std::uint32_t(random() % 365);
    if (vary()) {
        const std::uint32_t days[] = {reaching(0, 10, 0), reaching(8, 14, 0), reaching(5, 14, 9), reaching(5, 30, 13), std::uint32_t(-(id % 7)) & 0xffff, 0, 100, 200, 364, 355, 360, 262, 280};
        day = days[random() % 13];
    }
    w.push_back(w16(scenario.toc(-0x7b80), day));
    if (vary() || random() % 12 == 0) w.push_back(w16(scenario.toc(-0x7b80) + 2, scenario.u16(scenario.toc(-0x7b80) + 2) + (random() % 2 ? 1 : 0xffff)));
    // The club table's signed byte +4 (the last check before the report call).
    {
        const std::uint32_t bytes[] = {0, 0xfe, 0xff, 0x80, 0x7f, 1};
        w.push_back(w8(scenario.global(-0x7984) + scenario.r32(club) * 8 + 4, bytes[random() % 6]));
    }
    // The statistics object's doubles and the unit's numbers the comparisons read.
    const auto stat = scenario.global(-0x7b3c);
    const auto constants = scenario.toc(-0x54f4), singles = scenario.toc(-0x54f8);
    if (random() % 3 == 0) {
        w.push_back(w32(stat + 0x18, scenario.r32(constants + 0xc0)));
        w.push_back(w32(stat + 0x1c, scenario.r32(constants + 0xc4)));
    } else {
        put_double(w, stat + 0x18, doubles[random() % 10]);
    }
    put_double(w, stat + 0x10, doubles[random() % 10]);
    // The thresholds the statistics numbers are compared with: mostly values that let a comparison pass, some that do not.
    static constexpr double low[] = {-1e30, -1.0, 0.0, 0.1, 0.5}, high[] = {1e30, 1e6, 3.0, 1.0};
    if (random() % 4 != 0) put_double(w, constants + 8 * 26, low[random() % 5]);
    else put_double(w, constants + 8 * 26, doubles[random() % 10]);
    if (random() % 4 != 0) put_double(w, constants + 8 * 27, low[random() % 5]);
    else put_double(w, constants + 8 * 27, doubles[random() % 10]);
    if (random() % 4 != 0) put_double(w, constants + 8 * 28, high[random() % 4]);
    else put_double(w, constants + 8 * 28, doubles[random() % 10]);
    if (random() % 4 != 0) put_double(w, constants + 8 * 29, low[random() % 5]);
    else put_double(w, constants + 8 * 29, doubles[random() % 10]);
    w.push_back(w32(singles + 0x1c, std::bit_cast<std::uint32_t>(singles_values[random() % 6])));
    w.push_back(w32(singles + 0x10, std::bit_cast<std::uint32_t>(singles_values[random() % 6])));
    return w;
}
}

GAME_UNIT_CASES("daily s4") {
    const auto seen = visited(scenario);
    if (seen.size() < 700) return;
    std::vector<Subject> subjects;
    for (const auto index : seen) {
        if (index >= 652) break;
        if (const auto found = subject_of(scenario, index)) subjects.push_back(*found);
    }
    if (subjects.size() < 8) return;
    constexpr std::uint32_t all_blocks = 0x0e380010u;  // rebel, hungry, proud, unrest, moody, quiet, key job
    const Arm arms[] = {
        // The blocks one after the other (the settled block's two branches), ending in the young or late arm.
        {"blocks", all_blocks, 0x1e0, {{0x66, 0xffffffffu}, {0x5d, 0xffffffffu}}, {{0x45, 0xffffffffu}}, {}, 0x7fff, 0, 10, 0},
        {"settled", all_blocks | 0x1000000, 0x1e0, {{0x66, 0xffffffffu}, {0x5d, 0xffffffffu}}, {{0x45, 0xffffffffu}}, {}, 0x7fff, 0, 14, 0},
        {"restless", all_blocks | 0x40000, 0x1e0, {{0x66, 0xffffffffu}, {0x5d, 0xffffffffu}}, {{0x45, 0xffffffffu}}, {}, 0x7fff, 0, 0, 0},
        // The key job block: only its condition, a record that passes every test but the draws.
        {"key job", 0x10, 0, {{0x62, 0xb}, {0x63, 0x20}, {0x65, 0}, {0x67, 0xffffffffu}, {0x69, 0}, {0x5d, 0xffffffffu}}, {{0x44, 0xffffffffu}, {0x45, 2}, {0x46, 0}}, {{0xa, 0xffffffffu}}, 0x7fff, 8, 14, 0},
        // The settled block's second branch to its end.
        {"settled else", 0, 0, {{0x65, 5}, {0x63, 0x20}, {0x67, 2}}, {{0x4c, 0x30}}, {{0x14, 0x14}, {0x15, 0x14}, {0x4, 0x7000}, {0xc, 0x2000}}, 0x7fff, 0, 7, 0},
        // The young arm: the statistics queries and their comparisons.
        {"young", 0, 0, {{0x5e, 0}, {0x5d, 0x10}}, {{0x44, 0x7f}}, {}, 0x7fff, 5, 14, 9, true},
        // The young arm left for the late arm (the club's standing under the draw: the rating query runs; the day suits the late arm only).
        {"young late", 0, 0, {{0x5e, 0}, {0x5d, 0x10}}, {{0x44, 0x7f}}, {{0x6, 0x2000}, {0xa, 0x7000}}, 0x1000, 5, 30, 13, true},
        // The late arm: a person whose state byte is not 0.
        {"late", 0, 0, {{0x5e, 0xffffffffu}}, {{0x44, 0x7f}}, {{0xa, 0x7000}}, 0x7fff, 5, 30, 13, true},
    };
    std::mt19937 random(0x54c0de);
    const auto cells = pool(scenario);
    const auto size = (cells.end - cells.start) / 2 + 1;
    const unsigned per_arm_counts[] = {300, 300, 150, 400, 600, 1300, 800, 2000};
    const unsigned sweep_variants[] = {2, 1, 1, 1, 1, 1, 0, 1};
    constexpr unsigned sweep_length = 110;
    // The callee answers of a case (random draws in the order the cases always had), and the statistics arms' extra pokes.
    const auto answers_of = [&](unsigned arm_index, const Arm& arm, unsigned k, std::vector<Write>& memory, std::mt19937& random) {
        // Whole walks answer 0x10305700 (the archive file); a window that reaches it for a person the checker has no host for does too.
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{file_answer, archive_answer};
        // The check 0x100d3150 (settled block's second branch, key job block) says no for almost everyone: answered 0 in half the cases of those arms.
        if ((arm_index == 3 || arm_index == 4) && k % 2 == 0) answers.push_back({0x100d3150, 0});
        if ((arm_index == 0 || arm_index == 1) && k % 4 == 0) answers.push_back({0x100d3150, 0});
        if (arm_index < 5 && random() % 6 == 0) answers.push_back({0x10103510, 0});  // no club-contract record: the settled block's lapse and its pay read
        if (arm.statistics && k % 5 < 3) {
            // The statistics queries answered (the checker serves r3 on both sides and leaves f1, which holds the query's `prior` argument, the poked
            // single at the singles table +0x10: every number then is that value), so the comparisons are taken both ways.
            const std::uint32_t answers_for[] = {0, 1, 2, 3, 4, 5, 20, 40, 0x7f, 0x80};
            answers = {file_answer, {0x10305700, answers_for[random() % 10]}, {0x10303560, 0}, {0x10303090, answers_for[random() % 10]}, {0x103031f0, 0}};
            if (arm_index >= 6) {
                answers.push_back({0x10187680, random() % 4});
                if (random() % 3 != 0) answers.push_back({0x102aed80, 1});
            }
            {
                const double big[] = {-1e30, -1e30, 0.0, 1e30};
                put_double(memory, scenario.toc(-0x54f4) + 8 * 29, big[random() % 4]);
                if (random() % 2) memory.push_back(w32(scenario.toc(-0x54f8) + 0x10, std::bit_cast<std::uint32_t>(1e9f)));
            }
            append(memory, constant_samples(scenario, 5 * (random() % 40), 5 * (random() % 20)));
        }
        return answers;
    };
    // The one main case (young late #149) whose path reaches the late arm's statistics draws: kept to be run again with the refills moved.
    struct Deep { std::vector<Write> memory; std::vector<std::pair<std::uint32_t, std::uint32_t>> answers; unsigned index; };
    std::optional<Deep> deep;
    unsigned n = 0;
    for (unsigned arm_index = 0; arm_index < std::size(arms); ++arm_index) {
        const auto& arm = arms[arm_index];
        for (unsigned k = 0; k < per_arm_counts[arm_index]; ++k, ++n) {
            const auto& subject = subjects[(k * 7 + random() % 5) % subjects.size()];
            auto memory = pokes(scenario, subject, arm, random);
            append(memory, skipping(scenario, 0, subject.index));
            // The pool: random samples with a salt, constant samples (every remainder alike), or the cursor that puts the refill at a draw.
            switch (k % 6) {
                case 0: append(memory, samples(scenario, n + 1, std::uint32_t(random()) & 0xffff)); break;
                case 1: append(memory, constant_samples(scenario, random() % 3 == 0 ? 0u : random() & 0xffff, random() & 0xffff)); break;
                case 2: append(memory, samples(scenario, n * 3 + 2, 0)); break;
                case 3: append(memory, samples(scenario, n + 5, std::uint32_t(random()) & 0xffff)); append(memory, cursor_back(scenario, k % 37)); break;
                case 4: append(memory, constant_samples(scenario, 0, 0)); append(memory, cursor_back(scenario, (k / 6) % 61)); break;
                default: append(memory, samples(scenario, n + 9, std::uint32_t(random()) & 0xffff)); append(memory, cursor_back(scenario, (k * 5) % size % 64)); break;
            }
            const auto answers = answers_of(arm_index, arm, k, memory, random);
            if (arm_index == 6 && k == 149) deep = Deep{memory, answers, subject.index};
            cases.push_back(window(scenario, subject.index, std::string("daily s4 ") + arm.name + " #" + std::to_string(k) + " person " + std::to_string(subject.index), memory,
                                   answers));
        }
    }
    // The window of the sweep and anchored cases ends after the next visited person.
    const auto after = [&](unsigned index) {
        unsigned found = index, counted = 0;
        for (const auto next : seen) if (next > index && counted++ < 1) found = next;
        return found;
    };
    // A second subject to follow the first: the next in the list, set up as the "blocks" arm (every block draws against the person's bytes and writes the result to
    // the contract), its own fields only. The window then ends after it, and a draw too many at the end of the first person's path moves its draws.
    std::mt19937 follow_random(0xf0110);
    const auto follower = [&](const Subject& first, std::vector<Write>& memory, std::size_t& follower_index) {
        follower_index = 0;
        for (std::size_t at = 0; at < subjects.size(); ++at) if (subjects[at].index > first.index + 1 + follow_random() % 40) { follower_index = at; break; }
        if (follower_index == 0) return false;
        const auto& second = subjects[follower_index];
        const auto in = [](std::uint32_t at, std::uint32_t base, std::uint32_t size) { return at >= base && at < base + size; };
        for (const auto& write : pokes(scenario, second, arms[0], follow_random))
            if (in(write.address, second.person, 0x70) || in(write.address, second.contract, 0x64) || in(write.address, second.player, 0x20)) memory.push_back(write);
        append(memory, skipping(scenario, first.index + 1, second.index));
        return true;
    };
    // The refill sweep: a base case of each arm (its pokes, samples and answers) run again with the pool's end moved so that the refill 0x1077b770
    // falls at the n-th draw of the call, for every n up to the longest path. The pool's end is moved, not the cursor, so that every sample before
    // the refill is the walk's own. Each case carries a poke that changes nothing, so that the call trace compares it (the sites are paired).
    {
        std::mt19937 sweep_random(0x5eed4);
        const auto end_cell = scenario.toc(-0x7b88), cursor_now = scenario.r32(cells.cursor_cell);
        const auto noop = [&] {
            const auto at = scenario.person(0) + 0x6f;
            return Case::Poke{0x10082f20, {w8(at, scenario.u8(at))}};
        };
        for (unsigned arm_index = 0; arm_index < std::size(arms); ++arm_index) {
            const auto& arm = arms[arm_index];
            for (unsigned v = 0; v < sweep_variants[arm_index]; ++v) {
                const auto& subject = subjects[(v * 11 + sweep_random() % 5) % subjects.size()];
                auto memory = pokes(scenario, subject, arm, sweep_random);
                append(memory, skipping(scenario, 0, subject.index));
                append(memory, samples(scenario, 100 + v, std::uint32_t(sweep_random()) & 0xffff));
                const unsigned k = arm.statistics ? 5 * v : v;
                const auto answers = answers_of(arm_index, arm, k, memory, sweep_random);
                for (unsigned back = 0; back <= sweep_length; ++back) {
                    auto moved = memory;
                    moved.push_back(w32(end_cell, cursor_now + 2 * back));
                    auto item = window(scenario, after(subject.index), std::string("daily s4 sweep ") + arm.name + " v" + std::to_string(v) + " refill " + std::to_string(back) + " person " + std::to_string(subject.index),
                                       std::move(moved), answers);
                    item.pokes = {noop()};
                    cases.push_back(std::move(item));
                }
            }
        }
    }
    // Anchored refills: a poke at a callee of the path sets the pool's cursor n samples before its end, so that the refill falls at the n-th draw after
    // that call (the poke fires at every call of the callee; the last one before the draws is what counts). Variants of an arm's base case under
    // random samples reach the deep draws that a sweep from the person's start does not (each condition must pass).
    {
        std::mt19937 anchor_random(0xa11c04);
        struct Anchor { unsigned arm; std::uint32_t call; unsigned draws, variants; const char* what; };
        const Anchor anchors[] = {
            {3, 0x100d3150, 7, 12, "key job's draws"},        // 0x1012649c..0x1012671c
            {6, 0x10187680, 4, 12, "young arm, club under the draw"},  // 0x10126f88, 0x10126ff0, 0x10127058
        };
        unsigned g = 0;
        for (const auto& anchor : anchors) {
            const auto& arm = arms[anchor.arm];
            for (unsigned v = 0; v < anchor.variants; ++v) {
                const auto& subject = subjects[(g * 13 + v * 5 + anchor_random() % 5) % subjects.size()];
                auto memory = pokes(scenario, subject, arm, anchor_random);
                append(memory, skipping(scenario, 0, subject.index));
                append(memory, samples(scenario, 300 + g * 40 + v, std::uint32_t(anchor_random()) & 0xffff));
                const auto answers = answers_of(anchor.arm, arm, 5 * v, memory, anchor_random);
                // The same case without the poke runs to the end of the table: a draw too many at the end of the person's path shifts every later draw.
                if (anchor.arm == 6 || anchor.arm == 3) {
                    auto following = memory;
                    std::size_t second = 0;
                    if (follower(subject, following, second))
                        cases.push_back(window(scenario, subjects[second].index, std::string("daily s4 tail ") + anchor.what + " v" + std::to_string(v) + " person " + std::to_string(subject.index), std::move(following), answers));
                }
                for (unsigned n = 0; n < anchor.draws; ++n) {
                    auto item = window(scenario, after(subject.index), std::string("daily s4 anchored ") + anchor.what + " v" + std::to_string(v) + " draw " + std::to_string(n) + " person " + std::to_string(subject.index),
                                       memory, answers);
                    item.pokes = {{anchor.call, cursor_back(scenario, n)}};
                    cases.push_back(std::move(item));
                }
            }
            ++g;
        }
    }
    // Numbers that let the statistics comparisons pass (the answered queries leave the poked single in f1), for the arms that end in them.
    const auto favour = [&](std::vector<Write>& memory) {
        const auto stat = scenario.global(-0x7b3c), constants = scenario.toc(-0x54f4), singles = scenario.toc(-0x54f8);
        put_double(memory, stat + 0x10, 1.0);
        put_double(memory, stat + 0x18, 1.0);
        for (const auto index : {26u, 27u, 29u}) put_double(memory, constants + 8 * index, -1e30);
        put_double(memory, constants + 8 * 28, 1e30);
        memory.push_back(w32(singles + 0x10, std::bit_cast<std::uint32_t>(1e9f)));
        memory.push_back(w32(singles + 0x1c, std::bit_cast<std::uint32_t>(1e9f)));
    };
    if (deep) {
        // The late statistics with numbers that pass, run to the end of the table (no poke): the last draws of the routine are seen by the later people's draws.
        auto memory = deep->memory;
        favour(memory);
        auto answers = deep->answers;
        answers.push_back({0x10303560, 0});
        for (unsigned n = 0; n < 6; ++n) {  // each with another follower
            auto following = memory;
            std::size_t second = 0;
            Subject first{deep->index, scenario.r32(scenario.person(deep->index)), scenario.person(deep->index), 0, 0, 0, 0};
            if (follower(first, following, second))
                cases.push_back(window(scenario, subjects[second].index, "daily s4 tail late statistics, favoured numbers follower " + std::to_string(second) + " #" + std::to_string(n), std::move(following), answers));
        }
    }
    if (deep) {
        struct Anchor { std::uint32_t call; unsigned draws; std::uint32_t state; const char* what; bool favoured; };
        // The calls before the late arm's draws: the injury check (the second draws; a state byte of 0x7f takes the second test), the competition check
        // (the rating draw) and the statistics queries (the four draws at the end).
        const Anchor anchors[] = {{0x10303560, 8, 0xffffffffu, "late statistics", false}, {0x10303560, 8, 0xffffffffu, "late statistics, favoured numbers", true},
                                  {0x10187680, 3, 0xffffffffu, "late second draws", false}, {0x10187680, 3, 0x7f, "late second draws, state 7f", false},
                                  {0x102aed80, 2, 0xffffffffu, "late rating draw", false}};
        for (const auto& anchor : anchors) for (unsigned n = 0; n < anchor.draws; ++n) {
            auto memory = deep->memory;
            if (anchor.state != 0xffffffffu) memory.push_back(w8(scenario.person(deep->index) + 0x5e, anchor.state));
            if (anchor.favoured) favour(memory);
            auto answers = deep->answers;
            if (anchor.favoured) answers.push_back({0x10303560, 0});  // the queries leave f1 (the poked single): every number is that value
            auto item = window(scenario, after(deep->index), std::string("daily s4 deep ") + anchor.what + " draw " + std::to_string(n), memory, std::move(answers));
            item.pokes = {{anchor.call, cursor_back(scenario, n)}};
            cases.push_back(std::move(item));
        }
    }
    {
        // The young arm's statistics block with the numbers that pass: its two draws (0x10127254, 0x101272e4).
        std::mt19937 favour_random(0xfa17);
        for (unsigned v = 0; v < 8; ++v) {
            const auto arm_index = 5 + v % 2;
            const auto& arm = arms[arm_index];
            const auto& subject = subjects[(v * 17 + favour_random() % 5) % subjects.size()];
            auto memory = pokes(scenario, subject, arm, favour_random);
            append(memory, skipping(scenario, 0, subject.index));
            append(memory, samples(scenario, 700 + v, std::uint32_t(favour_random()) & 0xffff));
            const auto answers = answers_of(arm_index, arm, 5 * v, memory, favour_random);
            favour(memory);
            for (unsigned n = 0; n < 3; ++n) {
                auto item = window(scenario, after(subject.index), std::string("daily s4 favoured young statistics v") + std::to_string(v) + " draw " + std::to_string(n), memory, answers);
                item.pokes = {{0x103031f0, cursor_back(scenario, n)}};
                cases.push_back(std::move(item));
            }
        }
    }
    {
        // The young arm's club-standing test and the call after it, at their edges: the draws all read one constant sample c, so the test's number
        // (c % 2000 + 0x1770) and the call's (0x10219e40's answer against c % 20 + 0x82) are known; the callees on the way are answered. Each case carries a
        // poke that changes nothing, so that the call trace compares it.
        std::mt19937 edge_random(0xed9e);
        const auto noop = [&] {
            const auto at = scenario.person(0) + 0x6f;
            return Case::Poke{0x10082f20, {w8(at, scenario.u8(at))}};
        };
        const auto& arm = arms[5];
        unsigned v = 0;
        for (const std::uint32_t c : {4001u, 0x2345u, 0x1fffu, 0x3a9u}) {
            const std::int32_t sum = std::int32_t(c % 2000) + 0x1770, t = std::int32_t(c % 20);
            for (const int delta : {-1, 0, 1}) for (const int margin : {0x81, 0x82, 0x83, 0x120}) {
                const auto& subject = subjects[(v * 7 + edge_random() % 5) % subjects.size()];
                auto memory = pokes(scenario, subject, arm, edge_random);
                append(memory, skipping(scenario, 0, subject.index));
                append(memory, constant_samples(scenario, c, 0));
                favour(memory);
                memory.push_back(w16(subject.club + 0x1ec, std::uint32_t(sum + delta)));
                memory.push_back(w8(subject.person + 0x5e, 0));
                memory.push_back(w8(subject.contract + 0x44, 0x7f));
                const std::uint32_t answer = margin == 0x120 ? 0x120 : std::uint32_t(t + margin);
                const std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{file_answer, {0x10305700, 3}, {0x10303560, 0}, {0x10303090, 3}, {0x103031f0, 0},
                                                                                     {0x100d9440, 1}, {0x10187680, 0}, {0x10219e40, answer}};
                auto item = window(scenario, after(subject.index), std::string("daily s4 young edge c") + std::to_string(c) + " standing " + std::to_string(delta) + " answer " + std::to_string(margin) + " v" + std::to_string(v++),
                                   std::move(memory), answers);
                item.pokes = {noop()};
                cases.push_back(std::move(item));
            }
        }
    }
    if (deep) {
        // The late arm's injury check answered with each value (0x10187680 == 2 ends the day there), and the rating compare answered both ways.
        for (const std::uint32_t injured : {0u, 1u, 2u, 3u}) for (const std::uint32_t known : {0u, 1u}) {
            auto answers = deep->answers;
            answers.push_back({0x10187680, injured});
            answers.push_back({0x102aed80, known});
            auto item = window(scenario, after(deep->index), "daily s4 deep answers injury " + std::to_string(injured) + " known " + std::to_string(known), deep->memory, std::move(answers));
            item.pokes = {{0x10187680, {}}};
            cases.push_back(std::move(item));
        }
    }
    {
        // The hungry block's older-person branch (0x10125780, 0x101258dc), after the opening draws: an age of 0x20 and a mood byte that passes its test; the
        // refill falls at each of the first draws after the injury check.
        std::mt19937 hungry_random(0x4a96);
        const auto& arm = arms[0];
        for (unsigned v = 0; v < 8; ++v) {
            const auto& subject = subjects[(v * 3 + hungry_random() % 5) % subjects.size()];
            auto memory = pokes(scenario, subject, arm, hungry_random);
            append(memory, skipping(scenario, 0, subject.index));
            append(memory, samples(scenario, 900 + v, std::uint32_t(hungry_random()) & 0xffff));
            const auto answers = answers_of(0, arm, v, memory, hungry_random);
            memory.push_back(w8(subject.person + 0x5d, 0x20));
            memory.push_back(w8(subject.contract + 0x46, 5));
            memory.push_back(w32(subject.contract + 0x50, 0x0e380010u));
            for (unsigned n = 0; n < 12; ++n) {
                auto item = window(scenario, after(subject.index), std::string("daily s4 hungry older v") + std::to_string(v) + " draw " + std::to_string(n), memory, answers);
                item.pokes = {{0x1018c340, cursor_back(scenario, n)}};
                cases.push_back(std::move(item));
            }
        }
    }
    {
        // The young arm's statistics block at the edges of its first comparison (f26 against the ratio's bound) and with the ratio's two doubles in
        // both orders: the standing answered 3 makes f26 = single(3 / constant 19); the bound is constant 27 + the ratio (0 when the first double is 0).
        std::mt19937 stats_random(0x57a7);
        const auto double_at = [&](std::uint32_t at) { return std::bit_cast<double>(std::uint64_t(scenario.r32(at)) << 32 | scenario.r32(at + 4)); };
        const double f26 = double(float(3.0 / double_at(scenario.toc(-0x54f4) + 8 * 19)));
        const auto noop = [&] {
            const auto at = scenario.person(0) + 0x6f;
            return Case::Poke{0x10082f20, {w8(at, scenario.u8(at))}};
        };
        struct Edge { const char* name; double first, second, lead; };
        const Edge edges[] = {{"equal", 0.0, 2.0, f26}, {"equal, bigger", 0.0, 2.0, std::nextafter(f26, 1e30)}, {"equal, smaller", 0.0, 2.0, std::nextafter(f26, -1e30)},
                              {"ratio small", 3.0, 8.0, f26 - 1.0}, {"ratio large", 8.0, 3.0, f26 - 1.0}, {"ratio small, far", 3.0, 8.0, f26 - 2.0}, {"ratio large, far", 8.0, 3.0, f26 - 3.0}};
        const auto& arm = arms[5];
        unsigned v = 0;
        for (const auto& edge : edges) for (const std::uint32_t c : {4001u, 0x2345u}) {
            const auto& subject = subjects[(v * 7 + stats_random() % 5) % subjects.size()];
            auto memory = pokes(scenario, subject, arm, stats_random);
            append(memory, skipping(scenario, 0, subject.index));
            append(memory, constant_samples(scenario, c, 0));
            favour(memory);
            const std::int32_t sum = std::int32_t(c % 2000) + 0x1770, t = std::int32_t(c % 20);
            memory.push_back(w16(subject.club + 0x1ec, std::uint32_t(sum - 1)));
            memory.push_back(w8(subject.person + 0x5e, 0));
            memory.push_back(w8(subject.contract + 0x44, 0x7f));
            const auto constants = scenario.toc(-0x54f4), stat = scenario.global(-0x7b3c);
            put_double(memory, stat + 0x10, edge.first);
            put_double(memory, stat + 0x18, edge.second);
            put_double(memory, constants + 8 * 27, edge.lead);
            const std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{file_answer, {0x10305700, 3}, {0x10303560, 0}, {0x10303090, 3}, {0x103031f0, 0},
                                                                                 {0x100d9440, 1}, {0x10187680, 0}, {0x10219e40, std::uint32_t(t + 0x83)}};
            auto item = window(scenario, after(subject.index), std::string("daily s4 young stats ") + edge.name + " c" + std::to_string(c) + " v" + std::to_string(v++), std::move(memory), answers);
            item.pokes = {noop()};
            cases.push_back(std::move(item));
        }
    }
    if (deep) {
        // The competition's date window against other game years (the dates it compares are the game date plus 10 and plus 100 days): the stack copy's
        // years then fall each side of the competition's.
        for (const std::uint32_t delta : {1u, 0xffffu, 2u, 0xfffeu, 5u, 0xfffbu, 10u, 0xfff6u}) {
            auto memory = deep->memory;
            memory.push_back(w16(scenario.toc(-0x7b80) + 2, scenario.u16(scenario.toc(-0x7b80) + 2) + delta));
            auto item = window(scenario, after(deep->index), "daily s4 deep year " + std::to_string(delta), std::move(memory), deep->answers);
            item.pokes = {{0x10453190, {}}};
            cases.push_back(std::move(item));
        }
    }
    {
        // The sites a random pool rarely reaches: the key job block's report call (every draw 0, so each draw's test passes and the last result is 0), the
        // opening report call with the key bit (a draw of 0 is the one in twenty), and the injury check's second call (the first answered with a record
        // whose halfword +0x34, the injury's length, is each side of 0x1e).
        std::mt19937 rare_random(0x9a4e);
        const auto noop = [&] {
            const auto at = scenario.person(0) + 0x6f;
            return Case::Poke{0x10082f20, {w8(at, scenario.u8(at))}};
        };
        for (unsigned v = 0; v < 16; ++v) {
            const unsigned arm_index = v % 2 == 0 ? 3 : 0;
            const auto& arm = arms[arm_index];
            const auto& subject = subjects[(v * 9 + rare_random() % 5) % subjects.size()];
            auto memory = pokes(scenario, subject, arm, rare_random);
            append(memory, skipping(scenario, 0, subject.index));
            append(memory, constant_samples(scenario, 0, 0));
            auto answers = answers_of(arm_index, arm, v, memory, rare_random);
            memory.push_back(w8(subject.row + 0xc, scenario.u8(subject.row + 0xc) & 0xf));
            if (arm_index == 0) {
                memory.push_back(w8(subject.contract + 0x5c, 1));
            } else {
                memory.push_back(w8(subject.contract + 0x5c, 0));
                answers.push_back({0x100d3150, 0});
            }
            auto item = window(scenario, subject.index, std::string("daily s4 rare draws zero ") + arm.name + " v" + std::to_string(v), std::move(memory), std::move(answers));
            item.pokes = {noop()};
            cases.push_back(std::move(item));
        }
        for (const std::uint32_t length : {0u, 0x1eu, 0x1fu, 0x7fffu, 0x8000u, 0xffffu}) {
            const auto& subject = subjects[rare_random() % subjects.size()];
            std::vector<Write> memory = skipping(scenario, 0, subject.index);
            append(memory, samples(scenario, 1100 + length, 0));
            memory.push_back(w16(subject.contract + 0x34, length));
            auto item = window(scenario, subject.index, "daily s4 rare injured " + std::to_string(length), std::move(memory), {file_answer, archive_answer, {0x1018c340, subject.contract}});
            item.pokes = {noop()};
            cases.push_back(std::move(item));
        }
    }
}
