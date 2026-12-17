#include "fixture.hpp"
#include "compat/virtual_staff/reservations.hpp"

namespace cm::checks::virtuals {
namespace {
constexpr Word manager = fixture + 0x1400, people = cells + 0x80, players = people + 4, running = cells + 0xf0;
constexpr Word first = cells + 0x300, second = first + 4, table = fixture + 0x320;
constexpr Word release = 0x10430790, reserve = 0x10431e30, tactics = 0x103afb90;
constexpr Word split = 0x10739890, context = 0x10768810, format = 0x1077b720, dialog = 0x10769b60;
Word report(State& s, Word service, unsigned n) {
    guest::Cpu c(s);
    switch (service) {
    case split:
        require(n == 1 && c.r(3) == fixture + 0x37, "Invalid source path");
        c.put8(c.r(6), 1);
        c.put8(c.r(7), 2);
        break;
    case context:
        require(n == 2, "Missing context");
        break;
    case format:
        require(n == 3 && c.r(5) == 0x12 && c.r(8) == 0x5e6, "Invalid line");
        c.put8(c.r(3), 3);
        break;
    case dialog:
        require(n == 4 && !c.r(5) && c.u8(running), "Early stop");
        break;
    default:
        throw std::runtime_error("Unexpected reservation call");
    }
    return n + 0x10;
}

auto reservation() {
    auto state = input(reserve);
    guest::Cpu c(*state);
    c.set({{3, manager}, {4, 0}, {5, 1}, {6, 1}, {7, first}, {8, second}});
    c.put32(toc - 0x74d4, players);
    c.put32(toc - 0x7be4, people);
    c.put32(toc - 0x7ba8, cells + 0x100);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x4ab0, fixture);
    c.put8(running, 1);
    c.put32(players, 0xfff80008);
    c.put32(people, 0xfffffff0);
    c.put32(first, 0xabababab);
    c.put32(second, 0xcdcdcdcd);
    return state;
}

void reservations() {
    auto s = reservation();
    guest::Cpu c(*s);
    for (int index : {-32768, -4, -3, -2, -1, 0, 1, 15, 16, 32767}) {
        for (Word match : {0xffff0000u, 1u, 0x80000080u})
            for (Word home : {0x12340000u, 0x800000ffu}) {
                c.set({{4, 0xb4f50000u | std::uint16_t(index)}, {5, match}, {6, home}});
                auto result = suite.compare(*s, owner::reserve,
                                            {.reply = report, .mutation = match != 1, .repeat_unobserved = true});
                guest::Cpu r(*result);
                const bool game = bool(match & 255), is_home = bool(home & 255);
                require(bool(r.u8(running)) == (game || index >= 0), "Allocator assertion");
                if (index >= 0 || (game && (index == -2 || index == -3))) {
                    const auto offset = Word(!game ? 900 + 25 * index
                                                   : (index == -3   ? 850
                                                      : index == -2 ? 800
                                                                    : 50 * index) +
                                                         (is_home ? 0 : 25));
                    require(r.u32(first) == offset - 16 && r.u32(second) == 0xfff80008u + offset,
                            "Wrong reserved pair");
                } else
                    require(r.u32(first) == 0xabababab && r.u32(second) == 0xcdcdcdcd, "Unexpected reservation");
            }
    }
    c.set({{4, UINT32_MAX}, {5, 0}});
    for (unsigned i = 1; i <= 4; ++i) suite.compare(*s, owner::reserve, {.reply = report, .stop_at = i});
    for (Word index : {7u, 0xfffffffeu, 0xfffffffdu})
        for (Word home : {0u, 1u}) {
            auto alias = reservation();
            guest::Cpu a(*alias);
            a.set({{4, index}, {6, home}, {7, players}});
            suite.compare(*alias, owner::reserve, {.mutation = true});
            a.set({{7, first}, {8, first}});
            suite.compare(*alias, owner::reserve, {.mutation = true});
            a.set(8, invalid);
            suite.compare(*alias, owner::reserve, {.fault = true});
            a.set(7, invalid);
            suite.compare(*alias, owner::reserve, {.fault = true});
        }
    auto live = reservation();
    suite.compare(*live, owner::reserve, {.on_write = [](State& st, Effects& e, Word at, unsigned) {
        if (at == first && !e.mutated) {
            e.mutated = true;
            guest::Cpu(st).put32(players, 0x5643);
        }
    }});
    suite.report(reserve, 113, {split, context, format, dialog});
}

constexpr Word team = fixture + 0x800, member = fixture + 0x2000, tactic = cells + 0x48, positions = team + 0x98;
auto active(bool selected, Word id) {
    auto s = input(release);
    guest::Cpu c(*s);
    c.set({{3, manager}, {4, team}});
    c.put32(toc - 0x7bb0, table);
    c.put32(toc - 0x7a6c, tactic);
    c.put32(toc - 0x7be4, people);
    c.put32(tactic, 0x111);
    c.put32(people, 100);
    c.put16(table + 0x2c58, 0xffff);
    c.put32(table - 0x2c0 + 4, selected ? first : 0);
    c.put32(first, id);
    for (Word i = 0; i <= 17; ++i) c.put32(manager + 0x14 + i * 4, 0xbfbfbfbf);
    return s;
}
Word notification(State& st, Word target, unsigned n) {
    guest::Cpu c(st);
    require(target == tactics && c.r(4) == team && c.r(6) == (n % 2) && c.r(7) == 1, "Tactical notification");
    return 0xa51 + 31 * n;
}
void release_team() {
    for (Word id : {99u, 98u, 84u, 100u, 0xffff0000u + 99})
        for (bool selected : {false, true}) {
            auto state = active(selected, id);
            guest::Cpu c(*state);
            constexpr Word ids[]{0, 99, 100, 101, 0x80000000u, 0x7fffffffu};
            for (unsigned i = 0; i < 6; ++i) {
                const Word at = member + 8 * i;
                c.put32(at, ids[i]);
                c.put32(positions + i * 4, at);
            }
            c.put32(positions + 49 * 4, member + 16);
            auto result = suite.compare(*state, owner::release_team,
                                        {.reply = notification, .mutation = selected, .repeat_unobserved = true});
            guest::Cpu r(*result);
            const auto slot = selected ? int(99 - std::uint16_t(id)) : 16;
            require(!r.u32(manager + 0x18 + slot * 4) && !r.u32(positions + 196) && !r.u32(positions + 8) &&
                        r.u32(positions + 4) && r.u32(positions + 16) && !r.u32(positions + 20),
                    "Release eligibility");
            for (unsigned i = 1; i <= 8; ++i)
                suite.compare(*state, owner::release_team, {.reply = notification, .stop_at = i});
        }
    auto s = active(false, 0);
    suite.compare(*s, owner::release_team, {.mutation = true});
    guest::Cpu c(*s);
    c.put32(positions, member);
    c.put32(member, 100);
    const auto replace = [](State& st, Word t, unsigned n) {
        guest::Cpu c(st);
        const Word answer = notification(st, t, n);
        if (n == 1) {
            c.put32(tactic, 0x222);
            c.put32(positions, 0x999);
        } else
            require(n == 2 && c.r(3) == 0x222 && c.r(5) == 0x999, "Stale notification");
        return answer;
    };
    suite.compare(*s, owner::release_team, {.reply = replace, .mutation = true});
    suite.compare(*s, owner::release_team,
                  {.reply = notification, .change = [](State& st, Effects& e, Word at, unsigned) {
                       if (!e.mutated && at == member) {
                           e.mutated = true;
                           guest::Cpu(st).put32(people, 101);
                       }
                   }});
    c.put32(positions, invalid);
    suite.compare(*s, owner::release_team, {.fault = true});
    c.put32(toc - 0x7bb0, invalid);
    suite.compare(*s, owner::release_team, {.fault = true});
    suite.report(release, 58, {tactics});
}
} // namespace
void check_reservations() {
    reservations();
    release_team();
}
} // namespace cm::checks::virtuals
