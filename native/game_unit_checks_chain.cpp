// GAME.CPP block `chain`: cases for 0x1013b040, the chain step of a competition. The competition object, its record, the two linked competitions, the statistics rows and the
// club table are built in the scratch area (the clubs cell and two entries of the competitions table point there for the case); the statistics call 0x10459db0 is
// answered with the rows (a poke writes the count it stores at sp+0x38 of the step's frame), the virtual calls through the pointer glue 0x10781320 with scripted
// bytes (the answers' order decides which of the four tests a row takes), the heap's free 0x10775170 runs for real on both sides (the rows are a block the heap owns) and the pooled generator's refill 0x1077b770 with a list. The
// pooled generator's cursor and salt are set per case; the cases are drawn from a fixed seed over the step's inputs (the row's two figures and flag, the club's funds,
// bounds, reputation and income flag, the tiers of the three competitions, the object's limit bytes, the factor's kind) so that each of the step's paths and the ten
// draw sites, large arms included (a tier or a figure beyond what the game produces makes the limit exceed 0xffff), are reached; the first rows of each kind are deterministic.
#include "game_unit_checks.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <random>

namespace cm::aot::game_unit_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90;
std::vector<std::pair<unsigned, std::uint32_t>> registers_for_chain(std::uint32_t object) {
    std::vector<std::pair<unsigned, std::uint32_t>> registers{{2, program_toc}, {3, object}, {4, 0x44444444}, {5, 0x55555555}, {6, 0x66666666}, {7, 0x77777777},
                                                              {8, 0x88888888}, {9, 0x99999999}, {10, 0xaaaaaaaa}};
    for (unsigned n = 13; n <= 31; ++n) registers.emplace_back(n, 0x0b1c2d00u + n);
    return registers;
}
// Scratch layout (offsets from scratch_base).
constexpr std::uint32_t object_at = 0x30000, vtable_at = 0x30200, record_at = 0x30300, kind_at = 0x30500, stats_at = 0x30600;
constexpr std::uint32_t linked_a_at = 0x31000, linked_a_record_at = 0x31100, linked_b_at = 0x32000, linked_b_record_at = 0x32100;
constexpr std::uint32_t clubs_at = 0x36000;
constexpr std::uint32_t id_a = 1, id_b = 2;  // the entries of the competitions table the case overwrites (undone afterwards)

struct Row { std::uint32_t club, flag, money, first, second; };
struct Club { std::uint32_t funds, floor, ceiling, reputation, rich; };
struct Setup {
    unsigned kind = 0;                 // 0..3: the factor's four groups, 4: no record, 5: a record without its kind object
    std::int32_t tier = 5, tier_a = 5, tier_b = 5;
    bool link_a = true, link_b = true;
    std::uint32_t next_b = 0xffffffffu;  // the +0x20 id of the second linked competition
    std::uint32_t limit_a = 5, limit_b = 5, margin = 0, club_count = 20;  // the object's bytes +0xc0, +0xc1, +0xc3 and halfword +0x3e
    bool empty_block = false;          // the rows call answers a block with a count of 0 (rows empty) instead of a null pointer
    std::vector<Row> rows;
    std::vector<Club> clubs;
    std::vector<std::uint32_t> glue;   // answers of the virtual calls, in order
    std::int32_t cursor_back = -1;     // the cursor sits this many bytes before the pool's last sample (-1: ten bytes in; 0: at it, so the first draw refills)
    std::uint32_t salt = 0;
    std::vector<std::uint32_t> reseeds{0x1234};
};
}

GAME_UNIT_CASES("chain_step") {
    const auto competitions_array = scenario.global(-0x7b5c), clubs_cell = scenario.toc(-0x7be8);
    // The statistics rows: the heap's free (0x10775170) is an owner the original's page calls in place, so no answer reaches it and both sides run it for real: the rows
    // sit at the start of a block the heap really owns (the career's club table, which the cases replace by scratch clubs), and the writes are undone after each case.
    const std::uint32_t rows_block = scenario.global(-0x7be8);
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90), start = scenario.toc(-0x7b8c), end = scenario.global(-0x7b88);
    // The kind words the factor compares against, one per slot of each group (the first of each group is used by default; the others reach the later comparisons).
    const int group_slots[4][5] = {{-0x757c, -0x7574, -0x7578, -0x7650, -0x757c}, {-0x750c, -0x7594, -0x7504, -0x7514, -0x7a20}, {-0x7a1c, -0x7a1c, -0x7a1c, -0x7a1c, -0x7a1c}, {0, 0, 0, 0, 0}};
    const auto build = [&](const Setup& p, const std::string& label, unsigned variant) {
        const std::uint32_t base = scratch_base;
        std::vector<Write> m;
        // The competition object, its vtable and record.
        m.push_back(w32(base + object_at, base + vtable_at));
        m.push_back(w32(base + vtable_at + 0xa0, 0x10781000));
        m.push_back(w32(base + vtable_at + 0xa4, 0x10781004));
        m.push_back(w32(base + object_at + 4, p.kind == 4 ? 0 : base + record_at));
        m.push_back(w32(base + object_at + 8, base + stats_at));
        m.push_back(w32(base + object_at + 0x1c, p.link_a ? id_a : 0xffffffffu));
        m.push_back(w32(base + object_at + 0x20, p.link_b ? id_b : 0xffffffffu));
        m.push_back(w16(base + object_at + 0x3e, p.club_count));
        m.push_back(w8(base + object_at + 0xc0, p.limit_a));
        m.push_back(w8(base + object_at + 0xc1, p.limit_b));
        m.push_back(w8(base + object_at + 0xc3, p.margin));
        m.push_back(w32(base + record_at + 8, p.kind == 5 ? 0 : base + kind_at));
        m.push_back(w16(base + record_at + 0x18, std::uint32_t(p.tier)));
        // The kind word: a group's slot (variant picks which of the group's comparisons it satisfies).
        const auto slot = group_slots[p.kind < 4 ? p.kind : 3][variant % 5];
        m.push_back(w32(base + kind_at + 0x68, slot == 0 ? 0x7777 : scenario.global(slot)));
        // The linked competitions.
        m.push_back(w32(base + linked_a_at + 4, base + linked_a_record_at));
        m.push_back(w16(base + linked_a_record_at + 0x18, std::uint32_t(p.tier_a)));
        m.push_back(w32(base + linked_b_at + 4, base + linked_b_record_at));
        m.push_back(w16(base + linked_b_record_at + 0x18, std::uint32_t(p.tier_b)));
        m.push_back(w32(base + linked_b_at + 0x20, p.next_b));
        m.push_back(w32(competitions_array + 4 * id_a, base + linked_a_at));
        m.push_back(w32(competitions_array + 4 * id_b, base + linked_b_at));
        // The rows and the club table.
        for (std::size_t i = 0; i < p.rows.size(); ++i) {
            const auto row = rows_block + 0x7c * i;
            m.push_back(w32(row, p.rows[i].club));
            m.push_back(w8(row + 5, p.rows[i].flag));
            m.push_back(w32(row + 8, p.rows[i].money));
            m.push_back(w8(row + 0x75, p.rows[i].first));
            m.push_back(w8(row + 0x76, p.rows[i].second));
        }
        m.push_back(w32(clubs_cell, base + clubs_at));
        for (std::size_t i = 0; i < p.clubs.size(); ++i) {
            const auto club = base + clubs_at + 0x248 * i;
            m.push_back(w32(club + 8, p.clubs[i].funds));
            m.push_back(w32(club + 0xc, p.clubs[i].floor));
            m.push_back(w32(club + 0x10, p.clubs[i].ceiling));
            m.push_back(w16(club + 0x1ec, p.clubs[i].reputation));
            m.push_back(w8(club + 0x23e, p.clubs[i].rich));
        }
        // The pool.
        m.push_back(w32(cursor_cell, p.cursor_back < 0 ? start + 10 : end - std::uint32_t(p.cursor_back)));
        m.push_back(w32(salt_cell, p.salt));
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers{{0x10459db0, p.rows.empty() && !p.empty_block ? 0u : rows_block}};
        for (const auto g : p.glue) answers.emplace_back(0x10781320, g);
        if (p.glue.empty()) answers.emplace_back(0x10781320, 0);
        for (const auto r : p.reseeds) answers.emplace_back(0x1077b770, r);
        std::string detail = " [kind " + std::to_string(p.kind) + ", glue";
        for (const auto g : p.glue) detail += " " + std::to_string(g);
        for (const auto& row : p.rows) detail += ", row " + std::to_string(row.first) + "/" + std::to_string(row.second) + "/" + std::to_string(row.flag);
        for (const auto& club : p.clubs) detail += ", rich " + std::to_string(club.rich & 0xff) + " funds " + hex(club.funds) + " floor " + hex(club.floor) + " ceiling " + hex(club.ceiling) + " rep " + hex(club.reputation & 0xffff);
        detail += ", tier " + std::to_string(p.tier) + "/" + std::to_string(p.tier_a) + "/" + std::to_string(p.tier_b) + ", limits " + std::to_string(p.limit_a) + "/" + std::to_string(p.limit_b) + "/" + std::to_string(p.margin) + "/" + std::to_string(p.club_count) + "]";
        cases.push_back({.entry = 0x1013b040, .registers = registers_for_chain(base + object_at), .memory = std::move(m), .label = "chain step " + label + detail, .answers = std::move(answers),
                         .pokes = {{0x10459db0, {w32(scenario.sp() - 0x78, std::uint32_t(p.rows.size()))}}}, .clear_fpscr = true, .glue_log = base + 0x1f000});
    };
    std::mt19937 random(0x5eed1013);
    const auto pick = [&](auto values) { return values[random() % values.size()]; };
    const std::vector<std::int32_t> small_tiers{0, 1, 3, 4, 5, 6, 8, 9, 12, 13, 20, -3}, big_tiers{0x2000, 0x7fff, -0x7fff, 0x1000, 700, 1200};
    const std::vector<std::uint32_t> firsts{0, 1, 5, 20, 100, 255}, seconds{0, 1, 2, 3, 4, 10, 40, 200, 255};
    const std::vector<std::uint32_t> reps{0, 100, 500, 3000, 0x1194, 0x7fff, 0xfe0c, 0x8000};
    const std::vector<std::uint32_t> fundses{0xffffec78u, 0, 400, 1000, 80000, 2000000, 0x7ffff000u, 0x80000000u};
    const std::vector<std::uint32_t> floors{100, 800, 5000, 0xffffff00u}, ceilings{3000, 90000, 5000000, 400};
    const std::vector<std::uint32_t> limits_a{0xfd, 0, 2, 5, 50, 127, 0xff}, limits_b{0, 3, 7, 60, 127, 0xff}, margins{0, 2, 0xfd, 0xff}, counts{0, 5, 20, 24};
    const std::vector<std::uint32_t> salts{0, 1, 17, 4001, 0xffff, 0x3039, 0xfff0, 0x7fffffff, 0x80000000u};
    const std::vector<std::vector<std::uint32_t>> reseeds{{0x1234}, {0}, {0xffff, 0x77}, {0x4321, 0x1111, 0x2222}, {0x8000}};
    const std::vector<std::vector<std::uint32_t>> glues{{0, 0, 0, 0}, {1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}, {1, 1, 0, 0}, {1, 0, 1, 0}, {1, 0, 0, 1}, {0, 1, 1, 0},
                                                         {0, 1, 0, 1}, {0, 0, 1, 1}, {1, 1, 1, 0}, {1, 1, 0, 1}, {1, 0, 1, 1}, {0, 1, 1, 1}, {1, 1, 1, 1}, {0x100, 0, 0x80, 0x100}};
    const auto random_club = [&](bool big) {
        return Club{pick(fundses), pick(floors), pick(ceilings), big ? 0x7fff : pick(reps), pick(std::vector<std::uint32_t>{0, 1, 0x80, 0xff, 0})};
    };
    const auto random_setup = [&](bool big, unsigned rows_count) {
        Setup p;
        p.kind = random() % 8 < 6 ? random() % 4 : 0;
        p.tier = pick(big ? big_tiers : small_tiers);
        p.tier_a = pick(big ? big_tiers : small_tiers);
        p.tier_b = pick(big ? big_tiers : small_tiers);
        p.link_a = random() % 8 != 0;
        p.link_b = random() % 8 != 0;
        p.next_b = random() % 3 == 0 ? id_a : 0xffffffffu;
        p.limit_a = pick(limits_a);
        p.limit_b = pick(limits_b);
        p.margin = pick(margins);
        p.club_count = pick(counts);
        for (unsigned i = 0; i < rows_count; ++i) {
            p.rows.push_back(Row{i % 3, pick(std::vector<std::uint32_t>{0, 0, 3, 255}), pick(std::vector<std::uint32_t>{0, 1000, 123456, 0xfffff000u}), pick(firsts), pick(seconds)});
            p.clubs.push_back(random_club(big));
        }
        p.glue = pick(glues);
        p.cursor_back = random() % 5 == 0 ? std::int32_t(2 * (random() % 5)) : -1;
        p.salt = pick(salts);
        p.reseeds = pick(reseeds);
        return p;
    };
    unsigned n = 0;
    // The factor's kinds on the paths' simplest row: one row, the first figure's and second figure's combinations, every answer script.
    for (unsigned kind = 0; kind < 6; ++kind)
        for (unsigned variant = 0; variant < (kind < 2 ? 5u : 1u); ++variant) {
            auto p = random_setup(false, kind >= 4 ? 0 : 1);
            p.kind = kind;
            build(p, "kind " + std::to_string(kind) + "." + std::to_string(variant), variant);
        }
    // No rows block at all (a null answer), and a block with a count of 0 (the loop does not run and the block is freed).
    {
        Setup p = random_setup(false, 0);
        build(p, "no rows", 0);
        p.empty_block = true;
        build(p, "an empty block", 0);
    }
    // A sweep over the random inputs: small tiers (the game's), then big ones (limits beyond 0xffff), one to three rows.
    for (const bool big : {false, true})
        for (unsigned i = 0; i < (big ? 900u : 1500u); ++i) {
            const auto p = random_setup(big, 1 + random() % 3);
            build(p, std::string(big ? "big " : "small ") + std::to_string(n++), random() % 5);
        }

    // Each draw site (the nine inlined draws and the sample modulo 0x2ee) reached on purpose: the row, the club's income flag, the answers and the object's bytes that
    // route to it, with the cursor in the pool (-1) or at its end (the refill happens at that draw, or at the one before it), a small limit and a large one (a tier beyond what
    // the game produces: the limit exceeds 0xffff and the second level, 0x10119e90, runs; the signs of the limit both ways where the site allows), three salts.
    for (const unsigned site : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u})
        for (const unsigned variant : {0u, 1u, 2u, 3u, 4u, 5u})
            for (const std::uint32_t salt : {0u, 0x1234u, 0xffffu}) {
                // variant 0: small, pool; 1: small, refill at the site; 2: large, pool; 3: large, refill; 4: large negative, pool; 5: large negative, refill.
                const bool large = variant >= 2, negative = variant >= 4, refill = variant % 2 == 1;
                if (negative && (site == 1 || site == 6 || site == 11)) continue;
                const std::int32_t magnitude = large ? (site == 9 ? 0x1000 : 0x2000) : 5;
                Setup p;
                p.kind = 3;
                p.tier = negative ? -magnitude : magnitude;
                p.tier_a = 7;
                p.tier_b = 9;
                p.limit_a = 7; p.limit_b = 9; p.margin = 0; p.club_count = 20;
                p.salt = salt;
                p.reseeds = {0x1234, 0x4321, 0x2222};
                p.cursor_back = refill ? 0 : -1;
                Row row{0, 0, 0, 20, 5};
                Club club{1000, 0xffffff00u, 5000000, 3000, 1};
                switch (site) {
                case 1:  // path A: the competition the +0x1c id names, a tier gap upward, an income club
                    p.glue = {0, 1}; row.second = 5; p.limit_a = 7;
                    if (large) { p.tier = -0x3000; p.tier_a = 0x3000; club.reputation = 0x7fff; }
                    break;
                case 2: p.glue = {0, 0}; p.limit_a = 0; row.first = 20; row.second = 5; break;            // the second figure's limit, positive gap, income club
                case 3: p.glue = {0, 0}; p.limit_a = 0; club.rich = 0; break;                              // the same, plain club
                case 4: p.glue = {0, 0}; p.limit_a = 0; row.first = 3; row.second = 5; break;              // gap not above 0, income club
                case 5: p.glue = {0, 0}; p.limit_a = 0; row.first = 3; row.second = 5; club.rich = 0; break;
                case 6: case 11:  // the competition the +0x20 id names (11: the one that ends the chain, so the sample modulo is drawn first)
                    p.glue = {0, 0, 1}; p.limit_a = 0; p.limit_b = 0; row.second = 50; row.first = 20;
                    p.tier = 5; p.tier_b = 3; p.next_b = site == 11 ? 0xffffffffu : id_a;
                    if (large) { p.tier = 0x4000; p.tier_b = -0x4000; club.reputation = 0x7fff; }
                    p.cursor_back = refill ? (site == 11 ? 2 : 0) : -1;
                    break;
                case 7: p.glue = {0, 0, 0}; p.limit_a = 0; p.limit_b = 0; row.second = 50; row.first = 100; break;            // the last path, positive gap, income club
                case 8: p.glue = {0, 0, 0}; p.limit_a = 0; p.limit_b = 0; row.second = 50; row.first = 100; club.rich = 0; break;
                case 9: case 10:  // the last path, gap not above 0: the plain weak limit (9), or the reputation above the limit (10, the strong ×5 draw of a plain club)
                    p.glue = {0, 0, 0}; p.limit_a = 0; p.limit_b = 0; row.second = 50; row.first = 3;
                    if (site == 10) { club.reputation = 0x7fff; club.rich = 0; }
                    else club.reputation = 100;
                    break;
                }
                if (site == 11) { p.cursor_back = refill ? 2 : -1; }
                p.rows = {row};
                p.clubs = {club};
                build(p, "site " + std::to_string(site) + " variant " + std::to_string(variant) + ", salt " + hex(salt), 0);
            }
    // The tier limits' boundaries: the funds land exactly on the limit (path A, a plain club, reputation 0, so the funds rise by 100), where the original stops and goes
    // no further (the ceiling below the funds tells a step that went on to raise it from one that did not).
    {
        const auto table = scenario.toc(-0x54f4);
        const auto factor = std::bit_cast<double>(std::uint64_t(scenario.r32(table + 0x18)) << 32 | scenario.r32(table + 0x1c));
        for (const std::int32_t tier_a : {1, 2, 3, 4, 5, 6, 9, 13})
            for (const std::int32_t offset : {0, -1, 1}) {
                const auto limit = tier_a < 5 ? std::int32_t(factor * double(tier_a * 250)) : std::int32_t(factor * double((tier_a - 4) * 0x2ee)) + 0x3e8;
                Setup p;
                p.kind = 3;
                p.tier = 3; p.tier_a = tier_a; p.tier_b = 9;
                p.limit_a = 7; p.limit_b = 9; p.margin = 0; p.club_count = 20;
                p.glue = {0, 1};
                p.rows = {Row{0, 0, 0, 20, 5}};
                p.clubs = {Club{std::uint32_t(limit - 100 + offset), 0xffffff00u, std::uint32_t(limit - 50), 0, 0}};
                build(p, "tier limit boundary " + std::to_string(tier_a) + ", " + std::to_string(offset), 0);
            }
    }
    // The sample modulo 0x2ee (the second linked competition ends the chain): salts around the wrap of the cursor, and negative sums (only a poked salt).
    for (const std::uint32_t salt : {0u, 0x7fffffffu, 0x80000000u, 0xfffffff0u, 0xffffffffu, 0x2edu, 0x2eeu, 0xffffu})
        for (const std::int32_t cursor_back : {-1, 0, 2, 4}) {
            auto p = random_setup(false, 1);
            p.glue = {0, 0, 1};
            p.rows = {Row{0, 0, 0, 3, 0}};
            p.rows[0].second = 200;
            p.limit_b = 0;
            p.club_count = 5;
            p.margin = 0;
            p.next_b = 0xffffffffu;
            p.tier_b = 9;
            p.salt = salt;
            p.cursor_back = cursor_back;
            build(p, "sample modulo, salt " + hex(salt) + ", cursor " + std::to_string(cursor_back), 0);
        }
}
}
