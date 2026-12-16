#pragma once
#include "fixture.hpp"

namespace cm::checks::training {
inline constexpr Word open_section = 0x107475b0, close_section = 0x10747900, read_rows = 0x10747a80,
                      write_rows = 0x10747cc0;
inline constexpr Word section = fixture + 0x1a004, stream = fixture + 0x1a041, tape = fixture + 0x20000;
inline constexpr Word length_cell = fixture + 0x1a010, closed = length_cell + 4, allocations = closed + 4;
inline constexpr Word bytes_per_tape = 0x10000;

inline auto archive_case(Word entry, Word players, Word cap, Word seed) {
    auto s = position_table(entry, 0, 0);
    s->memory.map(tape, bytes_per_tape);
    guest::Cpu c(*s);
    c.set(4, stream);
    c.put32(toc - 0x74d4, players_count);
    c.put32(players_count, players);
    c.put32(allocations, 0);
    c.put32(length_cell, 0);
    c.put8(closed, 0);
    c.put32(task + 0x6334, cap);
    c.put32(task + 0x6330, cap > 1 ? cap - 1 : cap);
    c.put32(task + 0x632c, cap ? table : 0);
    c.put32(task + 0x6328, assignments);
    std::vector<std::uint8_t> bytes(bytes_per_tape, 0);
    for (auto& byte : bytes) {
        seed = 1664525 * seed + 1013904223;
        byte = seed >> 24;
    }
    const auto image = [&](Word at, Word n, Word from) {
        for (Word i = 0; i < n; ++i) c.put8(at + i, bytes[from + i]);
    };
    if (entry == write_manager) {
        image(task, 0x6328, 0);
        image(task + 0x6338, 0x482, 0x6328);
        image(assignments, 8 * std::min(players, 128u), 0x7000);
        image(table, 8 * std::min(cap, 128u), 0x8000);
    } else {
        s->memory.copy_in(tape, bytes);
        c.put32(task + 0x6328, 0);
        c.put32(task + 0x632c, 0);
        c.put32(task + 0x6334, 0xaaaaaaaa);
        if (players < 128) c.put32(tape + players * 8 + 2 + 0x6328, cap);
    }
    return s;
}
struct ArchiveScript {
    bool loading;
    unsigned fail_at = 0;
    bool excess = false;
    Word change_at = 0;
    bool match_change = false;
    Word trim = 1;
    Word operator()(State& st, Word target, unsigned n) const {
        guest::Cpu c(st);
        if (target == open_section) {
            require(c.r(3) == stream && c.r(4) == pool + 0x5f && c.r(5) == !loading && c.r(6) == 22 && c.r(7) == 4,
                    "archive open arguments");
            return fail_at == n ? 0 : section;
        }
        if (target == close_section) {
            require(c.r(3) == c.sp() + 0x38 && c.u32(c.r(3)) == section, "archive close");
            c.put8(closed, 1);
            c.put32(c.r(3), 0);
            return 0;
        }
        if (target == alloc) {
            const auto which = c.u32(allocations);
            require(loading && which < 2 && c.r(3) == 8u * c.u32(which ? task + 0x6334 : players_count),
                    "archive allocation");
            c.put32(allocations, which + 1);
            return n == fail_at ? 0 : which ? table : assignments;
        }
        if (target == read_rows || target == write_rows) {
            require(loading == (target == read_rows) && c.r(6) == section, "archive mode or handle");
            const auto size = c.r(4), count = c.r(5), position = c.u32(length_cell);
            require(count < 512 && size && size <= 152 && position + count * size <= bytes_per_tape,
                    "unbounded archive transfer");
            const Word missing = fail_at == n && !excess && count ? trim : 0;
            require(missing <= size * count, "trim beyond request");
            const auto bytes = size * count - missing;
            const auto from = loading ? tape + position : c.r(3), to = loading ? c.r(3) : tape + position;
            if (bytes) st.memory.copy_in(to, st.memory.copy_out(from, bytes));
            c.put32(length_cell, position + bytes);
            if (change_at == n) {
                require(size == 8 && (c.r(3) == table || c.r(3) == assignments), "changed wrong count");
                c.put32(c.r(3) == table ? task + 0x6334 : players_count, count + 1);
                if (match_change) return count + 1;
            }
            return n != fail_at ? count : excess ? count + 1 : count - 1;
        }
        return reply(st, target, n);
    }
};
} // namespace cm::checks::training
