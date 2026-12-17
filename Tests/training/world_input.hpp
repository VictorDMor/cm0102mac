#pragma once
#include "fixture.hpp"
#include "startup.hpp"
#include "training_manager_adapter.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::training::world {
constexpr Word work = world_scratch, members = work + 0x100, position = work + 0x601, reserved = work + 0x800,
               grid = work + 0x1000;
struct World {
    Word manager, person = 0, head, employer, record, index = 0, assignment = 0;
    explicit World(State& s) {
        guest::Cpu c(s);
        // This operation begins inside a native callback. Re-enter the
        // game with its TOC, keeping the captured stack and heap.
        c.set(2, toc);
        manager = c.u32(c.toc(-0x7a7c));
        const auto people = c.u32(c.toc(-0x7be0)), size = c.u32(c.toc(-0x7be4));
        require(manager && people && size >= 16, "Expected a loaded training manager");
        head = people + 112 * (size - 1);
        employer = c.u32(head + 0x24);
        require(employer && c.u32(employer + 0x90) == head, "Expected active manager in last staff slot");
        record = manager + 0x6338;
        for (Word i = 0; i < size; ++i) {
            const auto candidate = people + 112 * i;
            if (c.u32(candidate + 0x24) != employer) continue;
            const auto profile = c.u32(candidate + 0x14);
            if (!profile || c.u8(profile + 15) >= 15) continue;
            person = candidate;
            index = i;
            assignment = c.u32(manager + 0x6328) + 8 * c.u32(profile);
            break;
        }
        require(person && c.u32(person) == index && index > 1 && index + 2 < size, "Missing outfield player");
        map_world_scratch(s, work, 0x2000);
    }

    void prepare(State& s, Word entry, unsigned variant = 0) const {
        guest::Cpu c(s);
        s.pc = entry;
        s.budget = s.executed + 50'000'000;
        c.set_lr(return_sentinel);
        c.set({{3, manager}, {4, person}, {5, 0}, {6, work + 1}, {7, work + 2}});
        const auto rows = [&](Word n) {
            c.put8(assignment + 6, c.u8(assignment + 6) | 8);
            c.put32(manager + 0x632c, reserved);
            c.put32(manager + 0x6330, n);
            c.put32(manager + 0x6334, 32);
            for (Word i = 0; i < n; ++i) {
                const auto p = reserved + 8 * i;
                c.put32(p, i == 0 ? index - 1 : i + 1 == n ? index + 1 : index);
                c.put16(p + 4, Word(1) << (i % 7));
                c.put8(p + 6, 9 + i);
                c.put8(p + 7, i == 1 ? 53 : 9);
            }
        };
        const auto new_position = [&] {
            c.put32(position, index);
            c.put16(position + 4, 1);
            c.put8(position + 6, 15);
            c.put8(position + 7, 21);
            c.set(4, position);
        };
        switch (entry) {
        case destroy_manager:
            c.set(4, 0);
            break;
        case weekly:
            c.set(4, work);
            c.put16(work, 35);
            break;
        case daily:
            c.put16(assignment + 2, c.u16(manager + 0x67b8) - 3);
            c.set(5, variant);
            break;
        case draw_entry:
            c.set(3, variant ? variant : 65536);
            break;
        case assign:
            c.set(5, c.u8(assignment) == 1 ? 2 : 1);
            break;
        case put_grid:
            if (!variant) s.memory.copy_in(grid, s.memory.copy_out(record, 72));
            c.set({{4, head}, {5, variant ? record + variant : grid}});
            break;
        case move_entry:
            c.set({{4, head}, {5, employer}, {6, employer}});
            break;
        case update_club:
            c.set({{4, employer}, {5, head}});
            break;
        case apply_entry:
            c.set(5, work);
            for (Word i = 0; i < 5; ++i) c.put8(work + i, i - 2);
            break;
        case squad:
            c.set({{4, employer}, {5, members}});
            break;
        case get_grid:
            c.set({{4, head}, {5, variant ? record + variant : grid}});
            break;
        case effect_entry:
        case exchange_entry:
            c.put8(assignment + 4, 0x1f);
            c.put8(assignment + 5, 0x23);
            c.set(5, entry == effect_entry ? 4 : 0);
            break;
        case manager_entry:
        case info_entry:
            c.set({{4, head}, {5, 3}});
            break;
        case schedule_entry:
        case allocation:
        case coach_init:
        case defaults_entry:
        case limit_entry:
            break;
        case coaching_entry:
            c.set({{4, employer}, {5, 2}});
            break;
        case position_update:
            for (Word i = 0; i < 167; ++i) c.put16(manager + 152 * i + 0x16, 0x0810);
            break;
        case direction_entry:
            new_position();
            c.set(5, 1);
            break;
        case suitability_entry:
            c.set(5, 16);
            break;
        case add_entry:
            if (!variant) rows(4);
            new_position();
            break;
        case find_entry:
        case developed_entry:
            rows(4);
            c.set(5, work);
            break;
        case prune_entry:
            rows(4);
            c.put8(reserved + 15, 0);
            break;
        case compare_entry:
            c.set({{3, work}, {4, head}});
            c.put32(work, index);
            break;
        default:
            throw std::logic_error("No training fixture for " + hex_address(entry));
        }
    }
};
} // namespace cm::checks::training::world
