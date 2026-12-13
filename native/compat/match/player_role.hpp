#pragma once

#include "../../engine/match/space.hpp"
#include "../../guest_values.hpp"

namespace cm::aot::roles {

// The player wrapper and the match table entry are independently routable.
struct Lookup {
    std::uint32_t entry, target, position, table;
};
inline constexpr Lookup current{0x10289560, 0x101e3d50, 0x19, 0x7934};
inline constexpr Lookup previous{0x102895a0, 0x101e3e70, 0x1a, 0x7934};
inline constexpr Lookup secondary{0x102895e0, 0x101e3de0, 0x19, 0x793c};

[[gnu::always_inline]] inline std::uint32_t table_value(guest::Cpu& c, std::uint32_t match,
                                                       std::uint32_t player, Lookup lookup) {
    const auto at = player + lookup.position;
    auto position = c.i8(at);
    if (c.s.memory.date_observer || c.s.memory.read_trace) [[unlikely]] {
        // The two bounds and the final index use separate reads. A callback
        // may change the position between any two of them.
        if (!engine::match::on_pitch(position) || c.i8(at) > engine::match::last_role_slot) return guest::result(c, 0);
        position = c.i8(at);
    } else if (!engine::match::has_role_slot(position)) return guest::result(c, 0);
    // A full-image caller such as 0x101e4130 can return this offset in r4.
    const auto offset = std::uint32_t(position) * 2;
    c.set(4, offset);
    const auto side = std::uint32_t(c.i8(player + 0x27));
    const auto table = c.u32(match + lookup.table + side * 4);
    return guest::result(c, guest::extended(c.i16(table + offset)));
}

// BlockMoveData can copy both frames. Keep the loads interleaved with
// the six saves, including a match or table that aliases a saved word.
[[gnu::always_inline]] inline std::uint32_t player_value(guest::Cpu& c, std::uint32_t player, Lookup lookup, auto save) {
    const auto sp = c.sp();
    c.set(4, player);
    save(sp + 8, c.lr());
    save(sp - 0x40, sp);
    auto match = c.u32(player + 0x1a4);
    if (!match) return guest::result(c, 0);
    if (c.s.memory.date_observer || c.s.memory.read_trace) [[unlikely]]
        match = c.u32(c.r(4) + 0x1a4);
    save(sp - 0x44, c.r(31));
    save(sp - 0x48, c.r(30));
    save(sp - 0x38, lookup.entry + 0x24);
    save(sp - 0x80, sp - 0x40);
    c.s.wr<4>(guest::reg::r2_save, c.r(2));
    c.s.pc = lookup.entry + 0x24;
    return table_value(c, match, player, lookup);
}

} // namespace cm::aot::roles
