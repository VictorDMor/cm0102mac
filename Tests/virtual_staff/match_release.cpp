#include "matches.hpp"
#include "compat/virtual_staff/release.hpp"

namespace cm::checks::virtuals {
namespace {
using namespace matches;
constexpr Word erased = cells + 0x1c, place = 0x98, last = place + 49 * 4;
Word detach(State& s, Word target, unsigned n) {
    guest::Cpu c(s);
    switch (target) {
    case next:
        return read_next(c);
    case erase:
        require(c.r(3) == list && c.r(4) == second, "Delete wrong fixture");
        c.put32(erased, c.r(4));
        break;
    case bases:
        require(!c.r(5) && !c.r(6), "Club reservation expected");
        reserve_ids(c);
        break;
    case move: {
        const auto slot = c.r(5) - 71;
        require(slot < 17, "Unreserved team");
        check_ids(c, c.u32(slots + slot * 4), slot);
        break;
    }
    case notify:
        require(c.r(7) == 1 && c.r(6) <= 1, "Detach player");
        break;
    default:
        throw std::runtime_error("Unexpected fixture release");
    }
    return 0xaa100a00 + n;
}
auto recorded(Word one, Word two, bool linked) {
    auto result = setup(release);
    guest::Cpu c(*result);
    c.put32(list + 4, linked ? first : 0);
    c.put32(slots, one);
    c.put32(slots + 16 * 4, two);
    for (Word team : {home, away}) {
        c.put32(team + place, profile);
        c.put32(team + last, player);
    }
    return result;
}
} // namespace
void check_match_release() {
    using namespace matches;
    for (Word a : {0u, home, away, other})
        for (Word b : {0u, home, away, other})
            for (bool found : {false, true}) {
                auto input = recorded(a, b, found);
                auto result = suite.compare(*input, owner::release_match,
                                            {.reply = detach, .mutation = found, .repeat_unobserved = true});
                guest::Cpu c(*result);
                require(c.u32(erased) == (found ? second : 0), "Removed wrong fixture");
                for (Word team : {home, away})
                    require(c.u32(team + place) == profile &&
                                c.u32(team + last) == ((a == team || b == team) ? player : 0),
                            "Released wrong squad");
            }
    for (Word a : {0u, home}) {
        auto input = recorded(a, a ? away : 0, true);
        for (unsigned i = 1; i <= 7; ++i) suite.compare(*input, owner::release_match, {.reply = detach, .stop_at = i});
    }
    auto input = recorded(home, home, true);
    guest::Cpu c(*input);
    c.put32(game + 0x20, home);
    c.put32(second, past);
    suite.compare(*input, owner::release_match, {.reply = detach, .mutation = true});
    c.put32(slots + 64, 0);
    auto combined = suite.compare(*input, owner::release_match, {.reply = detach, .mutation = true});
    require(!guest::Cpu(*combined).u32(home + last), "Single reservation restored twice");
    auto live = recorded(0, away, false);
    suite.compare(*live, owner::release_match,
                  {.reply =
                       [](State& s, Word t, unsigned n) {
                           guest::Cpu c(s);
                           if (t == bases) c.put32(slots + 64, other);
                           if (t == notify) {
                               if (c.r(6)) {
                                   c.put32(tactic, 0x777);
                                   c.put32(game + 0x1c, other);
                                   c.put32(home + last, profile);
                               } else
                                   require(c.r(3) == 0x777 && c.r(4) == other && c.r(5) == profile,
                                           "Stale team or position");
                           }
                           return detach(s, t, n);
                       },
                   .mutation = true});
    suite.compare(*live, owner::release_match,
                  {.reply = detach, .change = [](State& st, Effects& e, Word at, unsigned) {
                       if (!e.mutated && at == player) {
                           e.mutated = true;
                           guest::Cpu(st).put32(people, 101);
                       }
                   }});
    guest::Cpu(*live).put32(home + last, invalid);
    suite.compare(*live, owner::release_match, {.reply = detach, .fault = true});
    c.put32(list + 4, invalid);
    suite.compare(*input, owner::release_match, {.reply = detach, .fault = true});
    suite.report(release, 140, {next, erase, bases, move, notify});
}
} // namespace cm::checks::virtuals
