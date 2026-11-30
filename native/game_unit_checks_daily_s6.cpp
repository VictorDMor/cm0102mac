// Cases of 0x1011c330's section `s6` (game_unit_daily_s6.cpp): windows that visit one person (the people before are skipped) with the
// person's, the player's, the club's and the contract's bytes, the answers of the callees and the pooled generator's samples chosen to reach
// the section's outcomes. The contract is a scratch record (0x10082f90's answer); the standing (0x1037e3e0), the offer record (0x1036d240) and
// the lists (0x100db060) are scratch answers; the callees the other sections share (the club queries) are answered with one value for the whole
// call. Most windows are drawn from a fixed generator over the edges of every comparison the section makes; the directed ones put a person
// through each leaf and each demand of the tail. Run them with CM_GAME_UNIT_BLOCK="daily s6" while writing, then with every block.
// Groups: the verdict enumeration, random and family windows (each thinned to a fixed share of its recipes, which are all drawn so that what a window holds
// does not depend on the share), the tail's directed windows, the sale (draws placed where the sections before stop drawing), the refill windows (one recipe and
// one draw per refill site), the edges of the verdicts, the unhappy checks and the tantrum checks (a fixed person whose draws are placed from its 10th), and the
// people without a contract or a club. Every callee also gets a marker poke, so a call the rewrite skips or adds shows (the trace sees only the sites both
// sides call; the answers write nothing). The trace cannot tell the sites of one callee apart, nor see r13, r15, r16, r26, r31 or f24 (dead at the exits).
#include "game_unit_checks_daily.hpp"
#include <cstdlib>
#include <map>
#include <random>
#include <tuple>

using namespace cm::aot::game_unit_checks;
using namespace cm::aot::game_unit_checks::daily_cases;

namespace {
constexpr std::uint32_t scratch_contract = scratch_base + 0x50000, scratch_offer = scratch_base + 0x51000, scratch_others = scratch_base + 0x52000;
constexpr std::uint32_t frame_size = 0x340;
constexpr std::uint32_t scratch_marks = scratch_base + 0x55000;
// The routines the section calls (the pooled generator's refill and the power are served by the checker itself).
constexpr std::uint32_t callees[] = {0x1037f7d0, 0x1037fa80, 0x10082f20, 0x10718130, 0x10080d30, 0x100d3150, 0x103f43b0, 0x103e6470, 0x1014c2e0, 0x1037fa50, 0x10717890, 0x1018c340,
                                     0x1007f720, 0x10090310, 0x100d9b80, 0x100da320, 0x100cab10, 0x100da0b0, 0x100db060, 0x1036d240, 0x1037e3e0, 0x1007c140, 0x10083110, 0x103eaea0,
                                     0x103eb020, 0x100da050, 0x100d9520, 0x100d9580, 0x100d9f10, 0x100d9fb0, 0x106a40a0, 0x1037f8a0, 0x10658480, 0x10649fb0, 0x1037fa70};
// The frame's locals the section reads or fills: the lists 0x100db060 answers (sp+0x17c and sp+0xb4 with their counts at sp+0x39 and sp+0x38), the club byte
// and the club-moved byte.
constexpr std::uint32_t list_a_at = 0x17c, count_a_at = 0x39, list_b_at = 0xb4, count_b_at = 0x38, club_byte_at = 0x3a;

struct Recipe {
    unsigned index = 0;                  // the person
    // The person's bytes (signed) and the player's record.
    std::int32_t drive = 10, ambition = 8, temperament = 12, loyalty = 8, professionalism = 8, bearing = 5, age = 24;
    std::uint32_t job = 0, reputation = 0x1500, current = 0x1100, kind = 0;
    bool same_nation = false, others = false, has_player_club = true;
    std::uint32_t nation_a_byte = 1, nation_b_byte = 2;
    std::int32_t club_strength = 20, mark_byte = 0;
    bool mark_word = false, banner = false, no_contract = false, no_club = false;
    // The contract (a scratch record) and the day counts the dates are made from.
    std::int32_t condition = 20;   // player +0x45: s5's last test sends a person to the section's head when it is 13 or more (with mood 0)
    bool late = false;            // the person's and the player's bytes the verdict code reads are set when the standing is asked (the sections before see neutral ones)
    bool link = false;             // person +0x20 (with the job byte +0x60 = 0xb it sends the person elsewhere)
    std::int32_t person_days_ago = 0, joined_ago = 400, expires_in = 100, date_now_before = 1, date_now_days = 0;  // date_now_days: when set the shared date is that many days ahead
    std::uint32_t kind_byte = 4, demands = 0, flags = 0, status = 0;
    std::vector<std::uint32_t> a10082f20;  // after the loop's own lookup: 1 the scratch contract, 0 none
    std::uint32_t day_modulus = 0, day_target = 0;  // when set the game date's day makes (id + day) % modulus == target (modulus 7: id + day % 7 == 0)
    std::int32_t rating = 50, byte_46 = 3, mood = 0;
    std::int32_t standing = 1;
    bool has_offer = true, offer_mine = false;
    std::uint32_t offer_count = 1;
    // The answers of the callees (one value for the whole call unless a list).
    std::uint32_t a100d3150 = 0, a1014c2e0 = 0, a103e6470 = 0, a103f43b0 = 0, a100da0b0 = 0, a100da050 = 0, a100d9520 = 0, a10658480 = 0, a1007c140 = 0, a100da320 = 0, a1037fa70 = 1,
                  a10083110 = 0, a103eaea0 = 0, a103eb020 = 0, a100cab10 = 0, a100d9580 = 0, a100d9f10 = 0, a100d9fb0 = 0, a1007f720 = 0;
    std::vector<std::uint32_t> a10080d30;
    std::uint32_t club_byte = 0, club_moved = 0, day_offset = 0;
    std::vector<std::uint32_t> list_a, list_b;
    std::uint32_t id_plus_day = 0;       // 0: leave the game date as it is
    std::vector<std::uint32_t> samples;  // the sums the first draws give (salt 0)
    int refill_at = -1;                  // the draw (0-based) that refills the pool, or -1
    std::uint32_t fill_seed = 1;
};
}

GAME_UNIT_CASES("daily s6") {
    const auto seen = visited(scenario);
    if (seen.size() < 700) return;
    const auto cells = pool(scenario);
    const auto date = scenario.toc(-0x7b80);
    const auto date_now = scenario.toc(-0x7a9c);
    const auto day_cell = scenario.toc(-0x7450), marks_cell = scenario.toc(-0x7984);
    const auto people_table = scenario.global(-0x7be0);
    std::vector<unsigned> players;
    for (const auto index : seen) {
        if (index >= 652) break;
        const auto person = scenario.person(index);
        if (scenario.r32(person + person_at::player) != 0 && scenario.r32(person + person_at::club) != 0 && scenario.r32(person + person_at::job) != 0) players.push_back(index);
    }
    if (players.size() < 8) return;
    const auto year = scenario.u16(date + 2);
    const auto base_day = std::int32_t(std::int16_t(scenario.u16(date)));

    // One window from a recipe.
    const auto build = [&](const Recipe& r, const std::string& label) {
        const auto person = scenario.person(r.index);
        const auto id_value = std::int32_t(scenario.r32(person + person_at::id));
        auto day = base_day;
        if (r.day_modulus == 7) day = id_value >= 0 && id_value <= 6 ? -id_value : 0;
        else if (r.day_modulus != 0) day = std::int32_t(((std::int32_t(r.day_target) - id_value) % std::int32_t(r.day_modulus) + std::int32_t(r.day_modulus)) % std::int32_t(r.day_modulus));
        const auto player = scenario.r32(person + person_at::player);
        const auto club = scenario.r32(person + person_at::club);
        auto memory = skipping(scenario, 0, r.index);
        std::vector<Case::Poke> pokes;
        const auto put = [&](Write w) { memory.push_back(w); };
        const auto put_date = [&](std::uint32_t at, std::int32_t days_from_now) {  // a date `days_from_now` after the game date (365-day years)
            auto total = day + days_from_now, years = std::int32_t(year);
            while (total < 0) { total += 365; --years; }
            while (total >= 365) { total -= 365; ++years; }
            put(w16(at, std::uint32_t(total)));
            put(w16(at + 2, std::uint32_t(years)));
        };
        const auto club_index = (club - scenario.global(-0x7be8)) / 0x248;
        put(w32(scratch_contract + 4, club_index));
        put_date(scratch_contract + 0x28, -r.joined_ago);
        put(w32(scratch_contract + 0x2c, 0));
        put(w32(scratch_contract + 0x48, r.status));
        if (day != base_day) put(w16(date, std::uint32_t(day)));
        put_date(scratch_contract + 0x30, r.expires_in);
        put(w8(scratch_contract + 0x38, r.kind_byte));
        put(w8(scratch_contract + 0x44, r.late ? 50 : r.rating));
        put(w8(scratch_contract + 0x46, r.late ? 3 : r.byte_46));
        put(w8(scratch_contract + 0x4c, r.late ? 0 : r.mood));
        put(w32(scratch_contract + 0x50, r.late ? 0 : r.demands));
        put(w8(scratch_contract + 0x60, r.flags));
        put(w32(scratch_offer + 0x10, r.offer_mine ? scenario.r32(person + person_at::id) : 0x7fff0001u));
        put(w8(scratch_offer + 0x28, r.offer_count << 3));
        put_date(date_now, r.date_now_days != 0 ? r.date_now_days : r.date_now_before ? -60 : 60);
        const auto person_bytes = [&](const Recipe& v) {
            std::vector<Write> writes{w8(person + 0x65, std::uint32_t(v.drive)), w8(person + 0x67, std::uint32_t(v.ambition)), w8(person + 0x63, std::uint32_t(v.temperament)),
                                      w8(person + 0x68, std::uint32_t(v.loyalty)), w8(person + 0x69, std::uint32_t(v.professionalism)), w8(person + 0x66, std::uint32_t(v.bearing)),
                                      w8(person + 0x5d, std::uint32_t(v.age)), w16(player + 0xa, v.reputation), w16(player + 0xc, v.current), w8(player + 0xf, v.kind)};
            return writes;
        };
        Recipe neutral;
        neutral.drive = 10; neutral.ambition = 8; neutral.temperament = 12; neutral.loyalty = 8; neutral.professionalism = 8; neutral.bearing = 5; neutral.age = 26;
        neutral.reputation = 0x1500; neutral.current = 0x1100; neutral.kind = 0x14;
        for (const auto& w : person_bytes(r.late ? neutral : r)) put(w);
        put(w8(person + 0x62, r.job));
        if (r.person_days_ago != 0) put_date(person + 0x4c, -r.person_days_ago);
        put(w8(player + 0x45, std::uint32_t(r.condition)));
        put(w32(person + 0x20, r.link ? 1 : 0));
        put(w16(club + 0x1ec, std::uint32_t(r.club_strength)));
        // The person's nation record is the club's (same) or another real one; the byte +0x117 of each is the recipe's.
        const auto club_nation = scenario.r32(club + 0x2c);
        std::uint32_t other_nation = club_nation;
        for (const auto other : players) if (scenario.r32(scenario.person(other) + 0xc) != club_nation) { other_nation = scenario.r32(scenario.person(other) + 0xc); break; }
        const auto person_nation = r.same_nation ? club_nation : other_nation;
        put(w32(person + 0xc, person_nation));
        if (r.no_club) put(w32(person + person_at::club, 0));
        put(w8(club_nation + 0x117, r.nation_b_byte));
        if (person_nation != club_nation) put(w8(person_nation + 0x117, r.nation_a_byte));
        put(w32(club + 0x14, r.banner ? 0 : 0xffffffffu));
        put(w32(day_cell, r.day_offset));
        const auto marks = scenario.r32(marks_cell) + scenario.r32(club) * 8;
        put(w32(marks, r.mark_word ? 0 : 0xffffffffu));
        put(w8(marks + 4, std::uint32_t(r.mark_byte)));
        // The people the person has: three ids of the club's other people (or none).
        std::uint32_t mates[3] = {0, 0, 0};
        for (unsigned n = 0, found = 0; n < scenario.people() && found < 3; ++n) {
            const auto other = scenario.person(n);
            if (n != r.index && scenario.r32(other + person_at::club) == club) mates[found++] = scenario.r32(other + person_at::id);
        }
        for (unsigned n = 0; n < 3; ++n) put(w32(scratch_others + 0x28 + 4 * n, r.others ? mates[n] : 0));
        if (r.others) put(w32(person + 0x18, scratch_others));
        // The loop's club-moved byte is whether the club found is not the person's own (+0x24): another row makes it 1.
        if (r.club_moved) put(w32(person + 0x24, club + 0x248));
        // The callees that fill the frame answer 0 and write what they would have: the club byte, and the two lists with their counts.
        const auto frame = scenario.sp() - frame_size;
        std::vector<Write> lists{w8(frame + count_a_at, std::uint32_t(r.list_a.size())), w8(frame + count_b_at, std::uint32_t(r.list_b.size()))};
        for (unsigned n = 0; n < 8; ++n) {
            lists.push_back(w32(frame + list_a_at + 4 * n, n < r.list_a.size() ? r.list_a[n] : 0));
            lists.push_back(w32(frame + list_b_at + 4 * n, n < r.list_b.size() ? r.list_b[n] : 0));
        }
        // The standing (s6's own callee) is asked right before the verdict code: the sections before have moved the mood and the demands, so they are set again then.
        {
            std::vector<Write> at_standing{w8(scratch_contract + 0x4c, std::uint32_t(r.mood)), w32(scratch_contract + 0x50, r.demands), w8(scratch_contract + 0x44, std::uint32_t(r.rating)),
                                           w8(scratch_contract + 0x46, std::uint32_t(r.byte_46))};
            if (r.late) append(at_standing, person_bytes(r));
            pokes.push_back({0x1037e3e0, at_standing});
        }
        pokes.push_back({0x100db060, lists});
        // A marker written at every call of each callee: a call the rewrite skips or adds shows (the answers write nothing, so without it the trace alone cannot see it).
        for (unsigned n = 0; n < std::size(callees); ++n) pokes.push_back({callees[n], {w8(scratch_marks + n, 1)}});
        pokes.push_back({0x100ce320, {w8(frame + club_byte_at, r.club_byte)}});
        // The pool: the first samples are the recipe's, the cursor placed so that draw `refill_at` refills.
        const auto first = r.refill_at < 0 ? cells.start - 2 : cells.end - 2 * std::uint32_t(r.refill_at);
        put(w32(cells.cursor_cell, first));
        put(w32(cells.salt_cell, 0));
        std::mt19937 fill(r.fill_seed);
        for (std::uint32_t n = 0; n < 160; ++n) {
            const auto sum = n < r.samples.size() ? r.samples[n] : std::uint32_t(fill());
            const std::uint32_t at = r.refill_at < 0 ? cells.start + 2 * n
                                     : (n < std::uint32_t(r.refill_at) ? first + 2 * (n + 1) : cells.start + 2 * (n - r.refill_at));
            put(w16(at, sum));
        }
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{file_answer, archive_answer, {0x100ce320, 0}};
        const auto one = [&](std::uint32_t entry, std::uint32_t value) { answers.emplace_back(entry, value); };
        one(0x10082f90, r.no_contract ? 0 : scratch_contract);
        one(0x10082f20, scratch_contract);
        for (const auto value : r.a10082f20) one(0x10082f20, value ? scratch_contract : 0);
        one(0x1037e3e0, std::uint32_t(r.standing));
        one(0x1036d240, r.has_offer ? scratch_offer : 0);
        one(0x100d3150, r.a100d3150); one(0x1014c2e0, r.a1014c2e0); one(0x103e6470, r.a103e6470); one(0x103f43b0, r.a103f43b0); one(0x100da0b0, r.a100da0b0);
        one(0x100da050, r.a100da050); one(0x100d9520, r.a100d9520); one(0x10658480, r.a10658480); one(0x1007c140, r.a1007c140);
        one(0x10083110, r.a10083110); one(0x103eaea0, r.a103eaea0); one(0x103eb020, r.a103eb020); one(0x100cab10, r.a100cab10); one(0x100d9580, r.a100d9580);
        one(0x100d9f10, r.a100d9f10); one(0x100d9fb0, r.a100d9fb0); one(0x1007f720, r.a1007f720);
        one(0x100db060, 0); one(0x10090310, 0); one(0x106a40a0, 0);
        for (const auto value : r.a10080d30) one(0x10080d30, value);
       
        auto item = window(scenario, r.index, label, memory, answers);
        item.pokes = pokes;
        return item;
    };
    (void)people_table;

    std::mt19937 rng(0x56a6);
    const auto pick = [&](auto... values) {
        const std::int32_t list[] = {std::int32_t(values)...};
        return list[rng() % sizeof...(values)];
    };
    const auto small_bytes = [&]() { return rng() % 3 ? pick(-128, -100, -10, -5, -1, 0, 1, 2, 5, 6, 9, 10, 11, 15, 16, 20, 100, 127) : std::int32_t(rng() % 256) - 128; };
    const auto sample_value = [&]() {
        switch (rng() % 8) {
            case 0: case 1: return std::uint32_t(0);
            case 2: return std::uint32_t(rng() % 5);
            case 3: return std::uint32_t(rng() % 20) * 350;
            case 4: return std::uint32_t(1 + rng() % 100);
            case 5: return std::uint32_t(rng() % 3000);
            default: return std::uint32_t(rng() % 0x20000);
        }
    };
    const auto byte_answer = [&]() { return std::uint32_t(pick(0, 0, 1, 2, -1, 5, 127, -128)) & 0xff; };
    const auto fill_samples = [&](Recipe& r) {
        // Whole pools of one value make every `draw % n` the same remainder (0: every test of the form `== 0` passes); the rest are drawn.
        const auto kind = rng() % 10;
        for (unsigned n = 0; n < 160; ++n) r.samples.push_back(kind < 3 ? 0 : kind < 4 ? 1 : kind < 5 ? 700 * (1 + rng() % 3) : sample_value());
        r.refill_at = rng() % 4 == 0 ? int(rng() % 160) : -1;
        r.fill_seed = rng();
    };
    // A person who passes the section's gates: the dates before today, no first demand, the club queries answered no.
    const auto open_recipe = [&](std::int32_t standing) {
        Recipe r;
        r.index = players[rng() % players.size()];
        r.standing = standing;
        r.drive = 10; r.ambition = 8; r.temperament = 12; r.loyalty = 8; r.professionalism = 8; r.bearing = 5; r.age = 26;
        r.date_now_before = 1; r.joined_ago = 800; r.expires_in = 100; r.person_days_ago = 900;
        r.job = 1; r.reputation = 0x1500; r.current = 0x1100; r.kind = 0x14; r.club_strength = 0;
        r.demands = 0; r.mood = 0; r.rating = 50; r.byte_46 = 3;
        r.has_offer = true; r.offer_count = 1; r.a1007c140 = 3;
        return r;
    };
    // A recipe whose fields are drawn from the edges of every comparison, or (a family) the open recipe with some of them redrawn.
    const auto random_recipe = [&](int family) {
        Recipe r = family < 0 ? Recipe{} : open_recipe(family == 0 ? 1 : family == 1 ? 3 : family == 2 ? 2 : 1);
        const auto some = [&]() { return family < 0 || rng() % 3 == 0; };
        if (family < 0) r.index = players[rng() % players.size()];
        if (some()) r.drive = small_bytes();
        if (some()) r.ambition = small_bytes();
        if (some()) r.temperament = small_bytes();
        if (some()) r.loyalty = small_bytes();
        if (some()) r.professionalism = small_bytes();
        if (some()) r.bearing = small_bytes();
        if (some()) r.age = pick(10, 20, 21, 24, 25, 26, 31, 32, 33, 34, 35, 36);
        if (some()) r.job = pick(1, 5, 11, 12);
        if (some()) r.reputation = pick(0x1482, 0x1483, 0x109a, 0x109b, 0x1500, 0x2000, 0x7fff, 0xffff, 0x100);
        if (some()) r.current = pick(0x1964, 0x1965, 0x109a, 0x109b, 0x1100, 0x2000, 0x7fff, 0xffff, 0x100);
        if (some()) r.kind = pick(0x14, 0x14, 0, 0x20);
        if (family < 0) { r.condition = pick(0, 5, 13, 14, 20, 127, -128); r.link = rng() % 3 == 0; } else r.condition = pick(20, 20, 20, 5);
        r.same_nation = rng() % 2; r.others = rng() % 2; r.nation_a_byte = rng() % 3; r.nation_b_byte = 3 + rng() % 3;
        if (some()) r.club_strength = pick(0, 1, 5, 20, 100, 1000, 0x7fff, -1);
        r.mark_word = rng() % 2; r.mark_byte = pick(-1, 0, 1, 5, 100); r.banner = rng() % 2;
        if (some()) r.joined_ago = pick(0, 100, 249, 250, 251, 260, 300, 400, 800, 1500);
        if (some()) r.expires_in = pick(-100, 0, 100, 180, 181, 250, 400, 560, 561, 700, 900);
        if (family < 0 || rng() % 5 == 0) r.date_now_before = rng() % 3 != 0;
        if (some()) r.person_days_ago = pick(0, 300, 700, 701, 900, 3000);
        if (some()) r.kind_byte = pick(4, 4, 0, 8, 20, 21, 0xfc);
        if (some()) {
            r.demands = rng() % 4 == 0 ? 0 : (rng() % 3 ? std::uint32_t(rng()) & std::uint32_t(rng()) : std::uint32_t(rng()));
            if (rng() % 2) r.demands |= pick(1, 2, 0x10, 4, 0x100, 0x20000, 0x800, 0x40, 8);
            if (rng() % 3 == 0) r.demands = pick(2, 0, 0x10, 0x20000, 1, 0x100, 4, 0x800);
        }
        if (some()) r.flags = pick(0, 7, 0x17, 5);
        if (some()) r.rating = pick(0x4b, 0x4c, 0x50, 0, 100, -100, 20, 30);
        if (some()) r.byte_46 = pick(0, 1, 2, 3, 4, 5, -3, 100);
        if (some()) r.mood = pick(-100, -51, -50, -26, -25, -24, 0, 49, 50, 51, 95, 100, 127, -128, 10, -10);
        if (family < 0) r.standing = pick(0, 1, 1, 1, 2, 3, 3, 3, 4, -1);
        if (some()) r.has_offer = rng() % 6 != 0;
        r.offer_mine = rng() % 2; if (some()) r.offer_count = pick(0, 1, 1, 2, 3, 4, 5, 6, 7, 8, 15);
        r.a100d3150 = rng() % 4 == 0; r.a1014c2e0 = rng() % 4 == 0; r.a103e6470 = rng() % 5 == 0; r.a103f43b0 = rng() % 5 == 0;
        r.a100da0b0 = rng() % 2; r.a100da050 = rng() % 2; r.a100d9520 = rng() % 2; r.a10658480 = rng() % 2; r.a1007c140 = pick(0, 1, 7, 7, 3);
        r.a10083110 = rng() % 6 == 0; r.a103eaea0 = rng() % 6 == 0; r.a103eb020 = rng() % 6 == 0; r.a100cab10 = rng() % 2; r.a100d9580 = rng() % 2;
        r.a100d9f10 = byte_answer(); r.a100d9fb0 = byte_answer(); r.a1007f720 = rng() % 4 == 0;
        for (unsigned n = 0; n < 6; ++n) r.a10080d30.push_back(rng() % 2);
        r.club_byte = rng() % 6 == 0; r.club_moved = rng() % 6 == 0; r.day_offset = rng() % 100;
        for (unsigned n = 0, size = rng() % 4; n < size; ++n) r.list_a.push_back(rng() % 4 == 0 ? 0 : scenario.r32(scenario.person(players[rng() % players.size()]) + person_at::id));
        for (unsigned n = 0, size = rng() % 4; n < size; ++n) r.list_b.push_back(rng() % 4 == 0 ? 0 : scenario.r32(scenario.person(players[rng() % players.size()]) + person_at::id));
        if (rng() % 3 == 0) {  // a list holding the person's own id: the club matches
            auto& list = rng() % 2 ? r.list_a : r.list_b;
            list.insert(list.begin() + rng() % (list.size() + 1), scenario.r32(scenario.person(r.index) + person_at::id));
        }
        fill_samples(r);
        return r;
    };
    // The directed families: the open recipe with the fields that family decides redrawn, over pools of zeros (every `draw % n == 0` passes), ones, multiples
    // of 350 and random sums. Family 0 the standing 1, 1 the standing 3, 2 the standing 2, 3 the grievance and the unhappy checks (the first date test fails),
    // 4 the tail's demands.
    const auto family_recipe = [&](int family) {
        Recipe r = open_recipe(family == 0 ? 1 : family == 1 ? 3 : family == 2 ? 2 : 1);
        const auto some = [&](unsigned in) { return rng() % in == 0; };
        r.same_nation = rng() % 2; r.others = rng() % 2; r.nation_a_byte = rng() % 3; r.nation_b_byte = 3 + rng() % 3;
        r.mark_word = rng() % 2; r.mark_byte = pick(-1, 0, 1, 5, 100); r.banner = rng() % 2; r.day_offset = rng() % 100;
        r.late = family <= 2;
        if (family <= 2) {
            if (some(2)) r.has_offer = rng() % 5 != 0;
            r.offer_mine = rng() % 2; r.offer_count = pick(0, 1, 1, 2, 3, 4, 5, 6, 7, 8);
            r.a1014c2e0 = rng() % 4 == 0;
            for (unsigned n = 0; n < 6; ++n) r.a10080d30.push_back(rng() % 2);
            if (some(3)) r.mood = pick(-100, -26, -25, -24, 0, 49, 50, 51, 100);
            if (some(3)) r.drive = small_bytes();
            if (some(3)) r.temperament = small_bytes();
            if (some(3)) r.ambition = small_bytes();
            if (some(3)) r.age = pick(10, 20, 21, 24, 25, 26, 33, 34, 35);
            if (some(3)) r.kind = pick(0x14, 0, 0x20);
            if (some(3)) r.rating = pick(0x4b, 0x4c, 0, 100, -100);
            if (some(3)) r.expires_in = pick(-100, 100, 180, 181, 250, 560, 561, 700, 900);
            if (some(4)) r.joined_ago = pick(0, 100, 249, 250, 251, 300, 349, 350, 351);
            if (some(4)) r.a1007c140 = pick(0, 7, 7, 3);
            if (some(4)) r.reputation = pick(0x1482, 0x1483, 0x100, 0x7fff);
            if (some(4)) r.professionalism = small_bytes();
            if (some(4)) r.loyalty = small_bytes();
            if (family == 0) r.demands = pick(0, 0, 2, 0x10);
            if (family == 2) r.demands = pick(2, 2, 2, 0x12, 0);
            if (family == 1) r.demands = pick(0, 0, 2, 4);
            if (family == 1 && some(2)) r.mood = pick(-100, -30, -26);
            if (family == 1 && some(2)) { r.temperament = 14; r.drive = 5; r.rating = 0x50; r.expires_in = 100; r.current = 0x2000; r.bearing = 5; }
            r.a100d3150 = 0; r.a103e6470 = 0; r.a103f43b0 = 0; r.a1007f720 = rng() % 4 == 0;
            r.a100da320 = 0;
        } else if (family == 3) {
            r.date_now_before = rng() % 4 == 0;
            r.kind_byte = pick(4, 4, 4, 0, 8);
            r.a10083110 = rng() % 8 == 0; r.a103eaea0 = rng() % 8 == 0; r.a103eb020 = rng() % 8 == 0; r.a103e6470 = rng() % 8 == 0;
            r.demands = pick(0, 0, 0, 2, 0x100, 0x10);
            r.expires_in = pick(-300, -100, 0, 100, 700);
            r.person_days_ago = pick(0, 400, 1000, 3000, 5000);
            r.mood = pick(-100, -60, -26, 0, 49, 50, 51, 100);
            r.age = pick(20, 26, 31, 32, 33);
            r.drive = pick(5, 10, 16, 17, 18);
            r.club_strength = pick(0, 0, 0, 1000, 0x7fff, -1);
            r.reputation = pick(0x1500, 0x1500, 0x7fff, 0x109a, 0x100); r.current = pick(0x1100, 0x2000, 0x7fff, 0x109a, 0x109b, 0x100);
            r.a100d3150 = rng() % 2; r.status = 0; for (unsigned n = 0; n < 8; ++n) r.a10082f20.push_back(rng() % 3 != 0);
            r.a100da0b0 = rng() % 2; r.a100da050 = rng() % 2; r.a100d9520 = rng() % 2; r.a100d9580 = rng() % 2; r.a100cab10 = rng() % 2;
            r.a100d9f10 = byte_answer(); r.a100d9fb0 = byte_answer();
            r.ambition = pick(0, 1, 8, -3, 20, -128, 127); r.mood = pick(-100, -60, -26, 0, 49, 51, 100);
            r.others = rng() % 2;
            for (unsigned n = 0; n < 4; ++n) if (rng() % 2) r.list_a.push_back(scenario.r32(scenario.person(players[rng() % players.size()]) + person_at::id));
        } else {
            r.date_now_before = rng() % 2; r.standing = pick(0, 4); r.status = pick(0, 1, 1, 3); r.a100d3150 = rng() % 3 == 0;
            for (unsigned n = 0; n < 12; ++n) r.a10082f20.push_back(rng() % 3 != 0);
            if (rng() % 3 == 0) { r.day_modulus = pick(7, 12, 45, 8); r.day_target = r.day_modulus == 12 ? 4 : 0; }
            r.kind_byte = pick(4, 4, 4, 0x14);
            r.demands = pick(0x10, 4, 0x14, 0x20000, 1, 0x800, 0x801, 0x20015, 0x10 | 0x800, 0);
            r.club_byte = rng() % 4 == 0; r.club_moved = rng() % 4 == 0; r.byte_46 = pick(0, 1, 2, 3, 4, 5); r.temperament = pick(5, 11, 12, 16);
            r.professionalism = pick(3, 5, 6, 9, 10, 12); r.mood = pick(-100, -26, -25, 0); r.bearing = pick(0, 5, 6); r.ambition = pick(-5, 0, 1, 3, 8);
            r.drive = pick(1, 5, 10); r.job = pick(0xb, 0xb, 1); r.a103f43b0 = rng() % 5 == 0; r.a100d3150 = rng() % 5 == 0;
            r.reputation = pick(0x109a, 0x109b, 0x1500); r.a10658480 = rng() % 2; r.same_nation = rng() % 3 == 0; r.nation_a_byte = rng() % 2; r.nation_b_byte = 2;
            for (unsigned n = 0, size = rng() % 5; n < size; ++n) r.list_a.push_back(rng() % 5 == 0 ? 0 : scenario.r32(scenario.person(players[rng() % players.size()]) + person_at::id));
            for (unsigned n = 0, size = rng() % 5; n < size; ++n) r.list_b.push_back(rng() % 5 == 0 ? 0 : scenario.r32(scenario.person(players[rng() % players.size()]) + person_at::id));
            if (rng() % 2) {
                auto& list = rng() % 2 ? r.list_a : r.list_b;
                list.insert(list.begin() + rng() % (list.size() + 1), scenario.r32(scenario.person(r.index) + person_at::id));
            }
            r.others = rng() % 2; r.day_offset = rng() % 50;
        }
        const auto kind = rng() % 10;
        for (unsigned n = 0; n < 160; ++n) r.samples.push_back(kind < 5 ? 0 : kind < 6 ? 1 : kind < 8 ? 350 * (1 + rng() % 5) : sample_value());
        r.refill_at = rng() % 5 == 0 ? int(rng() % 160) : -1;
        r.fill_seed = rng();
        return r;
    };
    // Every recipe is remembered by its label (the refill windows start from some); a group is thinned to `take` of every `stride` windows (the recipes
    // are drawn in full, so what a window holds does not depend on how many are kept).
    std::map<std::string, Recipe> all_recipes;
    unsigned stride = 1, take = 1, strided = 0;
    const auto emit = [&](const Recipe& r, const std::string& label) { all_recipes[label] = r; if (strided++ % stride < take) cases.push_back(build(r, label)); };
    const auto thin = [&](unsigned every, unsigned keep) { stride = every; take = keep; strided = 0; };
    thin(5, 1);
    // Every combination of the head's verdict knobs (zero pools: every `draw % n == 0` passes), on a person of each verdict.
    for (const std::int32_t standing : {1, 3})
        for (const std::uint32_t count : {1u, 2u, 5u})
            for (const bool mine : {false, true})
                for (const bool club_answer : {false, true})
                    for (const bool offer_answer : {false, true})
                        for (const std::int32_t age : {26, 36})
                            for (const std::int32_t expires : {100, 300})
                                for (const std::int32_t drive : {10, 1})
                                    for (const std::int32_t mood : {0, -60}) {
                                        Recipe r = open_recipe(standing);
                                        r.index = players[(count * 7 + age + drive + expires) % players.size()];
                                        r.offer_count = count; r.offer_mine = mine; r.a1014c2e0 = club_answer; r.age = age; r.expires_in = expires; r.drive = drive; r.mood = mood;
                                        r.a10080d30 = {offer_answer, offer_answer, offer_answer};
                                        if (standing == 3) { r.rating = 0x50; r.current = 0x2000; r.temperament = 12; }
                                        r.samples.assign(160, 0);
                                        r.late = true;
                                        emit(r, "daily s6 verdict " + std::to_string(standing) + " count " + std::to_string(count) + (mine ? " mine" : " other") + (club_answer ? " club" : " noclub") +
                                                                     (offer_answer ? " offer" : " nooffer") + " age " + std::to_string(age) + " expires " + std::to_string(expires) + " drive " + std::to_string(drive) +
                                                                     " mood " + std::to_string(mood));
                                    }
    constexpr unsigned random_windows = 200, family_windows = 120;
    thin(5, 2);
    for (unsigned n = 0; n < random_windows; ++n) emit(random_recipe(-1), "daily s6 random " + std::to_string(n));
    thin(25, 5);
    for (unsigned n = 0; n < 5 * family_windows; ++n) emit(family_recipe(int(n % 5)), "daily s6 family " + std::to_string(n % 5) + " #" + std::to_string(n / 5));
    // The tail's demands, directed: the sulking and quiet bits dropped by the character and the contract's byte, the loan and home demands (a day that
    // makes the id's remainder fit, a person with a small id for the loan), and the two lists (the person's own id, the club's other people, none).
    std::vector<unsigned> low_ids;
    for (const auto index : players) if (scenario.r32(scenario.person(index) + person_at::id) <= 6) low_ids.push_back(index);
    const auto tail_base = [&](unsigned k) {
        Recipe r = open_recipe(0);
        r.index = players[(k * 13) % players.size()];
        r.samples.assign(160, 0);
        r.standing = 0;
        return r;
    };
    unsigned counter = 0;
    thin(5, 1);
    for (const std::uint32_t demands : {0x10u, 0x14u, 0x4u})
        for (const std::uint32_t club_byte : {0u, 1u})
            for (const std::int32_t level : {1, 2, 3, 4})
                for (const std::int32_t temperament : {5, 11, 16})
                    for (const std::int32_t professionalism : {3, 9, 12}) {
                        stride = demands == 0x10 && club_byte == 0 ? 1 : 5;  // every edge of the character and the level once, the other demands thinned
                        Recipe r = tail_base(counter++);
                        r.demands = demands; r.club_byte = club_byte; r.byte_46 = level; r.temperament = temperament; r.professionalism = professionalism;
                        emit(r, "daily s6 tail drop " + hex(demands) + " byte " + std::to_string(club_byte) + " level " + std::to_string(level) + " t " + std::to_string(temperament) +
                                                     " p " + std::to_string(professionalism));
                    }
    thin(2, 1);
    if (!low_ids.empty())
        for (const std::int32_t ambition : {-5, 3, 8})
            for (const std::int32_t level : {0, 1})
                for (const std::uint32_t value : {0u, 1u})
                    for (const bool sample_zero : {true, false})
                        for (unsigned k = 0; k < low_ids.size() && k < 3; ++k) {
                            Recipe r = tail_base(counter++);
                            r.index = low_ids[k];
                            r.demands = 0x10; r.mood = -30; r.byte_46 = level; r.bearing = 5; r.ambition = ambition; r.a100d3150 = 0; r.a103f43b0 = 0; r.reputation = 0x1500;
                            r.day_modulus = 7; r.club_byte = 0; r.late = false;
                            if (!sample_zero) r.samples.assign(160, value);
                            emit(r, "daily s6 tail loan id " + std::to_string(k) + " ambition " + std::to_string(ambition) + " level " + std::to_string(level) + " value " +
                                                         std::to_string(value) + (sample_zero ? " zero" : " fill"));
                        }
    thin(3, 1);
    for (const bool same_nation : {false, true})
        for (const std::int32_t ambition : {3, -5, 9})
            for (const std::int32_t drive : {1, 9})
                for (const std::uint32_t answer_10658480 : {0u, 1u})
                    for (const std::uint32_t reputation : {0x109au, 0x109bu})
                        for (const bool moved : {false, true})
                            for (const std::uint32_t value : {0u, 4u}) {
                                stride = ambition == 9 && value == 4 && reputation == 0x109bu && !moved ? 1 : 3;  // the draw's edge (ambition 9 against 4 + 5) in full
                                Recipe r = tail_base(counter++);
                                r.demands = 0x20000; r.job = 0xb; r.day_modulus = 12; r.day_target = 4; r.ambition = ambition; r.drive = drive; r.a10658480 = answer_10658480;
                                r.reputation = reputation; r.club_moved = moved; r.same_nation = same_nation; r.a103f43b0 = 0; r.nation_a_byte = 1; r.nation_b_byte = 2;
                                r.samples.assign(160, value);
                                emit(r, "daily s6 tail home " + std::string(same_nation ? "same " : "other ") + std::to_string(ambition) + " " + std::to_string(drive) + " " +
                                                             std::to_string(answer_10658480) + " " + hex(reputation) + (moved ? " moved " : " stayed ") + std::to_string(value));
                            }
    thin(5, 1);
    for (const std::uint32_t demands : {0x1u, 0x800u, 0x801u})
        for (const std::uint32_t status : {0u, 1u})
            for (const std::int32_t ambition : {8, 20})
                for (const std::int32_t professionalism : {8, -10})
                    for (unsigned pattern = 0; pattern < 6; ++pattern)
                        for (const std::uint32_t value : {0u, 12345u}) {
                            Recipe r = tail_base(counter++);
                            r.demands = demands; r.status = status; r.ambition = ambition; r.professionalism = professionalism;
                            const auto self = scenario.r32(scenario.person(r.index) + person_at::id);
                            const auto other = scenario.r32(scenario.person(players[(counter * 5) % players.size()]) + person_at::id);
                            if (pattern == 0) { r.list_a = {self}; r.list_b = {self}; }
                            else if (pattern == 1) { r.list_a = {0, other, self}; r.list_b = {other, 0, self}; }
                            else if (pattern == 2) { r.list_a = {other, other}; r.list_b = {other}; }
                            else if (pattern == 3) { r.list_a = {self, other, self}; r.list_b = {0, 0}; }
                            else if (pattern == 4) { r.list_a = {other}; r.list_b = {self, other}; }
                            for (unsigned n = 0; n < 12; ++n) r.a10082f20.push_back(pattern == 2 ? n % 2 : pattern == 3 ? n >= 2 : 1);
                            r.samples.assign(160, value);
                            emit(r, "daily s6 tail lists " + hex(demands) + " " + std::to_string(status) + " " + std::to_string(ambition) + " " + std::to_string(professionalism) +
                                                         " pattern " + std::to_string(pattern) + " value " + std::to_string(value));
                        }
    thin(1, 1);
    // The verdict-1 renewal branch (a rejected contract, an offer, the offer's count 1 to 6).
    for (const std::uint32_t count : {1u, 2u, 3u, 4u, 5u, 6u, 7u})
        for (const bool mine : {false, true})
            for (const std::uint32_t answer : {0u, 1u})
                for (const std::uint32_t demands : {2u, 0u}) {
                    Recipe r = open_recipe(1);
                    r.index = players[(count * 5 + mine * 3 + answer) % players.size()];
                    r.late = true; r.mood = count % 2 ? 86 : 0; r.demands = demands; r.offer_count = count; r.offer_mine = mine; r.a10080d30 = {answer, answer, answer}; r.samples.assign(160, 0);
                    r.day_modulus = 45; r.day_target = 0; r.a1014c2e0 = 0;
                    emit(r, "daily s6 renewal count " + std::to_string(count) + (mine ? " mine " : " other ") + std::to_string(answer) + " demands " + hex(demands));
                }
    // The renewal's and the sale's draws (a draw below 14 that comes out 0, then one below 10): the sections before draw a fixed number of times for a person
    // (measured: 9 draws for the first person whose id is a multiple of 8, 16 or 17 for the second, one more for the verdict 3), so the samples 0 (the section's gate),
    // 14 and 14 or 0 are placed there in a pool of zeros. The contract's flag nibble is not 0 so that the sections before send the person to the head.
    std::vector<unsigned> by_eight;
    for (const auto index : players) if (scenario.r32(scenario.person(index) + person_at::id) % 8 == 0) by_eight.push_back(index);
    for (unsigned k = 0; k < by_eight.size() && k < 2; ++k)
        for (const std::int32_t standing : {1, 3})
            for (const std::uint32_t tenth : {14u, 0u}) {
                Recipe r = open_recipe(standing);
                r.index = by_eight[k];
                r.late = true; r.demands = 2; r.standing = standing; r.a1007f720 = 0; r.a1014c2e0 = 0; r.samples.assign(160, 0); r.flags = 5;
                if (standing == 3) { r.day_modulus = 8; r.day_target = 0; r.drive = 1; r.rating = 0x50; r.current = 0x2000; r.mood = -60; }
                const unsigned at = k == 0 ? 9 : standing == 1 ? 16 : 17;
                r.samples[at] = 0; r.samples[at + 1] = 14; r.samples[at + 2] = tenth;
                emit(r, "daily s6 sale " + std::to_string(standing) + " " + std::to_string(k) + " tenth " + std::to_string(tenth));
            }
    // Each draw site refills the pool in some window: a recipe that draws there (found with the draw log) with the pool's cursor placed so that its nth draw (0-based)
    // refills (the draws before it are the recipe's own samples; what follows the refill is the generator's).
    thin(1, 1);
    const struct { const char* label; int draw; } refills[] = {
        {"family 0 #1", 6},   {"family 0 #14", 6},  {"random 26", 10},   {"family 3 #95", 9},  {"family 3 #95", 10},  {"family 3 #95", 11}, {"random 114", 5},
        {"family 3 #100", 7}, {"family 3 #30", 11}, {"family 3 #16", 11}, {"family 3 #30", 12}, {"random 6", 14},      {"family 3 #34", 11}, {"random 117", 14},
        {"random 117", 15},   {"random 117", 16},   {"family 3 #30", 13}, {"tail loan id 0 ambition 3 level 0 value 0 zero", 11},
        {"tail home other -5 1 0 109b stayed 0", 16}, {"tail home other -5 1 0 109b stayed 0", 17}, {"tail home other -5 1 1 109b stayed 0", 15},
        {"tail home other -5 1 1 109b stayed 0", 16}, {"tail home other 3 1 0 109b stayed 0", 9}, {"family 4 #10", 8},
        {"sale 1 0 tenth 14", 10}, {"sale 1 0 tenth 14", 11}, {"sale 3 0 tenth 14", 10}, {"sale 3 0 tenth 14", 11}};
    for (const auto& item : refills) {
        const auto base = all_recipes.find(std::string("daily s6 ") + item.label);
        if (base == all_recipes.end()) throw std::runtime_error(std::string("daily s6: no recipe ") + item.label);
        Recipe r = base->second;
        if (r.refill_at >= 0) throw std::runtime_error(std::string("daily s6: the base ") + item.label + " refills itself");
        r.refill_at = item.draw;
        cases.push_back(build(r, std::string("daily s6 refill ") + item.label + " at " + std::to_string(item.draw)));
    }
    // The paths the generators do not reach: the verdict 1 for a young person on a short contract, the unhappy checks to the rival demand, the tantrum
    // checks (a person of drive 17 goes there at once).
    thin(1, 1);
    std::mt19937 deep_rng(0xd33b);
    const auto deep_base = [&](std::int32_t standing) {
        Recipe r = open_recipe(standing);
        r.index = players[deep_rng() % players.size()];
        r.late = true; r.flags = 5; r.samples.assign(160, 0);
        return r;
    };
    for (const std::int32_t expires : {100, 200})
        for (const std::int32_t drive : {10, 1}) {
            Recipe r = deep_base(1);
            r.age = 20; r.rating = 0; r.expires_in = expires; r.drive = drive; r.demands = 0; r.mood = 0;
            emit(r, "daily s6 deep young expires " + std::to_string(expires) + " drive " + std::to_string(drive));
        }
    // The unhappy checks (0x1012b344) of a person of the first rank of players, whose draws are placed from the 10th: the two draws that set the bounds (below 2000 and 1000), the
    // gate (below 50) and the joined days' draw (below 150). The days since the person's date decide with the score the rival demand (a negative drive makes the score negative).
    thin(2, 1);
    for (const std::int32_t days : {9000, 300})
        for (const std::int32_t joined : {800, 100})
            for (const std::int32_t drive : {5, -100})
                for (const bool nation : {false, true})
                    for (const bool powered : {false, true})
                        for (const std::uint32_t gate : {0u, 7u}) {
                        Recipe r = deep_base(0);
                        r.index = players[0]; r.standing = 0; r.date_now_before = false; r.late = false; r.date_now_days = 400; r.a10083110 = 1; r.person_days_ago = days; r.a100cab10 = nation; r.a100da0b0 = powered;
                        r.drive = drive; r.age = 26; r.club_strength = 0; r.mark_word = false; r.mark_byte = -1; r.banner = false; r.joined_ago = joined; r.expires_in = 100;
                        r.samples[9] = 123; r.samples[10] = 456; r.samples[11] = gate; r.samples[12] = 70;
                        emit(r, "daily s6 deep unhappy days " + std::to_string(days) + " joined " + std::to_string(joined) + " drive " + std::to_string(drive) + (nation ? " nation" : " abroad") +
                                    (powered ? " power" : " plain") + (gate ? " late" : " gate"));
                    }
    thin(1, 1);
    for (const auto& [strength, first_draw] : std::vector<std::pair<std::int32_t, std::uint32_t>>{{10752, 0}, {10750, 0}, {10000, 400}}) {  // the first bound is half the club's strength plus the draw: 5376, the player's reputation, fails the comparison
        Recipe r = deep_base(0);
        r.index = players[0]; r.standing = 0; r.late = false; r.date_now_before = false; r.a10083110 = 1; r.person_days_ago = 9000; r.drive = 5; r.age = 26; r.club_strength = strength;
        r.mark_word = false; r.mark_byte = -1; r.banner = false; r.joined_ago = 800; r.expires_in = 100;
        r.samples[9] = first_draw; r.samples[10] = 456; r.samples[11] = 0; r.samples[12] = 70;
        emit(r, "daily s6 deep unhappy bound " + std::to_string(strength) + " " + std::to_string(first_draw));
    }
    // The edges of the unhappy checks' day arithmetic (a negative drive: the score is below every day count): the person's days (700 is not enough), the joined days against the
    // draw below 150 plus 250 (the draw is 70), the expiry days past 600 (each day past it costs ten) and the nation's answer with the expiry under 300.
    thin(1, 1);
    for (const auto& [days, joined, expires, nation] : std::vector<std::tuple<int, int, int, bool>>{{701, 800, 100, false}, {700, 800, 100, false}, {9000, 320, 100, false}, {9000, 319, 100, false},
                                                                                              {710, 800, 601, false}, {710, 800, 600, false}, {300, 800, 299, true}, {300, 800, 300, true}}) {
        Recipe r = deep_base(0);
        r.index = players[0]; r.standing = 0; r.date_now_before = false; r.late = false; r.date_now_days = 400; r.a10083110 = 1; r.person_days_ago = days; r.a100cab10 = nation; r.drive = -100; r.age = 26; r.club_strength = 0;
        r.mark_word = false; r.mark_byte = -1; r.banner = false; r.joined_ago = joined; r.expires_in = expires;
        r.samples[9] = 123; r.samples[10] = 456; r.samples[11] = 0; r.samples[12] = 70;
        emit(r, "daily s6 deep unhappy edge " + std::to_string(days) + " " + std::to_string(joined) + " " + std::to_string(expires) + (nation ? " nation" : " abroad"));
    }
    // The tantrum checks (0x1012baa0): a person of drive 17 gets there at once (the unhappy checks fail on the drive). The draws of its path are placed in the pool
    // from the person's first draw in the section (measured: the 10th), in the order the path draws them: the gate, the ambition, the first bump (the friends' answer
    // adds a draw below 100, the other subtracts one), the second (the group's, below 75), the club byte's draw, the three relatives' draws and the last draw.
    thin(5, 1);
    {
        constexpr unsigned tantrum_first = 9;
        const auto person = players[0];
        for (const std::int32_t mood : {60, 0, 45})
            for (const unsigned first : {0u, 1u, 2u})             // 0: none, 1: the friends' answer (+), 2: the other (-)
                for (const unsigned second : {0u, 1u, 2u})
                    for (const std::uint32_t byte : {0u, 0xffu, 2u})
                        for (const bool relatives : {false, true})
                            for (const std::uint32_t last : {0u, 0xfdu}) {
                                Recipe r = deep_base(0);
                                r.index = person; r.standing = 0; r.date_now_before = false; r.a10083110 = 1; r.drive = 17; r.ambition = 8; r.mood = mood; r.late = false;
                                r.a100da0b0 = first == 1; r.a100da050 = first == 2; r.a100d9520 = second == 1; r.a100d9580 = second == 2; r.a100d9f10 = byte; r.a100d9fb0 = last;
                                r.others = relatives; r.a100d3150 = relatives;
                                std::vector<std::uint32_t> draws{0, 0};
                                if (first != 0) draws.push_back(first == 1 ? 90 : 95);
                                if (second != 0) draws.push_back(second == 1 ? 70 : 72);
                                // From the mood 45 the first relative's draw 6 makes 51, the edge of the test that stops the pass counting as unsettled (above 50).
                                if (byte != 0) draws.push_back(mood == 45 ? 0 : byte == 0xff ? 17 : 41);
                                if (byte != 0 && relatives) for (unsigned n = 0; n < 3; ++n) draws.push_back(mood == 45 ? (n == 0 ? 6 : 0) : 5 + 9 * n);
                                if (last != 0) draws.push_back(60);
                                for (unsigned n = 0; n < draws.size(); ++n) r.samples[tantrum_first + n] = draws[n];
                                emit(r, "daily s6 deep tantrum mood " + std::to_string(mood) + " first " + std::to_string(first) + " second " + std::to_string(second) + " byte " + hex(byte) +
                                            (relatives ? " relatives " : " alone ") + hex(last));
                            }
    }
    // The edges of the verdicts' conditions, one at a time from a person who passes them all: the verdict 1 (the contract may sour) and the verdict 3 (the contract may be
    // given up). The days the contract was joined are compared with a drive-dependent limit twice: the head's, with the drive the sections before saw (10: more than 450 days),
    // then the verdict's, with the drive the standing's poke sets: a drive of 30 puts the limit at 550.
    thin(1, 1);
    const auto edge_base = [&](std::int32_t standing) {
        Recipe r = deep_base(standing);
        r.demands = 0; r.mood = 0; r.joined_ago = 800; r.expires_in = 100; r.rating = 50; r.byte_46 = 3; r.offer_count = 1; r.offer_mine = false; r.a1007c140 = 3;
        r.a1014c2e0 = 0; r.a10080d30 = {0, 0, 0}; r.age = 26; r.kind = 0x14; r.drive = 10;
        if (standing == 3) { r.drive = 1; r.temperament = 12; r.rating = 0x50; r.current = 0x2000; r.bearing = 5; r.mood = -60; }
        return r;
    };
    const auto edge = [&](std::int32_t standing, const std::string& what, auto&& change) {
        Recipe r = edge_base(standing);
        change(r);
        emit(r, "daily s6 edge " + std::to_string(standing) + " " + what);
    };
    for (std::int32_t joined = 546; joined <= 553; ++joined)  /* the calendar's leap days move the edge by a day or two */ edge(1, "joined " + std::to_string(joined), [&](Recipe& r) { r.drive = 30; r.joined_ago = joined; });
    for (const std::int32_t expires : {180, 181}) edge(1, "soured expires " + std::to_string(expires), [&](Recipe& r) { r.expires_in = expires; r.a1007c140 = 7; });
    for (const std::uint32_t kind : {0x14u, 0u})
        for (const std::int32_t age : {31, 32, 33, 34, 35}) edge(1, "old kind " + hex(kind) + " age " + std::to_string(age), [&](Recipe& r) { r.kind = kind; r.age = age; r.expires_in = 300; });
    for (const std::int32_t age : {20, 21})
        for (const std::int32_t rating : {34, 35})
            for (const std::int32_t expires : {150, 151})
                edge(1, "young age " + std::to_string(age) + " rating " + std::to_string(rating) + " expires " + std::to_string(expires),
                     [&](Recipe& r) { r.age = age; r.rating = rating; r.expires_in = expires; });
    for (const std::uint32_t count : {0u, 1u, 2u, 3u, 6u, 7u}) edge(1, "count " + std::to_string(count), [&](Recipe& r) { r.offer_count = count; });
    for (std::int32_t joined = 546; joined <= 553; ++joined)  /* the calendar's leap days move the edge by a day or two */ edge(3, "joined " + std::to_string(joined), [&](Recipe& r) { r.drive = 30; r.joined_ago = joined; });
    for (const std::int32_t mood : {-27, -26, -25, -24}) edge(3, "mood " + std::to_string(mood), [&](Recipe& r) { r.mood = mood; });
    for (const std::int32_t expires : {563, 564, 565}) edge(3, "expires " + std::to_string(expires), [&](Recipe& r) { r.expires_in = expires; });
    for (const std::int32_t temperament : {10, 11}) edge(3, "temperament " + std::to_string(temperament), [&](Recipe& r) { r.temperament = temperament; });
    for (const std::int32_t drive : {9, 10}) edge(3, "drive " + std::to_string(drive), [&](Recipe& r) { r.drive = drive; r.current = 0x2800; });
    for (const std::int32_t rating : {0x4b, 0x4c}) edge(3, "rating " + std::to_string(rating), [&](Recipe& r) { r.rating = rating; });
    for (const std::uint32_t current : {6200u, 6201u}) edge(3, "score " + std::to_string(current), [&](Recipe& r) { r.current = current; });
    for (const std::uint32_t count : {0u, 1u, 2u, 3u, 4u}) edge(3, "count " + std::to_string(count), [&](Recipe& r) { r.offer_count = count; });
    // A person without a contract or without a club leaves the section at its second entry.
    for (const bool contract : {false, true})
        for (const bool club : {false, true}) {
            if (contract && club) continue;
            Recipe r = deep_base(0);
            r.demands = 0x10; r.no_contract = !contract; r.no_club = !club;
            emit(r, std::string("daily s6 missing ") + (contract ? "" : "contract ") + (club ? "" : "club"));
        }
    // The relatives' edge: the sections before may move the mood a little, so the mood the first relative's draw 6 lifts to 51 is swept (the test is on a mood above 50).
    thin(1, 1);
    for (std::int32_t mood = 38; mood <= 52; ++mood) {
        Recipe r = deep_base(0);
        r.index = players[0]; r.standing = 0; r.date_now_before = false; r.a10083110 = 1; r.drive = 17; r.ambition = 8; r.mood = mood; r.late = false;
        r.a100d9f10 = 0xff; r.others = true; r.a100d3150 = 1;
        const std::uint32_t draws[] = {0, 0, 0, 6, 0, 0};
        for (unsigned n = 0; n < std::size(draws); ++n) r.samples[9 + n] = draws[n];
        emit(r, "daily s6 deep relatives mood " + std::to_string(mood));
    }
    // The home arrangement's draws (below the ambition, below 6, below the ambition plus 5) read one after the other from a pool whose samples differ, so that a draw more or
    // fewer shows in whether the arrangement is made: from the person of the "other 3 1 1" recipe, whose first draw on this path is the 14th.
    thin(1, 1);
    for (const std::vector<std::uint32_t>& draws : {std::vector<std::uint32_t>{0, 0, 1, 7, 1, 0}, std::vector<std::uint32_t>{0, 0, 0, 1, 0, 1}}) {
        const auto base = all_recipes.find("daily s6 tail home other 3 1 1 109b stayed 0");
        if (base == all_recipes.end()) throw std::runtime_error("daily s6: no home recipe");
        Recipe r = base->second;
        r.samples.assign(160, 0);
        for (unsigned n = 0; n < draws.size(); ++n) r.samples[13 + n] = draws[n];
        emit(r, "daily s6 home draws " + std::to_string(draws[2]) + std::to_string(draws[3]));
    }
}
