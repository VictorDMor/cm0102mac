#include "fixture.hpp"
#include "compat/training/schedule/roster.hpp"

namespace cm::checks::schedule {
namespace {
constexpr Word rows = fixture + 0x2001, list = fixture + 0x2400, injuries = fixture + 0x2800;
constexpr Word sort_rows = 0x10768300, clear_list = 0x10738ca0, append = 0x10738d10, stage = 0x10187680;
constexpr auto run = cm::aot::training::schedule::list_players;
constexpr Word person = fixture + 0x2900;
auto players(int type, bool output, bool sort) {
    auto state = input(roster);
    guest::Cpu c(*state);
    c.set({{4, output ? list : 0}, {5, rows}, {6, sort ? 0x103d5f00u : 0}});
    c.put32(toc - 0x7ba0, injuries);
    c.put32(injuries, fixture + 0x3000);
    c.put32(plan, Word(-2));
    c.put8(plan + 0x15, type);
    for (Word i = 0; i < 50; ++i) {
        c.put32(rows + i * 8, i % 5 ? person + i : 0);
        c.put8(rows + i * 8 + 4, i % 3 ? 5 : 0xfe);
    }
    return state;
}
struct RosterServices {
    bool change = false;
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        switch (target) {
        case sort_rows:
            require(c.r(3) == rows && c.r(4) == 50 && c.r(5) == 8 && c.r(6) == 0x103d5f00, "sort arguments");
            if (change) c.put32(rows, person);
            break;
        case clear_list:
            require(c.r(3) == list, "list reset");
            c.put32(list, 0);
            break;
        case append: {
            const auto n = c.u32(list);
            require(c.r(3) == list && c.r(4) == rows + 8 * c.r(30) && c.r(5) == 8 && n < 50, "append arguments");
            c.put32(list + 4 + 4 * n, c.u32(c.r(4)));
            c.put32(list, n + 1);
            if (change && n == 2) {
                c.put32(plan, 5);
                c.put32(rows + 8 * 49, person);
            }
            break;
        }
        case stage:
            require(c.r(3) == c.u32(injuries) && c.r(4) == c.u32(rows + c.r(30) * 8), "stage arguments");
            if (change) {
                c.put32(injuries, c.r(3) + 4);
                if (c.r(30) > 12) c.put8(plan + 0x15, -1);
            }
            return c.r(30) % 2 ? 0x102 : 0xffffff82;
        default:
            throw std::runtime_error("unexpected roster service");
        }
        return 0; // Even a failed insertion counts.
    }
};
} // namespace
void check_roster() {
    for (bool sort : {false, true})
        for (bool output : {false, true})
            for (auto type : {-128, -1, 0, 1, 127}) {
                const auto s = players(type, output, sort);
                auto result =
                    suite.compare(*s, run, {.reply = RosterServices{}, .mutation = true, .repeat_unobserved = true});
                Word count = 0;
                for (Word i = 0; i < 50; ++i)
                    if (i % 5 && (type == -1 || i % 3 == 0 || (type == 0 && i % 2))) ++count;
                require(result->r<4>(12) == count && (!output || result->memory.read<4>(list) == count),
                        "roster count");
            }
    auto s = players(0, true, true);
    const auto previous = suite.totals[roster].calls;
    suite.compare(*s, run, {.reply = RosterServices{true}, .mutation = true});
    const auto calls = suite.totals[roster].calls - previous;
    for (unsigned i = 1; i <= calls; ++i) suite.compare(*s, run, {.reply = RosterServices{true}, .stop_at = i});
    suite.compare(*s, run, {.reply = RosterServices{}, .change = [](State& state, Effects& e, Word address, unsigned) {
                                if (address == rows + 8 && !e.mutated) {
                                    e.mutated = true;
                                    guest::Cpu(state).put8(address + 4, -2);
                                }
                            }});
    guest::Cpu(*s).set(6, 0);
    for (auto full : {false, true}) {
        guest::Cpu c(*s);
        for (Word i = 0; i != 50; ++i) {
            c.put32(rows + 8 * i, full ? person + i : 0);
            c.put8(rows + 8 * i + 4, -2);
        }
        auto out = suite.compare(*s, run, {.reply = RosterServices{}, .mutation = true});
        require(out->r<4>(12) == (full ? 50 : 0), "roster limits");
    }
    s = players(0, false, false);
    guest::Cpu c(*s);
    c.set(5, end - 8);
    suite.compare(*s, run, {.fault = true});
    c.set(5, rows);
    c.set(3, end);
    suite.compare(*s, run, {.fault = true});
    c.set(3, plan);
    c.put32(toc - 0x7ba0, end);
    suite.compare(*s, run, {.fault = true});
    suite.report(roster, 58, {sort_rows, clear_list, append, stage});
}
} // namespace cm::checks::schedule
