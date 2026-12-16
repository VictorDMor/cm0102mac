#pragma once
#include "call.hpp"
#include "engine/training/positions.hpp"
#include "allocator_adapter.hpp"
#include "qsort4x_adapter.hpp"
#include "stdlib_core_adapter.hpp"
#include "tactics_adapter.hpp"

namespace cm::aot::training {

struct Position {
    Word address;
    static constexpr Word size = 8;
    [[nodiscard]] Word person(guest::Cpu& c) const { return c.u32(address); }
    [[nodiscard]] std::int16_t requested(guest::Cpu& c) const { return c.i16(address + 4); }
    [[nodiscard]] std::int8_t progress(guest::Cpu& c) const { return c.i8(address + 7); }

    // The source can overlap the destination. Preserve the four fields
    // separately, including the sign of the second load on a store fault.
    void copy_from(guest::Cpu& c, Position source) const {
        c.set(0, source.person(c));
        c.put32(address, c.r(0));
        c.set(0, Word(source.requested(c)));
        c.put16(address + 4, c.r(0));
        c.set(0, c.u8(source.address + 6));
        c.put8(address + 6, c.r(0));
        c.set(0, c.u8(source.address + 7));
        c.put8(address + 7, c.r(0));
    }
};

struct Positions {
    Manager training;
    [[nodiscard]] Word base(guest::Cpu& c) const { return c.u32(training.address + Manager::positions); }
    [[nodiscard]] Word count(guest::Cpu& c) const { return c.u32(training.address + Manager::used); }
    [[nodiscard]] Word capacity(guest::Cpu& c) const { return c.u32(training.address + Manager::capacity); }

    // Grow only on equality. A failed allocation leaves the new capacity
    // and the null pointer visible before the alert.
    bool reserve_one(Call& call) const {
        auto& c = call.cpu;
        auto& s = c.s;
        c.set(3, capacity(c));
        c.set(0, count(c));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        if (c.r(3) != c.r(0)) return true;
        c.set(0, c.r(3) + rules::growth);
        c.put32(training.address + Manager::capacity, c.r(0));
        const auto rows = base(c);
        c.set(3, rows);
        c.compare_logical(0, rows, 0);
        c.set(0, capacity(c));
        const auto bytes = c.r(0) * Position::size;
        if (rows) {
            c.set(4, bytes);
            call.service<0x107751b0, try_modern_allocator, allocator_entries>(
                0x103d5920, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume,
                s.allocator_observer);
        } else {
            c.set(3, bytes);
            call.service<0x10775130, try_modern_allocator, allocator_entries>(
                0x103d590c, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume,
                s.allocator_observer);
        }
        c.put32(training.address + Manager::positions, c.r(3));
        c.set(0, base(c));
        c.compare_logical(0, c.r(0), 0);
        return c.r(0) != 0;
    }
};

inline void append_position(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d5890, services);
    auto& c = call.cpu;
    const Positions rows{{c.r(3)}};
    const Position input{c.r(4)};
    call.save<27>();
    c.set(29, c.toc(slot::staff_table));
    c.set(27, rows.training.address);
    c.set(30, c.toc(slot::messages));
    c.set(28, input.address);
    c.set(31, c.toc(slot::literals));
    call.push(0x80);
    const auto person = [&](bool after_sort) -> Person {
        c.set(0, input.person(c));
        if (after_sort) c.set(5, 1);
        c.set(3, c.u32(c.r(29)));
        c.set(0, c.r(0) * Person::stride);
        if (after_sort) c.set(4, rows.training.assignment_table(c));
        c.set(3, c.r(3) + c.r(0));
        return {c.r(3)};
    };
    c.set(3, person(false).player(c));
    call.owned<try_modern_tactics>(0x10117490, 0x103d58cc);
    const auto requested = input.requested(c);
    const auto existing = std::int16_t(c.r(3));
    c.set(3, Word(existing));
    c.set(0, Word(existing & requested));
    call.record(c.r(0));
    if (!rules::needs_training(existing, requested)) return call.finish<27>(0x80, c.r(3));
    if (!rows.reserve_one(call)) {
        call.report(c.r(31), c.r(30), {0x971, 0x40, 0x38, 0x103d5948});
        call.stop();
        return call.finish<27>(0x80, c.r(3));
    }
    const auto used = rows.count(c);
    c.set({{4, used}, {5, Position::size}});
    const auto base = rows.base(c);
    c.set({{6, base}, {3, used + 1}, {0, used * Position::size}});
    c.put32(rows.training.address + Manager::used, used + 1);
    const Position next{base + used * Position::size};
    c.set(3, next.address);
    c.set(6, c.toc(slot::comparison));
    next.copy_from(c, input);
    c.set(3, rows.base(c));
    c.set(4, rows.count(c));
    call.owned<try_modern_qsort4x>(0x10768300, 0x103d59d4);
    // Sorting may have changed the row that the caller passed in.
    c.set(3, person(true).player(c));
    c.set(0, c.u32(c.r(3)));
    const auto offset = c.r(0) * Manager::assignment_size + 6;
    c.set(3, offset);
    const auto at = c.r(4) + offset;
    c.set(0, rules::mark_positions(c.u8(at)));
    c.put8(at, c.r(0));
    call.finish<27>(0x80, offset);
}

inline void find_positions(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d5a20, services);
    auto& c = call.cpu;
    const Positions rows{{c.r(3)}};
    const Person person{c.r(4)};
    const Word output = c.r(5);
    call.save<26>();
    c.compare_logical(0, person.address, 0);
    c.set(26, c.toc(slot::running));
    c.set(27, c.toc(slot::messages));
    c.set(29, rows.training.address);
    c.set(28, c.toc(slot::literals));
    c.set({{30, output}, {31, 0}});
    call.push(0xd0);
    const auto invalid = [&](Alert site) {
        call.report(c.r(28), c.r(27), site);
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(26), 0);
        call.finish<26>(0xd0, 0);
    };
    if (!person.address) return invalid({0x993, 0x98, 0x48, 0x103d5a68});
    c.compare_logical(0, output, 0);
    if (!output) return invalid({0x99a, 0x78, 0x40, 0x103d5ac8});
    const auto player = person.player(c);
    c.set(3, player);
    c.compare_logical(0, player, 0);
    if (!player) return invalid({0x9a1, 0x58, 0x38, 0x103d5b2c});

    c.set(0, c.u32(player));
    const auto table = rows.training.assignment_table(c);
    const auto offset = c.r(0) * Manager::assignment_size;
    c.set({{5, table}, {3, offset}, {0, offset + 6}});
    const auto flags = c.u8(table + offset + 6);
    call.carry(Word(flags) << 28 & 0xc0000000u, 31);
    const bool active = rules::has_positions(flags);
    c.set(0, active ? Word(-1) : 0);
    call.record(c.r(0));
    if (!active) return call.finish<26>(0xd0, 0);

    const auto key = c.sp() + 0x50;
    c.set(0, c.u32(person.address));
    c.set(3, key);
    c.set(7, c.toc(slot::comparison));
    c.set(6, Position::size);
    c.put32(key, c.r(0));
    c.set(4, rows.base(c));
    c.set(5, rows.count(c));
    call.owned<try_modern_stdlib_core>(0x10775600, 0x103d5bb8);
    Word row = c.r(3);
    c.set(26, row);
    call.record(row);
    if (!row) return call.finish<26>(0xd0, 0);

    // A search hit can point anywhere in a run of equal keys. Find its
    // first row and publish it before re-reading the upper bound.
    const auto matches = [&](Word back) {
        c.set({{3, key}, {4, row}});
        call.manager(0x103d5f00, back);
        c.compare(0, std::int32_t(c.r(3)), 0);
        return c.r(3) == 0;
    };
    for (;;) {
        const auto base = rows.base(c);
        c.set(0, base);
        c.compare_logical(0, row, base);
        if (row <= base) break;
        row -= Position::size;
        c.set(26, row);
        if (!matches(0x103d5bdc)) {
            row += Position::size;
            c.set(26, row);
            break;
        }
    }
    c.put32(output, row);
    Word size = 0;
    for (;;) {
        const auto count = rows.count(c);
        c.set(3, count);
        const auto base = rows.base(c);
        c.set(4, base);
        const auto last = base + (count - 1) * Position::size;
        c.set(0, last);
        c.compare_logical(0, row, last);
        if (row > last || !matches(0x103d5c10)) break;
        ++size;
        row += Position::size;
        c.set({{31, size}, {26, row}});
    }
    call.finish<26>(0xd0, size);
}

// The original advances after replacing an inactive row with the last
// one. Two inactive rows can leave one for a later pass. Sort only when
// the live count has changed.
inline void prune_positions(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d5c60, services);
    auto& c = call.cpu;
    const Positions rows{{c.r(3)}};
    call.save<32>();
    c.set(8, 0);
    call.save_link();
    c.set(5, 0);
    call.allocate_frame(0x40);
    const auto before = rows.count(c);
    c.set(9, before);
    Word used;
    for (Word i = 0;; ++i) {
        used = rows.count(c);
        c.set(4, used);
        c.compare(0, std::int32_t(i), std::int32_t(used));
        if (std::int32_t(i) >= std::int32_t(used)) break;
        const auto base = rows.base(c);
        const Position row{base + i * Position::size};
        c.set({{6, base}, {7, row.address}});
        const auto progress = row.progress(c);
        c.set(0, Word(progress));
        call.record(c.r(0));
        if (rules::inactive(progress)) {
            const auto last = (used - 1) * Position::size;
            c.set({{0, last}, {4, base + last}});
            row.copy_from(c, Position{base + last});
            c.set(4, rows.count(c));
            c.set(0, c.r(4) - 1);
            c.put32(rows.training.address + Manager::used, c.r(0));
        }
        c.set({{5, (i + 1) * Position::size}, {8, i + 1}});
    }
    c.compare(0, std::int32_t(before), std::int32_t(used));
    if (before != used) {
        c.set(3, rows.base(c));
        c.set(5, Position::size);
        c.set(6, c.toc(slot::comparison));
        call.owned<try_modern_qsort4x>(0x10768300, 0x103d5cf8);
    }
    call.finish<32>(0x40, c.r(3));
}

inline void has_developed_position(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d5e80, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, 0);
    call.save_link();
    c.set(0, 0);
    call.allocate_frame(0x50);
    const auto first = c.sp() + 0x38;
    c.put32(first, 0);
    c.set(5, first);
    call.manager(0x103d5a20, 0x103d5ea4);
    const auto count = c.r(3);
    const auto base = c.u32(first);
    c.set({{4, base}, {5, 0}});
    s.wr<4>(guest::reg::ctr, count);
    c.compare(0, std::int32_t(count), 0);
    for (Word i = 0; std::int32_t(i) < std::int32_t(count); ++i) {
        c.set(0, i * Position::size + 7);
        const auto value = Position{base + i * Position::size}.progress(c);
        c.set(0, Word(value));
        c.compare(0, value, 50);
        if (rules::developed(value)) {
            c.set(31, 1);
            break;
        }
        c.set(5, (i + 1) * Position::size);
        s.wr<4>(guest::reg::ctr, count - i - 1);
    }
    call.restore<31>(0x50, c.r(31));
}

} // namespace cm::aot::training
