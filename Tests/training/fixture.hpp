#pragma once
#include "oracle.hpp"
#include "compat/training/records.hpp"
#include <array>

namespace cm::checks::training {
namespace owner = cm::aot::training;
inline constexpr Word people_count = fixture, task = fixture + 0x1000, coach = fixture + 0x9000;
inline constexpr Word running = fixture + 4, log_base = fixture + 0x100, pool = fixture + 0x440;
inline constexpr Word manager_entry = 0x103d42b0, info_entry = 0x103d5d50;
inline std::unique_ptr<State> input(Word entry) {
    auto s = std::make_unique<State>();
    s->registers.fill(0xa5);
    s->unique.fill(0xb7);
    s->pc = entry;
    s->budget = 100000;
    s->memory.map(fixture, 0x20000);
    s->memory.map(stack - 0x4000, 0x5000);
    s->memory.map(toc - 0x8000, 0x9000);
    guest::Cpu c(*s);
    c.set({{1, stack}, {2, toc}, {3, task}, {4, coach}, {5, 4}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x7be4, people_count);
    c.put32(toc - 0x7ba8, log_base);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x4c78, pool);
    c.put32(people_count, 90);
    c.put32(coach, 89);
    c.put8(running, 1);
    return s;
}
inline constexpr auto reply = [](State&, Word, unsigned n) -> Word { return 0x500 + 11 * n; };

inline constexpr Word schedule_entry = 0x103d4390, contract_entry = 0x10082f20, stage_entry = 0x10187680;
inline constexpr Word staff = fixture + 0x9103, player = staff + 0x100, club = fixture + 0xa010;
inline constexpr Word contract = fixture + 0xb101, team = fixture + 0x11001, assignments = fixture + 0x12001;
inline constexpr Word last = fixture + 12, count = 90, player_id = 8, selection = assignments + 8 * player_id;
inline auto roster(int manager, int group) {
    auto s = input(schedule_entry);
    guest::Cpu c(*s);
    c.set(4, staff);
    c.put32(toc - 0x7ba0, fixture + 8);
    c.put32(toc - 0x7b7c, fixture + 16);
    c.put32(toc - 0x7b78, last);
    c.put32(toc - 0x7be8, fixture + 20);
    c.put32(fixture + 8, fixture + 0x700);
    c.put32(fixture + 16, fixture + 0x740);
    c.put32(fixture + 20, club - 2 * 0x248);
    c.put32(last, 0xfe134527);
    c.put32(coach, count - 1 - manager);
    c.put32(club + 0x90, coach);
    c.put32(contract + 4, 2);
    c.put32(contract + 12, 2);
    c.put32(staff + 0x14, player);
    c.put32(player, player_id);
    c.put32(task + 0x6328, assignments);
    c.put8(selection, std::uint8_t(group));
    return s;
}

inline constexpr Word weekly = 0x103d0950, limit_entry = 0x103d5d10, compare_entry = 0x103d5f00;

inline constexpr Word allocation = 0x103d4660, coach_init = 0x103d47a0;
inline constexpr Word players_count = fixture + 24, list_cell = fixture + 28;
inline auto player_table(int total) {
    auto s = input(allocation);
    guest::Cpu c(*s);
    c.put32(toc - 0x74d4, players_count);
    c.put32(toc - 0x7b38, list_cell);
    c.put32(players_count, total);
    c.put32(list_cell, player);
    for (unsigned i = 0; i < 8; ++i) {
        c.put32(player + i * 72, 7 - i);
        c.put8(player + i * 72 + 15, 14 + i);
        c.put32(assignments + i * 8, 0xffabcdef);
        c.put32(assignments + i * 8 + 4, 0x55afff44);
    }
    return s;
}

inline constexpr Word add_entry = 0x103d5890, find_entry = 0x103d5a20, prune_entry = 0x103d5c60,
                      developed_entry = 0x103d5e80;
inline constexpr Word table = fixture + 0x15001, row = table + 0x502, out = table + 0x601, staff_id = 3;
inline constexpr Word flags_at = selection + 6, people_cell = fixture + 0x40, comparison = 0x108b9314;
inline constexpr Word base_cell = task + 0x632c, used_cell = task + 0x6330, capacity_cell = task + 0x6334;
inline constexpr Word key_compare = 0x103d5f00, sort_rows = 0x10768300, search = 0x10775600;
inline constexpr Word positions_entry = 0x10117490, alloc = 0x10775130, grow = 0x107751b0;
inline auto position_table(Word entry, int size, int capacity) {
    auto s = roster(0, 4);
    s->pc = entry;
    guest::Cpu c(*s);
    c.set(5, out);
    c.put32(toc - 0x7be0, people_cell);
    c.put32(people_cell, staff - staff_id * 0x70);
    c.put32(staff, staff_id);
    c.put32(toc - 0x4c88, comparison);
    c.put32(base_cell, capacity ? table : 0);
    c.put32(used_cell, size);
    c.put32(capacity_cell, capacity);
    c.put32(row, staff_id);
    c.put32(row + 4, 0x80015034);
    c.put32(out, 0xfdfd3456);
    c.put8(flags_at, 0xff);
    for (int i = 0; i < size; ++i) {
        c.put32(table + 8 * i, staff_id);
        c.put32(table + 8 * i + 4, 0x8201ba32 + i);
    }
    return s;
}

inline constexpr Word get_grid = 0x103d3eb0, put_grid = 0x103d27a0, squad = 0x103d3ce0, assign = 0x103d2690;
inline constexpr Word block_move = 0x1077fc28, update_club = 0x103d2b30, related_club = 0x100ce320,
                      member_list = 0x100d06f0;
inline constexpr Word daily = 0x103d0990, load = 0x103d60e0, injury = 0x10187a20, position_update = 0x103d4ff0;

inline constexpr Word exchange_entry = 0x103d3f70, effect_entry = 0x103d4110, apply_entry = 0x103d30d0,
                      rating_entry = 0x100d1cb0;
inline constexpr Word previous_delta = toc - 0x37fa;

inline constexpr Word changes = table + 0x781;
inline auto adjustments(int delta, int prior, int initial) {
    auto s = roster(4, 7);
    s->pc = apply_entry;
    guest::Cpu c(*s);
    c.set(5, changes);
    for (Word i = 0; i < 5; ++i) c.put8(changes + i, Word(delta));
    for (Word i = 0; i < 3; ++i) c.put8(selection + 4 + i, Word(prior & 15) * 17);
    for (Word i = 0x1b; i <= 0x41; ++i) c.put8(player + i, Word(initial));
    return s;
}

inline constexpr Word coaching_entry = 0x103d4e40, coaches = fixture + 0x14001;
inline constexpr Word divisors = fixture + 0x230, factors = fixture + 0x250;
inline constexpr float coaching_weights[]{1.0f, 1.45f, 1.7f, 1.9f, 2.05f, 2.2f};
inline void load_factors(guest::Cpu& c) {
    // The FPSCR stores each bit in a separate byte. Start with traps off.
    for (unsigned bit = 0; bit < 32; ++bit) c.s.wr<1>(1280 + bit, 0);
    c.put32(toc - 0x4c84, divisors);
    c.put32(toc - 0x4c7c, factors);
    for (unsigned i = 0; i < 6; ++i) c.put_f32(divisors + 4 * i, coaching_weights[i]);
    c.put_f64(factors, 65535.0);
    c.put_f64(factors + 8, 4503601774854144.0);
    c.put_f64(factors + 16, 40.0 / 7.0);
}
inline auto coach_grid(int area) {
    auto s = roster(0, 1);
    s->pc = coaching_entry;
    guest::Cpu c(*s);
    c.set({{4, club}, {5, 0xaaaa1200 | std::uint8_t(area)}});
    load_factors(c);
    return s;
}

inline constexpr Word direction_entry = 0x103d51d0, suitability_entry = 0x103d55a0;
inline constexpr Word schedule_at = task + 0x98, focus = schedule_at + 0x16;

inline constexpr Word rating_query = 0x100d2e60;
inline auto ability_input(int mask, int v) {
    auto s = roster(0, 1);
    s->pc = suitability_entry;
    guest::Cpu c(*s);
    c.set(5, 0x7fff0000u | std::uint16_t(mask));
    c.put8(staff + 0x61, v);
    for (Word i = 0x27; i <= 0x40; ++i) c.put8(player + i, Word(v) + i);
    return s;
}

inline constexpr Word move_entry = 0x103d2860, next_club = club + 0x248;

inline constexpr Word defaults_entry = 0x103d4820, configure_entry = 0x103d5f70, finish_schedule = 0x103d6350;
inline constexpr Word draw_entry = 0x103d2110, refill = 0x1077b770;
inline constexpr Word salt = fixture + 0x860, cursor = salt + 4, pool_end = salt + 8, draw_table = fixture + 0x900;
inline void draw_input(guest::Cpu& c, Word bias, unsigned pattern) {
    load_factors(c);
    c.put32(toc - 0x7b90, salt);
    c.put32(toc - 0x7b8c, draw_table);
    c.put32(toc - 0x7b88, pool_end);
    c.put32(toc - 0x7b84, cursor);
    c.put32(salt, bias);
    c.put32(cursor, draw_table + ((pattern & 1) ? 0x80 : 0));
    c.put32(pool_end, draw_table + ((pattern & 2) ? (pattern == 2 ? 2 : 0) : 0x80));
    for (Word i = 0; i < 66; ++i) c.put16(draw_table + 2 * i, bias == 0x80000000u ? 0 : 0xfff9 - 13 * i);
}
} // namespace cm::checks::training
