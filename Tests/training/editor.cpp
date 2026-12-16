#include "fixture.hpp"
#include "cases.hpp"
#include "compat/training/editor.hpp"
#include "compat/training/club.hpp"

namespace cm::checks::training {
void check_grids() {
    for (auto entry : {get_grid, put_grid}) {
        const auto run = entry == get_grid ? owner::read_coaches : owner::apply_coaches;
        std::set<Word> deps{block_move, info_entry, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60};
        if (entry == put_grid) deps.insert(update_club);
        const auto answer = [=](Word record) -> Reply {
            return [=](State& st, Word t, unsigned n) -> Word {
                guest::Cpu c(st);
                if (t == info_entry) return record;
                if (t == block_move) {
                    const Word src = entry == get_grid ? record : st.r<4>(4 * 29);
                    require(c.r(3) == src && c.r(4) == (entry == get_grid ? c.r(29) : record) && c.r(5) == 72,
                            "copy direction");
                    const auto data = st.memory.copy_out(c.r(3), 72);
                    st.memory.copy_in(c.r(4), data);
                    c.put32(c.sp() + 0x14, 0x56656600);
                    c.set(2, 0x566560ff);
                    return 0xbadc;
                }
                if (t == update_club) require(c.r(3) == task && c.r(4) == club && c.r(5) == coach, "applied manager");
                return reply(st, t, n);
            };
        };
        auto s = input(entry);
        guest::Cpu c(*s);
        const Word grid = task + 0x6338 + 72;
        c.put32(coach + 0x24, club);
        for (Word i = 0; i < 72; ++i) {
            c.put8(grid + i, i + 1);
            c.put8(out + i, 255 - i);
        }
        for (Word ptr : {out, grid, grid + 1, grid - 1}) {
            c.set(5, ptr);
            const auto checked = compare(*s, run, {.reply = answer(grid), .mutation = true});
            const auto src = entry == get_grid ? grid : ptr, dest = entry == get_grid ? ptr : grid;
            require(checked->memory.copy_out(dest, 72) == s->memory.copy_out(src, 72) && checked->r<4>(8) == 0x56656600,
                    "coach grid and TOC");
        }
        compare(*s, run, {.reply = answer(0)});
        for (unsigned n = 1; n <= 5; ++n) compare(*s, run, {.reply = answer(0), .stop_at = n});
        compare(*s, run, {.reply = answer(grid), .stop_on = block_move});
        if (entry == put_grid) compare(*s, run, {.reply = answer(grid), .stop_on = update_club});
        c.set(5, 0x45678904);
        compare(*s, run, {.reply = answer(grid), .fault = true});
        report(entry, entry == get_grid ? 45 : 47, deps);
    }
}
void check_assign() {
    const auto run = owner::assign_player;
    const auto change = [](State& st, Word t, unsigned n) -> Word {
        guest::Cpu c(st);
        if (t == daily) {
            require(n == 1 && c.r(5) == 0, "finish before assignment");
            c.put32(task + 0x6328, team);
        } else if (t == injury) {
            require(c.r(3) == fixture + 0x700 && c.r(4) == staff && c.r(5) == 0x500 + 11 * (n - 1), "injury load");
        }
        return reply(st, t, n);
    };
    for (int before : {-128, -1, 0, 2, 127})
        for (int after : {-128, -1, 0, 2, 127}) {
            auto s = roster(1, before);
            s->pc = assign;
            s->wr<4>(20, 0xfeffe000 | std::uint8_t(after));
            const auto checked = compare(*s, run, {.reply = change, .mutation = true});
            require(checked->memory.read<1>(selection) == std::uint8_t(after) &&
                        checked->memory.read<4>(task + 0x6328) == (before == after ? assignments : team),
                    "assignment order");
        }
    auto s = roster(1, 0);
    s->pc = assign;
    for (unsigned n = 1; n <= 6; ++n) compare(*s, run, {.reply = change, .stop_at = n});
    s->memory.write<4>(player, 0x10821080);
    compare(*s, run, {.fault = true});
    s->memory.write<4>(staff + 0x14, 0);
    compare(*s, run, {.reply = reply});
    s->wr<4>(16, 0);
    compare(*s, run, {.reply = reply});
    for (unsigned n = 1; n <= 4; ++n) compare(*s, run, {.reply = reply, .stop_at = n});
    report(assign, 65,
           {daily, schedule_entry, load, injury, position_update, prune_entry, 0x10739890, 0x10768810, 0x1077b720,
            0x10769b60});
}
void check_squad() {
    auto s = roster(0, 8);
    s->pc = squad;
    guest::Cpu c(*s);
    c.set({{4, club}, {5, table}});
    constexpr Word other = club + 0x248;
    for (Word i = 0; i < 50; ++i) c.put32(table + 8 * i + 4, 0xfedcba98);
    c.put32(staff, 89);
    c.put32(staff + 0x24, club);
    c.put32(staff + 0x70, 90);
    c.put32(staff + 0xe0, 89);
    c.put32(staff + 0xe0 + 0x14, player);
    c.put32(staff + 0xe0 + 0x24, other);
    c.put32(staff + 0x150, 0xffffffff);
    c.put32(staff + 0x150 + 0x14, player);
    c.put32(staff + 0x150 + 0x24, 0);
    const auto answer = [](Word affiliated, Word member = staff) -> Reply {
        return [=](State& st, Word target, unsigned n) -> Word {
            guest::Cpu d(st);
            if (target == related_club) return affiliated;
            if (target == member_list) {
                require(d.r(3) == club && d.r(5) == 0, "squad list");
                for (Word i = 0; i < 50; ++i)
                    d.put32(d.r(4) + 4 * i, i < 4 ? staff + i * 0x70 : i == 4 ? coach : i == 49 ? member : 0);
                return 0;
            }
            return reply(st, target, n);
        };
    };
    for (Word linked : {0u, other, other + 0x248}) {
        const auto checked = compare(*s, owner::read_squad, {.reply = answer(linked), .mutation = true});
        for (Word i = 0; i < 50; ++i) {
            const Word expected = i == 0 || i == 49 ? staff : i == 2 && linked == other ? staff + 0xe0 : 0u;
            require(checked->memory.read<4>(table + 8 * i) == expected &&
                        checked->memory.read<4>(table + 8 * i + 4) == (expected ? 0x08dcba98 : 0xfedcba98),
                    "source slot or padding");
        }
    }
    for (unsigned n = 1; n <= 6; ++n) compare(*s, owner::read_squad, {.reply = answer(other), .stop_at = n});
    compare(*s, owner::read_squad, {.reply = answer(other, 0xfffd0000), .fault = true});
    c.set(4, 0);
    compare(*s, owner::read_squad, {.reply = reply});
    for (unsigned n = 1; n <= 4; ++n) compare(*s, owner::read_squad, {.reply = reply, .stop_at = n});
    report(squad, 113, {related_club, member_list, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
}

void check_club() {
    const auto run = owner::change_club;
    constexpr Word keeper = staff + 0x380, invalid = staff + 0x400, unlinked = staff + 0x480, goalie = player + 0x48;
    const auto setup = [](bool previous, bool next, int kinds) {
        auto s = roster(0, 3);
        s->pc = move_entry;
        guest::Cpu c(*s);
        c.set({{4, coach}, {5, previous ? club : 0u}, {6, next ? next_club : 0u}});
        c.put32(staff, 10);
        c.put32(keeper, 0xffffffff);
        c.put32(invalid, 90);
        c.put32(keeper + 0x14, goalie);
        c.put32(invalid + 0x14, player);
        c.put8(player + 15, 14);
        c.put8(goalie + 15, 15);
        c.put32(goalie, player_id + 1);
        c.put8(selection + 8, 3);
        for (Word i = 0; i < 10; ++i) {
            Word code = i == 2 || i == 8 ? kinds & 1 ? 6 : 2 : i == 0 || i == 9 ? kinds & 2 ? 1 : 3 : 0;
            c.put8(schedule_at + 0x98 * i + 0x15, code);
        }
        return s;
    };
    const auto response = [](bool change = false) -> Reply {
        return [=](State& st, Word t, unsigned n) -> Word {
            guest::Cpu c(st);
            if (t == member_list) {
                require((c.r(3) == club || c.r(3) == next_club) && c.r(4) == c.sp() + 0x60 && !c.r(5), "club roster");
                for (Word i = 0; i < 50; ++i)
                    c.put32(c.r(4) + 4 * i, i == 0    ? staff
                                            : i == 1  ? invalid
                                            : i == 4  ? unlinked
                                            : i == 49 ? keeper
                                                      : 0);
            } else if (t == manager_entry) {
                require(c.r(3) == task && c.r(4) == coach && c.r(5) < 10, "club training groups");
                if (change && c.lr() == 0x103d29e4 && c.r(5) == 9) c.put8(schedule_at + 0x98 * 9 + 0x15, 1);
                return schedule_at + 0x98 * c.r(5);
            } else if (t == load)
                return 77;
            else if (t == injury) {
                require(c.r(3) == fixture + 0x700 && c.r(4) != invalid && (c.r(5) == 50 || c.r(5) == 77),
                        "injury load");
                const auto j = c.u8(out);
                c.put8(out, j + 1);
                c.put8(out + 1 + j, c.r(5));
            } else if (t == update_club)
                require(c.r(3) == task && c.r(4) == next_club && c.r(5) == coach, "new coaching staff");
            return reply(st, t, n);
        };
    };
    for (bool previous : {false, true})
        for (bool next : {false, true})
            for (int kinds = 0; kinds < 4; ++kinds) {
                auto s = setup(previous, next, kinds);
                auto result = compare(*s, run, {.reply = response(), .mutation = true, .repeat_unobserved = true});
                guest::Cpu c(*result);
                const auto general = kinds & 2 ? 9 : 1;
                require(c.u8(selection) == (next       ? general
                                            : previous ? 1
                                                       : 3) &&
                            c.u8(selection + 8) == (next       ? kinds & 1 ? 8 : general
                                                    : previous ? 6
                                                               : 3),
                        "club defaults");
                require(c.u8(out) == 3 * previous + 2 * next && c.u8(running) == !previous,
                        "club injury notifications");
            }
    auto s = setup(true, true, 0);
    auto changed = compare(*s, run, {.reply = response(true)});
    require(changed->memory.read<1>(selection) == 9, "second lookup");
    for (unsigned n = 1; n <= 36; ++n) compare(*s, run, {.reply = response(), .stop_at = n});
    compare(*s, run, {.reply = response(), .change = [](State& st, Effects& e, Word at, unsigned) {
                          if (at == staff + 0x14 && !e.mutated) {
                              e.mutated = true;
                              guest::Cpu(st).put32(at, goalie);
                          }
                      }});
    guest::Cpu c(*s);
    c.put32(keeper + 0x14, 0x80000000);
    compare(*s, run, {.reply = response(), .fault = true});
    c.set(5, 0);
    compare(*s, run, {.reply = response(), .fault = true});
    c.put32(task + 0x6328, 0);
    compare(*s, run, {.reply = response(), .fault = true});
    compare(*s, run, {.reply = [](State&, Word, unsigned) -> Word { return 0; }, .fault = true});
    report(move_entry, 175,
           {member_list, injury, manager_entry, load, update_club, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
}
} // namespace cm::checks::training
