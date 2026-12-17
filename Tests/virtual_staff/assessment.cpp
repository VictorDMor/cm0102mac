#include "matches.hpp"
#include "compat/virtual_staff/assessment.hpp"

namespace cm::checks::virtuals {
namespace {
using namespace matches;
constexpr Word root = 0x10430910, range = 0x100c7d00, secondary = 0x100ce250, allocate = 0x10775200,
               deallocate = 0x10775170;
constexpr Word unavailable = 0x102b7c70, injury = 0x10187680, ban = 0x100e7920, position = 0x10431260;
constexpr Word result = cells + 0x310, counts = result + 0x30, today = cells + 0x80, services = cells + 0xa0;
constexpr Word roster = home + 0x98, person = fixture + 0x2100;
struct Assess {
    Word first = 0x30000, second = 0x41000, blocked = 0, hurt = 0x5600, penalty = 0xcd00, role = 0x8100;
    Word buffer = counts, expected_free = 0;
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        switch (target) {
        case range:
        case secondary:
            require(c.r(3) == home, "Team range");
            return target == range ? first : second;
        case allocate:
            require(c.r(3) == 8 && c.r(4) == 1, "Eight positions");
            return buffer;
        case deallocate:
            require(c.r(3) == buffer && (!expected_free || c.lr() == expected_free), "Availability release");
            break;
        case unavailable:
            require(c.r(3) == 0xab00 && c.r(5) == today && c.r(6) == home && !c.r(7) && !c.r(8), "National team call");
            return blocked;
        case injury:
            require(c.r(3) == 0xab01, "Injuries call");
            return hurt;
        case ban:
            require(c.r(3) == 0xab02 && c.r(5) == 0x87878888 && c.r(6) == 1 && !c.r(7), "Discipline call");
            return penalty;
        case position:
            require(c.r(3) == manager, "Classify position");
            return role;
        case notify:
            require(c.r(4) == home && c.r(7) == 1, "Temporary tactics");
            break;
        default:
            throw std::runtime_error("Unexpected assessment service");
        }
        return n + 0x1415;
    }
};
auto group(unsigned size, bool keep = true) {
    auto s = setup(root);
    guest::Cpu c(*s);
    c.set({{4, home}, {6, game}, {7, keep ? result : 0}, {8, result + 4}, {9, result + 5}, {10, result + 6}});
    c.put32(toc - 0x7a64, services);
    c.put32(toc - 0x7ba0, services + 4);
    c.put32(toc - 0x7aa4, services + 8);
    c.put32(toc - 0x7b80, today);
    for (unsigned i = 0; i < 3; ++i) c.put32(services + i * 4, 0xab00 + i);
    c.put32(game + 0x14, 0x87878888);
    c.put32(person, 99);
    c.put32(person + 0x24, home);
    c.put8(person + 0x6a, 1);
    for (unsigned i = 0; i < size; ++i) c.put32(roster + i * 4, person);
    c.put8(manager, 4);
    c.put8(manager + 8, 6);
    return s;
}

void threshold() {
    for (unsigned size : {0u, 1u, 29u, 30u, 50u})
        for (bool keep : {false, true})
            for (Word role : {0u, 7u, 0xffu}) {
                auto state = group(size, keep);
                const bool complete = size >= 30 && role == 0;
                const Assess reply{.role = 0xa0400000 | role, .expected_free = complete ? 0x10430ba8u : 0x10430b90u};
                auto r =
                    suite.compare(*state, owner::assess, {.reply = reply, .mutation = keep, .repeat_unobserved = true});
                guest::Cpu c(*r);
                require(c.r(3) == 1 && c.u32(result) == (keep ? counts : 0) && c.u8(result + 4) == size &&
                            c.u8(result + 5) == size && c.u8(result + 6) == size,
                        "Squad tally");
                for (unsigned i = 0; i < 8; ++i) require(c.u8(counts + i) == (i == role ? size : 0), "Position count");
            }
    for (Word initial : {0x61u, 0x62u, 0xffu, 0x80u}) {
        auto state = group(30, false);
        guest::Cpu c(*state);
        c.put8(counts, initial);
        c.put8(manager + 8, 0x80);
        c.set({{8, 0}, {9, 0}, {10, 0}});
        suite.compare(*state, owner::assess,
                      {.reply = Assess{.first = 0x81, .expected_free = 0x10430ba8}, .mutation = true});
    }
}

void filters() {
    for (Word mode : {0u, 1u, 2u})
        for (bool local : {true, false})
            for (Word flags : {0u, 1u, 4u, 5u}) {
                auto s = group(1);
                guest::Cpu c(*s);
                if (!local) c.put32(person + 0x24, other);
                c.put8(person + 0x6a, flags);
                const Assess reply{.first = mode != 0 ? 0xf00000ffu : 0xff00u, .second = mode == 2 ? 1u : 0x100u};
                auto r = suite.compare(*s, owner::assess, {.reply = reply, .mutation = !local});
                const bool eligible = mode || local;
                const bool selected = eligible && bool(flags & (mode == 1 ? 4 : 1));
                require(guest::Cpu(*r).u8(result + 4) == eligible && guest::Cpu(*r).u8(result + 6) == selected,
                        "Eligibility flags");
            }
    for (Word status : {0u, 1u, 2u, 3u, 4u}) {
        auto s = group(1);
        guest::Cpu c(*s);
        if (status == 3) c.set(6, 0);
        if (status == 4) c.put32(game, 0xfffffffe);
        const Assess reply{
            .blocked = status == 0 ? 0xff00u : 0u, .hurt = status == 1 ? 0xffff0102u : 0x8100u, .penalty = 0xaa000080};
        auto r = suite.compare(*s, owner::assess, {.reply = reply, .mutation = true});
        guest::Cpu out(*r);
        require(out.u8(result + 4) == (status >= 3) && out.u8(result + 5) == 1 && out.u8(result + 6) == (status > 0),
                "Unavailable member");
    }
    auto s = group(2, false);
    guest::Cpu c(*s);
    c.put32(roster, player);
    const Assess reply{.first = 1};
    for (unsigned i = 1; i <= 11; ++i) suite.compare(*s, owner::assess, {.reply = reply, .stop_at = i});
    auto r = suite.compare(*s, owner::assess, {.reply = reply, .repeat_unobserved = true});
    require(!guest::Cpu(*r).u32(roster) && guest::Cpu(*r).u8(result + 5) == 1, "Remove temporary member");
    suite.compare(*s, owner::assess,
                  {.reply =
                       [&](State& st, Word t, unsigned n) {
                           guest::Cpu c(st);
                           if (t == notify && c.r(6)) {
                               c.put32(tactic, 0x456);
                               c.put32(roster, person);
                           } else if (t == notify)
                               require(c.r(3) == 0x456 && c.r(5) == person, "Stale tactics address");
                           return reply(st, t, n);
                       },
                   .mutation = true});
}

void outputs() {
    auto s = group(2);
    guest::Cpu c(*s);
    c.set({{7, stack + 0x2c}, {9, result + 4}, {10, result + 4}});
    suite.compare(*s, owner::assess, {.reply = Assess{}, .mutation = true});
    c.set({{7, result}, {8, result + 4}});
    suite.compare(*s, owner::assess, {.reply = Assess{}, .on_write = [](State& st, Effects& e, Word at, unsigned) {
                                          if (!e.mutated && at == result) {
                                              e.mutated = true;
                                              guest::Cpu(st).put32(stack + 0x2c, result + 12);
                                          }
                                      }});
    suite.compare(*s, owner::assess, {.reply = Assess{.role = 0xfffffffe}, .mutation = true});
    suite.compare(*s, owner::assess, {.reply = Assess{.buffer = 0}, .fault = true});
    suite.compare(*s, owner::assess, {.reply = Assess{.role = 0xffffffff, .buffer = 0}, .mutation = true});
    for (unsigned reg : {7, 8, 9, 10}) {
        auto state = group(1);
        guest::Cpu(*state).set(reg, invalid);
        suite.compare(*state, owner::assess, {.reply = Assess{}, .fault = true});
    }
    c.put32(roster, invalid);
    suite.compare(*s, owner::assess, {.reply = Assess{}, .fault = true});
}
} // namespace
void check_assessment() {
    threshold();
    filters();
    outputs();
    suite.report(root, 171, {range, secondary, allocate, deallocate, unavailable, injury, ban, position, notify});
}
} // namespace cm::checks::virtuals
