#include "fixture.hpp"
#include "compat/training/edit/roster.hpp"

namespace cm::checks::edit {
namespace {
namespace owner = cm::aot::training::edit;

void change_coaches() {
    auto state = input(coaches);
    guest::Cpu c(*state);
    for (unsigned k = 0; k < 72; ++k) c.put8(grid + k, 7 + k * 5);
    for (Word from : {grid, draft + 0x818, draft + 0x814, draft + 0x81c}) {
        c.set(4, from);
        auto move = [from](State& s, Word entry, unsigned) -> Word {
            guest::Cpu cpu(s);
            require(entry == 0x1077fc28 && cpu.r(3) == from && cpu.r(4) == draft + 0x818 && cpu.r(5) == 72,
                    "coach grid move");
            const auto data = s.memory.copy_out(from, 72);
            s.memory.copy_in(cpu.r(4), data);
            cpu.put32(cpu.sp() + 0x14, 0x7a7b4455);
            return 0x654321;
        };
        auto out =
            suite.compare(*state, owner::change_coaches, {.reply = move, .mutation = true, .repeat_unobserved = true});
        require(out->r<4>(8) == 0x7a7b4455 && out->r<4>(12) == 0x654321 && out->memory.read<1>(draft + 0x86b) == 1 &&
                    out->memory.copy_out(draft + 0x818, 72) == state->memory.copy_out(from, 72),
                "coach grid publication");
    }
    suite.compare(*state, owner::change_coaches, {.stop_at = 1});
    c.set(3, end - 0x86b);
    suite.compare(*state, owner::change_coaches, {.reply = reply, .fault = true});
    suite.report(coaches, 17, {0x1077fc28});
}

void count_only() {
    auto state = input(count);
    guest::Cpu c(*state);
    for (int n = -128; n < 128; ++n) {
        c.set(4, Word(0x5ae00 + n));
        c.put8(draft + 0x860, n + 10);
        const auto service = [n](State& s, Word entry, unsigned) -> Word {
            guest::Cpu cpu(s);
            const auto expected = draft + 0x190 + Word(n == -1 ? 9 : n) * 152;
            require(entry == 0x103d6200 && cpu.r(3) == expected && !cpu.r(4) && cpu.r(5) == draft && !cpu.r(6),
                    "count arguments");
            return 0x1234ff80;
        };
        auto out =
            suite.compare(*state, owner::count, {.reply = service, .mutation = true, .repeat_unobserved = n == -1});
        require(out->r<4>(12) == 0x1234ff80, "count truncation");
    }
    for (auto request : {7u, 0xffu}) {
        c.set({{3, draft}, {4, request}});
        suite.compare(*state, owner::count, {.stop_at = 1});
        c.set(3, end - 0x860);
        suite.compare(*state, owner::count, {.reply = reply, .fault = request == 0xff});
    }
    suite.report(count, 26, {0x103d6200});
}

void listing() {
    auto state = input(roster);
    guest::Cpu c(*state);
    for (const auto output : {0u, grid, draft + 0x860, draft + 0x85d, draft + 0x880})
        for (int n = -128; n < 128; ++n) {
            c.set({{4, output}, {5, Word(0x74f00 + n)}});
            c.put8(draft + 0x860, n);
            const auto service = [=](State& s, Word entry, unsigned) -> Word {
                guest::Cpu cpu(s);
                require(entry == 0x103d6200 && cpu.r(4) == (output ? draft + 0x870 : 0) && cpu.r(5) == draft &&
                            cpu.r(6) == (output ? Word(0x74f00 + n) : 0),
                        "list arguments");
                return 0x587100u + n;
            };
            auto out =
                suite.compare(*state, owner::roster, {.reply = service, .mutation = true, .repeat_unobserved = n == 0});
            require(out->r<4>(12) == std::uint8_t(n) && out->memory.read<1>(draft + 0x880) == std::uint8_t(n),
                    "count publication");
        }
    for (const auto output : {0u, grid}) {
        c.set(4, output);
        suite.compare(*state, owner::roster, {.stop_at = 1});
        suite.compare(*state, owner::roster, {.reply = reply, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                                  if (!e.mutated && at == draft + 0x880) {
                                                      e.mutated = true;
                                                      guest::Cpu(s).put8(at, 0xc7);
                                                  }
                                              }});
        for (auto off : {0x860, 0x880}) {
            c.set(3, end - off);
            suite.compare(*state, owner::roster, {.reply = reply, .fault = true});
        }
        c.set(3, draft);
    }
    suite.compare(*state, owner::roster, {.reply = reply, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                              if (!e.mutated && at == grid) {
                                                  e.mutated = true;
                                                  guest::Cpu(s).put32(grid, other);
                                                  guest::Cpu(s).put8(draft + 0x860, 0xfd);
                                              }
                                          }});
    c.set(4, end);
    suite.compare(*state, owner::roster, {.fault = true});
    suite.report(roster, 38, {0x103d6200});
}

void assignments() {
    auto state = input(assign);
    guest::Cpu c(*state);
    for (Word needle : {0u, 0x8155u, 0xffffffffu}) {
        for (unsigned n = 0; n <= 50; ++n) {
            c.set({{4, needle}, {5, 0x44ffu - n}});
            for (unsigned i = 0; i < 50; ++i) c.put32(draft + i * 8, i >= n ? needle : 3 + i);
            auto out = suite.compare(*state, owner::reassign, {.mutation = true, .repeat_unobserved = n >= 49});
            require(out->memory.read<1>(draft + 0x86b) == (n != 50), "dirty flag on miss");
            if (n < 50) require(out->memory.read<1>(draft + 8 * n + 4) == 255 - n, "first match");
        }
    }
    suite.compare(*state, owner::reassign, {.change = [](State& s, Effects& e, Word at, unsigned) {
        if (at == draft && !e.mutated) {
            e.mutated = true;
            guest::Cpu(s).put32(draft + 8, 0xffffffff);
        }
    }});
    for (Word remain : {0u, 4u, 5u, 0x86bu}) {
        c.set({{3, end - remain}, {4, 0}});
        suite.compare(*state, owner::reassign, {.fault = true});
    }
    suite.report(assign, 19, {});
}
} // namespace
void check_roster() {
    change_coaches();
    count_only();
    listing();
    assignments();
}
} // namespace cm::checks::edit
