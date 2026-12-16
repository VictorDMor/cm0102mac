#include "fixture.hpp"
#include "cases.hpp"
#include "compat/training/selection.hpp"
#include "compat/training/player.hpp"
#include "compat/training/progression.hpp"
#include "compat/training/initialization.hpp"

namespace cm::checks::training {
void check_managers() {
    for (const Word entry : {manager_entry, info_entry}) {
        const auto rewrite = entry == manager_entry ? owner::manager_schedule : owner::manager_record;
        for (int k : {-1, 0, 1, 15, 16, 17}) {
            auto s = input(entry);
            guest::Cpu c(*s);
            c.put32(coach, Word(89 - k));
            for (const int choice : {-128, -1, 0, 1, 9, 10, 127}) {
                c.set(5, 0xbeef0000u | std::uint8_t(choice));
                const auto result = compare(*s, rewrite, {.reply = reply, .mutation = true});
                const auto want = k < 0 || k > 15 ? 0u
                                  : entry == manager_entry
                                      ? task + 152 * (7 + 10 * k + (choice >= 0 && choice < 10 ? choice : 1))
                                      : task + 0x6338 + 72 * k;
                require(result->r<4>(12) == want && result->memory.read<1>(running) == (want != 0), "manager outcome");
            }
            if (k == -1)
                for (unsigned n = 1; n <= 4; ++n) compare(*s, rewrite, {.reply = reply, .stop_at = n});
        }
        auto s = input(entry);
        guest::Cpu c(*s);
        c.set(4, 0);
        compare(*s, rewrite, {.reply = reply, .fault = entry == manager_entry});
        c.set(4, 0x34506000);
        compare(*s, rewrite, {.fault = true});
        for (Word sp : {stack - 0x3fc4, stack - 0x3ffc, stack + 0xff8, stack + 0x1004}) {
            auto other = input(entry);
            other->wr<4>(4, sp);
            compare(*other, rewrite, {.fault = true});
        }
        report(entry, entry == manager_entry ? 56 : 74, {0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
    }
}

void check_player() {
    const auto rewrite = owner::player_schedule;
    const auto responses = [](int stage, Word initial = contract, Word current = contract + 8) -> Reply {
        return [=](State& s, Word t, unsigned n) -> Word {
            if (t == contract_entry || t == stage_entry) {
                require(s.r<4>(16) == staff, "Wrong staff argument");
                require(s.r<4>(12) == fixture + (t == contract_entry ? 0x740 : 0x700), "Wrong service argument");
                if (t == contract_entry) return n == 1 ? initial : current;
                return 0xa5feab00u | std::uint8_t(stage);
            }
            return reply(s, t, n);
        };
    };
    for (int k : {-1, 0, 1, 15, 16, 17})
        for (int choice : {-128, -1, 0, 1, 9, 10, 127}) {
            auto s = roster(k, choice);
            for (int stage : {-1, 0, 1, 2, 3, 127}) {
                const auto result =
                    compare(*s, rewrite, {.reply = responses(stage), .mutation = true, .repeat_unobserved = true});
                const int index = k >= 16 ? (stage == 2 ? 0 : choice)
                                          : 7 + 10 * k + (choice < 0 || choice >= 10 || stage == 2 ? 1 : choice);
                require(result->r<4>(12) == (k < 0 ? 0u : task + 152 * index) &&
                            result->memory.read<1>(running) == (k >= 0) && result->memory.read<4>(last) == contract + 8,
                        "selection");
            }
        }
    for (int k : {-1, 0, 16})
        for (int stage : {1, 2}) {
            auto s = roster(k, 5);
            for (unsigned n = 1; n <= (k < 0 ? 7u : 3u); ++n)
                compare(*s, rewrite, {.reply = responses(stage), .stop_at = n});
            auto missing = compare(*s, rewrite, {.reply = responses(stage, 0)});
            require(missing->r<4>(12) == task + (stage == 2 ? 0 : 5 * 152) && !missing->memory.read<4>(last),
                    "free agent");
            guest::Cpu c(*s);
            c.put32(club + 0x90, 0);
            compare(*s, rewrite, {.reply = responses(stage)});
            c.put32(club + 0x90, coach);
            const auto changed = compare(*s, rewrite, {.reply = responses(stage, contract, 0), .fault = true});
            require(!changed->memory.read<4>(last), "lost second contract");
            c.put32(task + 0x6328, 0x33ab0910u - 8u * 0x10821080u);
            c.put32(player, 0x10821080);
            const auto lookup = compare(*s, rewrite, {.reply = responses(stage), .fault = stage != 2});
            if (stage != 2 && k >= 16)
                require(Word(lookup->r<4>(0) + lookup->r<4>(16)) == 0x33ab0910, "Reading lookup");
        }
    for (Word arg : {0u, staff}) {
        auto s = roster(1, 8);
        s->wr<4>(16, arg);
        s->memory.write<4>(staff + 0x14, 0);
        compare(*s, rewrite, {.reply = reply});
        for (unsigned n = 1; n <= 4; ++n) compare(*s, rewrite, {.reply = reply, .stop_at = n});
    }
    for (Word offset : {0x7ba0u, 0x7b7cu, 0x7b78u, 0x7be8u, 0x7be4u}) {
        auto s = roster(1, 8);
        s->memory.write<4>(toc - offset, 0);
        compare(*s, rewrite, {.reply = responses(1), .fault = true});
    }
    for (int stage : {1, 2}) {
        auto s = roster(6, 7);
        const auto changed = compare(
            *s, rewrite, {.reply = responses(stage), .change = [](State& state, Effects& effects, Word at, unsigned) {
                              if (at == fixture + 8) {
                                  effects.mutated = true;
                                  state.memory.write<4>(coach, 73);
                              }
                          }});
        require(!changed->r<4>(12) && !changed->memory.read<1>(running), "manager changed across injury query");
        s->memory.map(0, 0x1000);
        s->memory.write<4>(0x90, coach);
        const auto lost = compare(*s, rewrite, {.reply = responses(stage, contract, 0)});
        require(lost->r<4>(12) == task + 152 * (7 + 60 + (stage == 2 ? 1 : 7)) && !lost->memory.read<4>(last),
                "second club dereference");
    }
    report(schedule_entry, 179, {contract_entry, stage_entry, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
}

void check_progression() {
    auto s = input(weekly);
    guest::Cpu c(*s);
    for (int day : {-32768, -32767, -15, -14, -8, -7, -6, -3, -1, 0, 1, 5, 6, 7, 8, 14, 365, 366, 32766, 32767})
        for (int n : {0, 1, 32768, 65535}) {
            c.put16(coach, day);
            c.put16(task + 0x67b8, n);
            const auto result = compare(*s, owner::advance_week, {.mutation = true});
            require(result->memory.read<2>(task + 0x67b8) == std::uint16_t(n + (day % 7 == 0)), "week counter");
        }
    for (Word bad : {0u, fixture + 0x1ffff}) {
        c.set(4, bad);
        compare(*s, owner::advance_week, {.fault = true});
    }
    c.set({{4, coach}, {3, 0}});
    c.put16(coach, 0);
    compare(*s, owner::advance_week, {.fault = true});
    report(weekly, 15, {});

    s->pc = limit_entry;
    constexpr auto lo = fixture + 28, hi = fixture + 29;
    c.set({{3, task}, {6, hi}, {7, lo}});
    for (int n = -128; n <= 127; ++n) {
        c.put8(coach + 0x67, n);
        c.put8(coach + 0x64, -1 - n);
        const auto result = compare(*s, owner::adjustment_limits, {.mutation = true});
        require(std::int8_t(result->memory.read<1>(lo)) == n / 3 - 6 &&
                    std::int8_t(result->memory.read<1>(hi)) == (-1 - n) / 3,
                "limits");
    }
    for (const auto x : {hi, coach + 0x64, coach + 0x67}) {
        c.set(7, x);
        compare(*s, owner::adjustment_limits);
    }
    for (unsigned r : {4, 6, 7}) {
        const auto keep = c.r(r);
        c.set(r, 0);
        compare(*s, owner::adjustment_limits, {.fault = true, .repeat_unobserved = true});
        c.set(r, keep);
    }
    report(limit_entry, 16, {});

    s->pc = compare_entry;
    constexpr std::array<Word, 6> keys{0, 1, 4, 0x7fffffff, 0x80000000, 0xffffffff};
    c.set({{3, task + 1}, {4, coach + 3}});
    for (auto a : keys)
        for (auto b : keys) {
            c.put32(task + 1, a);
            c.put32(coach + 3, b);
            const auto result = compare(*s, owner::compare_keys, {.mutation = true});
            require(result->r<4>(12) == a - b, "key comparison");
        }
    c.set(3, c.r(4));
    compare(*s, owner::compare_keys);
    for (unsigned r : {3, 4}) {
        c.set(r, 0);
        compare(*s, owner::compare_keys, {.fault = true});
    }
    report(compare_entry, 4, {});
}

void check_initialization() {
    const auto allocate = owner::allocate_assignments;
    const auto allocate_reply = [](Word pointer) -> Reply {
        return [=](State& s, Word target, unsigned n) -> Word {
            if (target != 0x10775200) return reply(s, target, n);
            require(s.r<4>(16) == 8, "allocation width");
            return pointer;
        };
    };
    for (int total : {-1, 0, 1, 2, 7, 8})
        for (int grade : {-128, -1, 0, 14, 15, 16, 127}) {
            auto s = player_table(total);
            s->memory.write<1>(player + 15, std::uint8_t(grade));
            auto result = compare(*s, allocate, {.reply = allocate_reply(assignments), .mutation = true});
            for (int i = 0; i < 8; ++i) {
                const Word expected = i >= total ? 255 : i == 0 && grade < 15 ? 1 : 6;
                require(result->memory.read<4>(assignments + 8 * (7 - i)) == ((expected << 24) | 0xabcdef) &&
                            result->memory.read<4>(assignments + 8 * (7 - i) + 4) ==
                                (i >= total ? 0x55afff44 : 0x55affb44),
                        "assignment bytes");
            }
        }
    {
        auto s = player_table(2);
        compare(*s, allocate, {.reply = allocate_reply(0)});
        for (unsigned n = 1; n <= 5; ++n) compare(*s, allocate, {.reply = allocate_reply(0), .stop_at = n});
        compare(*s, allocate, {.reply = allocate_reply(0x45670000), .fault = true});
        auto redirected =
            compare(*s, allocate,
                    {.reply = allocate_reply(assignments), .on_write = [](State& st, Effects& eff, Word at, unsigned) {
                         if (!eff.mutated && at == assignments + 7 * 8 + 6) {
                             eff.mutated = true;
                             st.memory.write<4>(players_count, 1);
                             st.memory.write<4>(player, 0);
                             st.memory.write<4>(task + 0x6328, team);
                         }
                     }});
        require(redirected->memory.read<1>(team) == 1 && redirected->memory.read<1>(assignments + 7 * 8) == 0xff &&
                    redirected->memory.read<1>(assignments + 6 * 8) == 0xff,
                "live assignment inputs");
        s->memory.write<4>(list_cell, 0);
        compare(*s, allocate, {.reply = allocate_reply(assignments), .fault = true});
    }
    report(allocation, 80, {0x10775200, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60});

    auto reset = owner::reset_coaches;
    const auto clear = [](State& st, Word target, unsigned n) -> Word {
        guest::Cpu c(st);
        const auto address = c.r(3);
        require(target == 0x10778300 && address == task + 0x633c + (n - 1) * 12 && !c.r(4) && c.r(5) == 5,
                "coach fill");
        for (Word i = 0; i < 5; ++i) c.put8(address + i, 0);
        return address;
    };
    for (Word pattern : {0x5au, 0x7fu, 0x80u, 0xffu}) {
        auto s = input(coach_init);
        for (Word j = 0; j < 1154; ++j) s->memory.write<1>(task + 0x6338 + j, pattern);
        const auto result = compare(*s, reset, {.reply = clear, .mutation = true});
        for (Word j = 0; j < 1154; ++j)
            require(result->memory.read<1>(task + 0x6338 + j) == (j >= 1152 || j % 12 >= 9 ? pattern
                                                                  : j % 12 < 4             ? 255u
                                                                                           : 0u),
                    "coach suffix");
    }
    auto s = input(coach_init);
    for (unsigned n = 1; n <= 96; ++n) compare(*s, reset, {.reply = clear, .stop_at = n});
    s->wr<4>(12, 0x40000000);
    compare(*s, reset, {.fault = true});
    report(coach_init, 30, {0x10778300});
}
} // namespace cm::checks::training
