#include "fixture.hpp"
#include "cases.hpp"
#include "compat/training/positions.hpp"
#include "compat/training/retraining.hpp"

namespace cm::checks::training {
void check_append() {
    auto append = owner::append_position;
    const auto answer = [](Word roles, Word destination = table) -> Reply {
        return [=](State& s, Word target, unsigned n) {
            guest::Cpu c(s);
            switch (target) {
            case positions_entry:
                require(c.r(3) == player, "current roles");
                return roles;
            case grow:
                require(c.r(3) == table && c.r(4) == 8 * c.u32(capacity_cell), "resize");
                return destination;
            case alloc:
                require(c.r(3) == 8 * c.u32(capacity_cell), "new capacity");
                return destination;
            case sort_rows:
                require(c.r(3) == c.u32(base_cell) && c.r(4) == c.u32(used_cell) && c.r(5) == 8 && c.r(6) == comparison,
                        "sort arguments");
                return Word(0x42);
            default:
                return reply(s, target, n);
            }
        };
    };
    for (int size : {0, 1, 3})
        for (int capacity : {size, size + 1})
            for (Word roles : {0u, 2u, 1u, 0x8000u, 0x123400fcu, 0x3456ffffu}) {
                auto s = position_table(add_entry, size, capacity);
                guest::Cpu c(*s);
                c.set(4, row);
                c.put8(flags_at, 0x51);
                const bool added = (roles & 0x8001) == 0;
                const auto result = compare(*s, append, {.reply = answer(roles), .mutation = true});
                require(result->memory.read<1>(flags_at) == (added ? 0x59 : 0x51) &&
                            result->memory.read<4>(used_cell) == Word(size + added) &&
                            result->memory.read<4>(capacity_cell) ==
                                Word(capacity + (added && size == capacity ? 10 : 0)),
                        "position growth");
                if (added) require(result->memory.read<8>(table + 8 * size) == s->memory.read<8>(row), "position copy");
            }
    for (int size : {0, 1}) {
        auto s = position_table(add_entry, size, size);
        s->wr<4>(16, row);
        const auto failed = compare(*s, append, {.reply = answer(0, 0)});
        require(!failed->memory.read<1>(running) && !failed->memory.read<4>(base_cell) &&
                    failed->memory.read<4>(capacity_cell) == Word(size + 10),
                "allocation failure");
        for (unsigned n = 1; n <= 6; ++n) compare(*s, append, {.reply = answer(0, 0), .stop_at = n});
        compare(*s, append, {.reply = answer(0, 0x56000000), .fault = true});
        compare(*s, append, {.reply = answer(0), .stop_on = sort_rows});
        compare(*s, append, {.reply = answer(0, table + 2)});
        const auto later =
            compare(*s, append, {.reply = answer(0), .change = [](State& st, Effects& e, Word at, unsigned) {
                                     if (!e.mutated && at == row + 7) {
                                         e.mutated = true;
                                         st.memory.write<4>(row, staff_id + 1);
                                         st.memory.write<4>(staff + 0x70 + 0x14, player + 72);
                                         st.memory.write<4>(player + 72, 0);
                                     }
                                 }});
        require(later->memory.read<1>(assignments + 6) == 8, "post-sort assignment");
    }
    report(add_entry, 99, {positions_entry, alloc, grow, sort_rows, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
}

void check_find() {
    const auto find = owner::find_positions;
    const auto answer = [](Word hit) -> Reply {
        return [=](State& s, Word t, unsigned n) {
            guest::Cpu c(s);
            if (t == search) {
                require(c.u32(c.r(3)) == staff_id && c.r(4) == table && c.r(6) == 8 && c.r(7) == comparison,
                        "position search arguments");
                return hit;
            }
            if (t == key_compare) {
                const auto b = c.u32(c.r(4));
                return c.u32(c.r(3)) - b;
            }
            return reply(s, t, n);
        };
    };
    for (int size : {1, 2, 4, 9})
        for (int begin : {0, 1})
            for (int tail : {0, 1})
                for (int i = begin; i < size - tail; ++i) {
                    auto s = position_table(find_entry, size, size);
                    if (begin) s->memory.write<4>(table, 1);
                    if (tail) s->memory.write<4>(table + (size - 1) * 8, 6);
                    auto result = compare(*s, find, {.reply = answer(table + i * 8), .mutation = true});
                    require(result->r<4>(12) == Word(size - begin - tail) &&
                                result->memory.read<4>(out) == table + 8 * begin,
                            "range of equal keys");
                }
    for (Word flags : {0u, 4u, 7u, 8u, 0xbdu, 0xffu}) {
        auto s = position_table(find_entry, 4, 4);
        s->memory.write<1>(flags_at, flags);
        const auto result = compare(*s, find, {.reply = answer(0), .mutation = true});
        require(!result->r<4>(12) && result->memory.read<4>(out) == 0xfdfd3456, "miss preserves output");
    }
    for (int i = 0; i < 3; ++i) {
        auto s = position_table(find_entry, 4, 4);
        if (i == 2)
            s->memory.write<4>(staff + 0x14, 0);
        else
            s->wr<4>(16 + 4 * i, 0);
        compare(*s, find, {.reply = reply});
        for (unsigned n = 1; n <= 4; ++n) compare(*s, find, {.reply = reply, .stop_at = n});
    }
    auto s = position_table(find_entry, 4, 4);
    for (unsigned n = 1; n <= 8; ++n) compare(*s, find, {.reply = answer(table + 24), .stop_at = n});
    const auto shortened =
        compare(*s, find, {.reply = answer(table + 16), .on_write = [](State& st, Effects& e, Word at, unsigned) {
                               if (at == out) {
                                   e.mutated = true;
                                   st.memory.write<4>(used_cell, 1);
                               }
                           }});
    require(shortened->r<4>(12) == 1, "live upper bound");
    s->wr<4>(20, 0x55500000);
    compare(*s, find, {.reply = answer(table + 24), .fault = true});
    s->memory.write<4>(player, 0x10821080);
    compare(*s, find, {.fault = true});
    report(find_entry, 139, {search, key_compare, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
}

void check_prune() {
    const auto prune = owner::prune_positions;
    const auto sort = [](State& s, Word t, unsigned) -> Word {
        guest::Cpu c(s);
        require(t == sort_rows && c.r(3) == table && c.r(4) == c.u32(used_cell) && c.r(5) == 8 && c.r(6) == comparison,
                "sort after prune");
        return 0;
    };
    for (int size = 0; size <= 6; ++size)
        for (int zero = 0; zero < (1 << size); ++zero) {
            auto s = position_table(prune_entry, size, 8);
            guest::Cpu c(*s);
            std::vector<std::uint64_t> rows;
            for (int i = 0; i < size; ++i) {
                c.put32(table + 8 * i, 100 + i);
                c.put8(table + 8 * i + 7, zero >> i & 1 ? 0 : 0x80 + i);
                rows.push_back(s->memory.read<8>(table + 8 * i));
            }
            for (unsigned i = 0; i < rows.size(); ++i)
                if (!std::uint8_t(rows[i])) {
                    rows[i] = rows.back();
                    rows.pop_back();
                }
            const auto result = compare(*s, prune, {.reply = sort, .mutation = true});
            require(result->memory.read<4>(used_cell) == rows.size(), "pruned count");
            for (unsigned i = 0; i < rows.size(); ++i)
                require(result->memory.read<8>(table + 8 * i) == rows[i], "pruned rows");
        }
    auto s = position_table(prune_entry, 3, 3);
    s->memory.write<1>(table + 7, 0);
    compare(*s, prune, {.stop_at = 1});
    s->memory.write<4>(used_cell, 30000);
    compare(*s, prune, {.fault = true});
    report(prune_entry, 41, {sort_rows});
}
void check_developed() {
    const auto test = owner::has_developed_position;
    const auto answer = [](Word n) -> Reply {
        return [=](State& st, Word t, unsigned) {
            require(t == find_entry, "wrong range lookup");
            st.memory.write<4>(st.r<4>(20), table);
            return n;
        };
    };
    for (Word n : {0u, 1u, 4u, 0xffffffffu})
        for (int progress : {-128, -1, 0, 49, 50, 51, 127}) {
            auto s = position_table(developed_entry, 4, 4);
            for (unsigned j = 0; j < 4; ++j)
                s->memory.write<1>(table + 8 * j + 7, std::uint8_t(j == 2 ? progress : 50));
            const auto checked = compare(*s, test, {.reply = answer(n), .mutation = true});
            require(checked->r<4>(12) == (n == 4 && progress > 50), "position threshold");
        }
    auto s = position_table(developed_entry, 4, 4);
    compare(*s, test, {.stop_at = 1});
    compare(*s, test, {.reply = reply, .fault = true});
    report(developed_entry, 29, {find_entry});
}

void check_retraining() {
    const auto run = owner::sync_positions;
    const auto plan = [](int size, Word first = table, Word schedule = schedule_at, bool redirect = false) -> Reply {
        return [=](State& st, Word target, unsigned n) -> Word {
            guest::Cpu c(st);
            require(c.r(3) == task, "retraining root");
            if (target == find_entry) {
                require(c.r(4) == staff && c.r(5) == c.sp() + 0x38, "retraining search");
                c.put32(c.r(5), first);
                return size;
            }
            if (target == schedule_entry) return schedule;
            if (target == direction_entry) {
                if (redirect && n == 3) {
                    c.put32(c.sp() + 0x38, table + 0x80);
                    c.put16(focus, 0x0802);
                }
                c.put8(c.r(4) + 7, c.r(5) ? 63 : 0xc1);
            } else {
                require(target == add_entry && c.r(4) == c.sp() + 0x3c && c.u8(c.r(4) + 7) == 63, "new position");
                const Word at = out + c.u32(out) * 4 + 4;
                c.put32(at, c.u16(c.r(4) + 4));
                c.put32(out, c.u32(out) + 1);
            }
            return 0x1234 + n;
        };
    };
    const auto setup = [](Word mask, int progress) {
        auto s = roster(0, 1);
        s->pc = position_update;
        guest::Cpu c(*s);
        c.put16(focus, mask);
        c.put32(staff, staff_id);
        unsigned i = 0;
        for (Word current : {1, 2, 128, 512, 0x4000, 0x2000, 0, 0x8081, 0xffff}) {
            c.put16(table + 8 * i + 4, current);
            c.put8(table + 8 * i + 7, progress);
            ++i;
        }
        c.put8(stack - 0x70 + 0x43, 0xe7);
        return s;
    };
    for (Word mask :
         {0, 1, 2, 3, 4, 0x81, 0x180, 0x200, 0x400, 0x4080, 0x2000, 0x4000, 0x6000, 0x6010, 0x8081, 0xffff}) {
        for (int size : {-1, 0, 1, 4, 9})
            for (int progress : {-128, -1, 0, 1, 127}) {
                auto s = setup(mask, progress);
                const auto result = compare(*s, run, {.reply = plan(size), .mutation = true});
                if (size <= 0) {
                    Word added = 0;
                    for (auto part : {mask & 0x207f, mask & 0x4a80})
                        if (part && part != 0x2000 && part != 0x4000) {
                            ++added;
                            require(result->memory.read<4>(out + 4 * added) == part, "wrong retraining target");
                        }
                    require(result->memory.read<4>(out) == added, "wrong retraining count");
                }
            }
    }
    auto s = setup(0x804, 1);
    for (unsigned n = 1; n <= 10; ++n) compare(*s, run, {.reply = plan(4), .stop_at = n});
    compare(*s, run, {.reply = plan(4, table, schedule_at, true), .repeat_unobserved = true});
    compare(*s, run, {.reply = plan(4), .change = [](State& st, Effects& e, Word at, unsigned) {
                          if (at == table + 7 && !e.mutated) {
                              e.mutated = true;
                              guest::Cpu(st).put16(focus, 0x200);
                          }
                      }});
    compare(*s, run, {.reply = plan(4, 0), .fault = true});
    compare(*s, run, {.reply = plan(4, table, 0), .fault = true});
    compare(*s, run, {.reply = plan(4, fixture + 0x1fffa), .fault = true});
    s = setup(0x8080, -1);
    s->wr<4>(16, 0);
    compare(*s, run,
            {.reply = [](State& st, Word t, unsigned) -> Word {
                 if (t == find_entry) {
                     guest::Cpu c(st);
                     c.put32(c.r(5), table);
                     return 0;
                 }
                 return schedule_at;
             },
             .fault = true});
    report(position_update, 118, {find_entry, schedule_entry, direction_entry, add_entry});
}
} // namespace cm::checks::training
