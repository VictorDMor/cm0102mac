#pragma once
#include "call.hpp"
#include "allocator_adapter.hpp"
#include "memory_primitives_adapter.hpp"

namespace cm::aot::training {

// Allocate one row per player. The row key comes from the player record.
// Both the loop bound and the table pointer can change between writes.
inline void allocate_assignments(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d4660, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(slot::player_count));
    c.set(4, Manager::assignment_size);
    call.spill(30);
    c.set(30, training.address);
    call.spill(29);
    c.set(29, c.toc(slot::literals));
    call.spill(28);
    c.set(28, c.toc(slot::messages));
    call.push(0x70);
    c.set(3, c.u32(c.r(31)));
    call.service<0x10775200, try_modern_allocator, allocator_entries>(
        0x103d4698, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume,
        s.allocator_observer);
    c.put32(training.address + Manager::assignments, c.r(3));
    c.set(0, training.assignment_table(c));
    c.compare_logical(0, c.r(0), 0);
    if (!c.r(0)) {
        call.report(c.r(29), c.r(28), {0x6e1, 0x40, 0x38, 0x103d46c0});
        call.stop();
    } else {
        c.set(3, c.toc(slot::players));
        c.set(6, 0);
        Player player{c.u32(c.r(3))};
        c.set(7, player.address);
        for (Word i = 0;; ++i) {
            const auto count = c.i32(c.r(31));
            c.set(0, Word(count));
            c.compare(0, std::int32_t(i), count);
            if (std::int32_t(i) >= count) break;

            const auto id = player.id(c);
            c.set({{0, id}, {5, 0}});
            const auto table = training.assignment_table(c);
            const auto flags = id * Manager::assignment_size + 6;
            c.set({{4, table}, {3, flags}});
            c.set(0, rules::clear_assignment_flag(c.u8(table + flags)));
            c.put8(table + flags, c.r(0));

            reset_group(c, training, player);
            player.address += Player::stride;
            c.set({{6, i + 1}, {7, player.address}});
        }
    }
    call.restore<28>(0x70, c.r(3));
}

// Each manager has six 12-byte records. Only the id and five data
// bytes are initialized. Preserve the three trailing bytes in every row.
inline void reset_coaches(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d47a0, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    call.save<32>();
    call.spill(31);
    c.set(31, Word(-1));
    call.spill(30);
    c.set(30, 0);
    call.spill(29);
    c.set(29, 0);
    call.spill(28);
    c.set(28, training.address);
    call.push(0x50);
    constexpr Word groups = rules::manager_count * rules::coach_groups;
    constexpr auto bytes = Manager::record_size / rules::coach_groups;
    for (Word i = 0; i < groups; ++i) {
        const auto base = training.address + i * bytes;
        c.set({{3, base}, {4, 0}});
        c.put32(base + Manager::records, Word(-1));
        c.set({{3, base + Manager::records + 4}, {5, 5}});
        call.service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
            0x103d47e8, s.memory_primitives_original, s.memory_primitives_entry_original,
            s.memory_primitives_original_resume, s.memory_primitives_observer);
        c.set({{29, i + 1}, {30, (i + 1) * bytes}});
        c.compare(0, i + 1, groups);
    }
    call.restore<28>(0x50, c.r(3));
}
} // namespace cm::aot::training
