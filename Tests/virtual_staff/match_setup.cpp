#include "matches.hpp"
#include "compat/virtual_staff/fixture.hpp"

namespace cm::checks::virtuals {
namespace {
using namespace matches;
constexpr Word split = 0x10739890, context = 0x10768810, format = 0x1077b720, dialog = 0x10769b60;
struct Setup {
    Word chosen, user = 0;
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        switch (target) {
        case next:
            return read_next(c);
        case human:
            require(c.r(5) == 1 && !c.r(4) && !c.r(6) && !c.r(7), "Manager query");
            return c.r(3) == user ? 0x55440080 : 0xb7650000;
        case manager_id:
            require(c.r(3) == user, "Manager lookup");
            return profile;
        case bases:
            require(c.r(4) == chosen && c.r(5) == 1, "Fixture slot");
            reserve_ids(c);
            break;
        case fill:
            check_ids(c, c.r(4), chosen);
            require(c.r(7) == game && c.r(8) == Word(c.r(4) == home), "Fixture status");
            break;
        case append:
            require(c.r(3) == list && c.r(4) == c.sp() + 0x48 && c.r(5) == 8 && c.u32(c.r(4)) == game &&
                        c.u16(c.r(4) + 4) == std::uint16_t(chosen) && c.u16(c.r(4) + 6) == 0xa178,
                    "Fixture record");
            return 0;
        case split:
            require(c.r(3) == fixture + 0x37, "Fixture source");
            c.put8(c.r(6), 2);
            break;
        case context:
            return 0x12345;
        case format:
            require(c.r(5) == 0x12345 && c.r(8) == 0xc3, "Fixture report");
            c.put8(c.r(3), 4);
            break;
        case dialog:
            require(c.u8(running), "Premature stop");
            break;
        case release:
            require(!c.u8(running) && c.r(4) == game, "Fixture rollback");
            break;
        case prepare:
            require(c.r(3) == manager && c.r(4) == game && c.r(5) == chosen && c.r(6) == 1, "Fixture retry");
            break;
        default:
            throw std::runtime_error("Unexpected match setup call");
        }
        return 0x8a550100 + n;
    }
};
} // namespace

void check_match_setup() {
    using namespace matches;
    for (Word user : {0u, home, away})
        for (Word retry : {0x13460000u, 0xfffffffeu}) {
            const Setup reply{user ? 3u : 0xfffffffeu, user};
            for (Word h : {0u, 14u, 15u, 50u})
                for (Word a : {0u, 14u, 15u, 50u}) {
                    auto s = setup(prepare);
                    guest::Cpu c(*s);
                    c.set(6, retry);
                    for (Word i = 0; i < h; ++i) c.put32(home + 0x98 + 4 * i, player);
                    for (Word i = 0; i < a; ++i) c.put32(away + 0x98 + 4 * (49 - i), player);
                    auto result = suite.compare(*s, owner::prepare_match,
                                                {.reply = reply, .mutation = h == 14, .repeat_unobserved = true});
                    require(bool(guest::Cpu(*result).u8(running)) == bool((retry & 255) || (h >= 15 && a >= 15)),
                            "Short squad");
                }
        }
    auto s = setup(prepare);
    guest::Cpu c(*s);
    const Setup reply{3, away};
    for (unsigned n = 1; n <= 15; ++n) suite.compare(*s, owner::prepare_match, {.reply = reply, .stop_at = n});
    for (Word given : {0xa5120003u, 0x80ff8000u, 0x7ffffffdu}) {
        c.set(5, given);
        suite.compare(*s, owner::prepare_match, {.reply = Setup{given}, .mutation = true});
    }
    c.set(5, 0xffffffff);
    c.put32(list + 4, first);
    auto existing = suite.compare(*s, owner::prepare_match, {.reply = reply, .repeat_unobserved = true});
    require(guest::Cpu(*existing).r(3) == second, "Repeated fixture");
    c.put32(second, past);
    suite.compare(*s, owner::prepare_match, {.reply = reply, .change = [](State& st, Effects& e, Word at, unsigned) {
                                                 if (!e.mutated && at == away + 0x98) {
                                                     e.mutated = true;
                                                     guest::Cpu(st).put32(game + 0x20, other);
                                                 }
                                             }});
    c.put32(list + 4, invalid);
    suite.compare(*s, owner::prepare_match, {.reply = reply, .fault = true});
    c.put32(list + 4, 0);
    c.put32(toc - 0x7be4, invalid);
    suite.compare(*s, owner::prepare_match, {.reply = reply, .fault = true});
    suite.report(prepare, 165,
                 {next, human, manager_id, bases, fill, append, split, context, format, dialog, release, prepare});
}
} // namespace cm::checks::virtuals
