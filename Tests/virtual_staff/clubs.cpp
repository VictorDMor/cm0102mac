#include "matches.hpp"
#include "compat/virtual_staff/club.hpp"

namespace cm::checks::virtuals {
namespace {
using namespace matches;
constexpr Word moved = cells + 0xd0;
struct Club {
    Word index, displaced;
    bool present;
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        switch (target) {
        case next:
            return read_next(c);
        case assigned:
            require(c.r(3) == manager && c.r(4) == home, "Club query");
            return present ? 0xaa0000ff : 0xff000000;
        case bases:
            if (c.r(5))
                require(c.r(4) == 0xfffffffeu && c.r(6) == Word(displaced == home), "Match side");
            else
                require(!c.r(6), "Club side");
            reserve_ids(c);
            break;
        case move:
            c.put32(moved, c.r(5) - 71);
            require(c.r(4) == c.u32(slots + index * 4) && c.r(5) == c.r(6) + 28, "Displaced club");
            break;
        case team_release:
            require(c.r(4) == displaced && !c.r(5), "Abandoned club");
            c.put32(moved, 0xffff);
            break;
        case fill:
            check_ids(c, home, index);
            require(!c.r(7) && !c.r(8) && !present, "Club already filled");
            break;
        default:
            throw std::runtime_error("Unexpected club assignment");
        }
        return 0xd1150000 + n;
    }
};
auto reservation(Word index, Word old, bool match, Word alternate) {
    auto s = setup(assign);
    guest::Cpu c(*s);
    c.put16(primary + 0x2c58, 0xffff);
    c.put32(primary - 0x2c0 + 4, index == 16 ? 0 : profile);
    c.put32(profile, 99 - index);
    c.put32(slots + 4 * index, old);
    c.put32(list + 4, match ? first : 0);
    if (alternate < 17) c.put32(slots + 4 * alternate, old);
    c.put32(moved, 0xbbbbaaaa);
    return s;
}
} // namespace

void check_clubs() {
    using namespace matches;
    for (Word slot : {0u, 3u, 16u, 0xffffffffu}) {
        for (Word old : {0u, home, away, other})
            for (bool present : {true, false}) {
                for (bool match : {false, true})
                    for (Word alternate : {15u, 16u, 17u}) {
                        auto state = reservation(slot, old, match, alternate);
                        const Club reply{slot, old, present};
                        auto result = suite.compare(*state, owner::prepare_club,
                                                    {.reply = reply, .mutation = match, .repeat_unobserved = true});
                        guest::Cpu c(*result);
                        const Word replacement = (!old || (old == home && present))      ? 0xbbbbaaaau
                                                 : match && (old == home || old == away) ? 0xfffffffeu
                                                 : alternate == 15                       ? 15u
                                                                                         : 0xffffu;
                        require(c.u32(slots + 4 * slot) == home && c.u32(moved) == replacement,
                                "Wrong club reservation");
                    }
            }
    }
    const Club reply{3, home, false};
    auto game_slot = reservation(3, home, true, 15);
    for (unsigned i = 1; i <= 8; ++i) suite.compare(*game_slot, owner::prepare_club, {.reply = reply, .stop_at = i});
    for (Word alternate : {15u, 16u}) {
        auto s = reservation(3, home, false, alternate);
        for (unsigned i = 1; i <= (alternate == 15 ? 7u : 6u); ++i)
            suite.compare(*s, owner::prepare_club, {.reply = reply, .stop_at = i});
    }
    suite.compare(*game_slot, owner::prepare_club,
                  {.reply =
                       [&](State& st, Word t, unsigned n) {
                           guest::Cpu c(st);
                           if (t == bases && c.r(5)) c.put32(slots + 12, other);
                           return reply(st, t, n);
                       },
                   .mutation = true});
    suite.compare(*game_slot, owner::prepare_club,
                  {.reply = reply, .change = [](State& st, Effects& e, Word at, unsigned) {
                       if (!e.mutated && at == list + 4) {
                           e.mutated = true;
                           guest::Cpu(st).put32(list + 4, second);
                       }
                   }});
    guest::Cpu c(*game_slot);
    c.put32(second, invalid);
    suite.compare(*game_slot, owner::prepare_club, {.reply = reply, .fault = true});
    c.put32(primary - 0x2c0 + 4, invalid);
    suite.compare(*game_slot, owner::prepare_club, {.reply = reply, .fault = true});
    suite.report(assign, 133, {next, assigned, bases, move, team_release, fill});
}
} // namespace cm::checks::virtuals
