#pragma once
#include "fixture.hpp"
namespace cm::checks::virtuals::matches {
inline constexpr Word prepare = 0x10430090, assign = 0x10430330, release = 0x10430550;
inline constexpr Word team_release = 0x10430790, assigned = 0x10430880, fill = 0x10430bc0;
inline constexpr Word bases = 0x10431e30, move = 0x10432000, manager_id = 0x100c96e0, human = 0x1014c2e0;
inline constexpr Word append = 0x10738d10, next = 0x10738e00, erase = 0x10738e60, notify = 0x103afb90;
inline constexpr Word home = club, away = nation, other = fixture + 0xa00, game = fixture + 0xe00, past = game + 0x100;
inline constexpr Word manager = fixture + 0x1400, slots = manager + 0x18, list = manager + 0x5c;
inline constexpr Word people = cells, running = cells + 4, tactic = cells + 8, profile = cells + 12;
inline constexpr Word first = cells + 0x60, second = first + 8, primary = fixture + 0x320, player = cells + 0x90;
inline auto setup(Word root) {
    auto s = input(root);
    guest::Cpu c(*s);
    c.set({{3, manager}, {4, root == assign ? home : game}, {5, 0x8700ffff}, {6, 0xf1230000}});
    c.put32(toc - 0x7be4, people);
    c.put32(toc - 0x7a6c, tactic);
    c.put32(toc - 0x7bb0, primary);
    c.put32(toc - 0x7ba8, cells + 0x100);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x4ab0, fixture);
    c.put8(running, 1);
    c.put32(people, 100);
    c.put32(profile, 96);
    c.put32(tactic, 0xdefc);
    c.put32(player, 100);
    c.put32(game + 0x1c, home);
    c.put32(game + 0x20, away);
    c.put8(game + 0x41, 0x80);
    c.put32(first, past);
    c.put32(second, game);
    c.put16(second + 4, 0xfffe);
    c.put32(list + 12, invalid);
    c.put16(stack - 0x90 + 0x4e, 0xa178);
    return s;
}

inline Word read_next(guest::Cpu c) {
    require(c.r(3) == list, "Match list");
    auto p = c.u32(list + 12);
    if (p) c.put32(list + 12, p == first ? second : 0);
    return p;
}
inline void reserve_ids(guest::Cpu c) {
    require(c.r(3) == manager && c.r(7) == c.sp() + 0x3c && c.r(8) == c.sp() + 0x38, "ID buffers");
    c.put32(c.r(7), c.r(4) + 71);
    c.put32(c.r(8), c.r(4) + 43);
}
inline void check_ids(guest::Cpu c, Word team, Word expected) {
    require(c.r(3) == manager && c.r(4) == team && c.r(5) == expected + 71 && c.r(6) == expected + 43, "ID pair");
}
} // namespace cm::checks::virtuals::matches
