#include "generation.hpp"
#include "support/redirect_probe.hpp"
#include <limits>
#include <cmath>
namespace cm::checks::virtuals {
namespace {
using namespace generation;

void candidates() {
    constexpr Word required[8][2]{{15, 0}, {17, 24}, {17, 23}, {17, 25}, {19, 24}, {19, 25}, {19, 23}, {21, 0}};
    for (Word role = 0; role < 8; ++role) {
        for (Word field : required[role])
            if (field)
                for (Word value : {14u, 15u, 19u, 20u, 21u, 127u, 128u, 255u}) {
                    auto s = player_input(0x30200 | role);
                    guest::Cpu c(*s);
                    c.put8(templates + field, value);
                    const bool accepts = role ? value >= 15 && value < 128 : value == 20;
                    auto r = generate(*s);
                    guest::Cpu out(*r);
                    require(out.u32(attempts) == (accepts ? 1 : 2), "Template threshold");
                    for (Word i = 15; i < 70; ++i)
                        require(out.u8(destination + i) == c.u8(templates + i + (accepts ? 0 : 72)), "Copied template");
                }
    }
    for (Word role : {0u, 8u, 255u}) {
        auto s = player_input(role);
        guest::Cpu c(*s);
        c.put8(templates + 15, 0);
        c.put8(templates + 72 + 15, 0);
        if (role) c.put32(toc - 0x4ab8, invalid);
        auto r = suite.compare(*s, run,
                               {.reply =
                                    [](State& st, Word t, unsigned n) {
                                        guest::Cpu c(st);
                                        // Only the final draw selects the second candidate.
                                        if (t == range && c.lr() == 0x10431c38) {
                                            for (Word i = 0; i < 70; ++i)
                                                require(c.u8(destination + i) == c.u8(templates + 72 + i),
                                                        "Wrong final template");
                                        }
                                        if (t == draw && c.lr() == 0x10431868 && c.r(18) < 999)
                                            return Generate{.later_sample = 0}(st, t, n);
                                        return Generate{}(st, t, n);
                                    },
                                .mutation = true,
                                .repeat_unobserved = true});
        guest::Cpu out(*r);
        require(out.u32(attempts) == 1000 && out.u8(destination + 30) == c.u8(templates + 72 + 30),
                "Final rejected template");
    }
    for (Word count : {0u, 1u, 29999u, 30000u, 30001u, 0x7fffffffu, 0xffffffffu}) {
        auto s = player_input();
        guest::Cpu(*s).put32(total, count);
        auto r = suite.compare(*s, run,
                               {.reply =
                                    [](State& st, Word target, unsigned n) {
                                        guest::Cpu c(st);
                                        if (target == draw && c.lr() == 0x10431868)
                                            require(c.r(23) ==
                                                        Word(std::min<std::int32_t>(std::int32_t(c.u32(total)), 30000)),
                                                    "Signed template cap");
                                        return Generate{}(st, target, n);
                                    },
                                .mutation = true});
        require(guest::Cpu(*r).u32(attempts) == 1, "Zero sample");
    }
}
void affiliations() {
    for (Word id = 0; id <= 5; ++id) {
        auto s = player_input(5);
        guest::Cpu c(*s);
        c.put32(home, id);
        auto r = generate(*s);
        require(guest::Cpu(*r).u32(person + 0x10) == (id ? 0xff123400 + 7 * 0x128 : 0), "Second nationality");
    }
    for (Word places : {0u, 1u, 49u, 50u}) {
        auto s = player_input(3);
        guest::Cpu c(*s);
        for (Word i = 0; i < places; ++i) c.put32(roster + 4 * i, invalid);
        c.put32(roster + 200, 0xbbbbaa00);
        auto r = generate(*s);
        guest::Cpu out(*r);
        require(out.u32(roster + 4 * places) == (places < 50 ? person : 0xbbbbaa00) && out.r(4) == places,
                "Squad capacity");
    }
}
void strengths() {
    for (bool national : {false, true})
        for (int reputation : {-32768, -26, -1, 0, 4999, 5000, 5001, 6250, 32767}) {
            auto s = player_input(7, reputation);
            const int expected =
                national ? (reputation > 5000 ? reputation / 100 + 40 : int(std::fma(.052, reputation, -150.0)))
                         : (reputation > 5000 ? int(20.0 + reputation / 62.5) : reputation / 25 - 100);
            for (Word flags = 0; flags < 4; ++flags) {
                guest::Cpu c(*s);
                c.set(8, (flags & 1) ? 255 : 0);
                c.set(9, (flags & 2) ? 128 : 0);
                auto r = generate(*s, {.national = Word(national), .random = 32767});
                guest::Cpu out(*r);
                auto value = expected - 70 * (int(flags & 1) + int(flags >> 1));
                require(out.i16(destination + 4) == value && out.i16(destination + 6) == value &&
                            out.u32(person + 4) == Word(reputation / 5),
                        "Player ability and reputation");
            }
        }
}

void controls() {
    for (bool young : {false, true}) {
        auto s = player_input(1, 7001, 1);
        guest::Cpu c(*s);
        if (!young) c.put32(home + 0x2c, 0);
        c.set(8, young);
        c.set(9, 255);
        for (unsigned n = 1; n <= 19; ++n) suite.compare(*s, run, {.reply = Generate{}, .stop_at = n});
        for (Word random : {0u, 1u, 0xffffu, 0x7fffffffu, 0x80000000u, 0xffffffffu, 0xffff8001u}) {
            generate(*s, {.random = random});
        }
    }
    for (int slot : {-0x74d4, -0x7be0, -0x7534, -0x4ab8, -0x4ab4, -0x7a98}) {
        auto s = player_input();
        guest::Cpu(*s).put32(toc + slot, invalid);
        suite.compare(*s, run, {.reply = Generate{}, .fault = true, .repeat_unobserved = true});
    }
    for (Word delta : {0u, 1u, 2u, 14u, 69u}) {
        auto s = player_input();
        guest::Cpu c(*s);
        c.set(7, 0);
        if (delta) {
            // Relocate only the source after the output pointer is fixed.
            auto r =
                suite.compare(*s, run, {.reply = Generate{}, .on_write = [=](State& st, Effects& e, Word at, unsigned) {
                                            if (!e.mutated && at == person + 0x6a) {
                                                e.mutated = true;
                                                guest::Cpu(st).put32(source, templates - delta);
                                                guest::Cpu(st).put8(templates - delta + 15, 20);
                                            }
                                        }});
            require(guest::Cpu(*r).u32(templates) == 0, "Overlapping generation");
        } else
            generate(*s);
    }
    auto s = player_input();
    suite.compare(*s, run, {.reply = Generate{}, .change = [](State& st, Effects& e, Word at, unsigned) {
                                if (at == templates + 15 && !e.mutated) {
                                    e.mutated = true;
                                    guest::Cpu(st).put32(source, templates + 72);
                                }
                            }});
}
void redirects() {
    auto s = player_input();
    guest::Cpu c(*s);
    c.put8(templates + 15, 19);
    c.put32(table, labels[7]);
    auto swapped = generate(*s);
    require(guest::Cpu(*swapped).u32(attempts) == 1, "Ignored redirected position");
    c.put32(table, labels[0]);
    c.put8(templates + 72 + 15, 19);
    auto retried = suite.compare(*s, run, {.reply = Generate{}, .change = [](State& st, Effects& e, Word at, unsigned) {
                                               if (at == templates + 15 && !e.mutated) {
                                                   e.mutated = true;
                                                   guest::Cpu(st).put32(table, labels[1]);
                                               }
                                           }});
    require(guest::Cpu(*retried).u32(attempts) == 2, "Position was cached across retries");
    for (Word pc : {0x10431e14u, 0x10431a34u}) {
        c.put32(table, pc);
        bool resumed = false;
        suite.compare(
            *s, run,
            {.reply = Generate{}, .on_resume = [&](State& st, SemanticDependencyDispatch& port, Word start, Word stop) {
                 require(!resumed && start == pc && st.r<4>(guest::reg::ctr) == pc, "Template continuation");
                 resumed = true;
                 RedirectProbe<root, 0x10431e28> probe(port);
                 run_until(st, stop);
             }});
        require(resumed, "Missing template continuation");
    }
}
void conversions() {
    for (bool national : {false, true}) {
        auto s = player_input(2, national ? 4999 : 5001);
        const auto reply = Generate{.national = Word(national)};
        s->wr<1>(1308, 1);
        suite.compare(*s, run, {.reply = reply, .trap = Trap::inexact});
        s->wr<1>(1308, 0);
        for (unsigned mode = 0; mode < 4; ++mode) {
            s->wr<1>(1310, (mode >> 1) & 1);
            s->wr<1>(1311, mode & 1);
            generate(*s, reply);
        }
        for (auto result : {stack - 0xb0 + 0x68, stack - 0xb0 + 0x70}) {
            suite.compare(*s, run, {.reply = reply, .on_write = [=](State& st, Effects& e, Word at, unsigned) {
                                        if (!e.mutated && at == result) {
                                            e.mutated = true;
                                            guest::Cpu(st).put32(at + 4, 0xf0009999);
                                        }
                                    }});
        }
        for (double value : {std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN(), 1e16}) {
            guest::Cpu(*s).put_f64(literals + (national ? 32 : 16), value);
            generate(*s, reply);
            s->wr<1>(1304, 1);
            suite.compare(*s, run, {.reply = reply, .trap = Trap::invalid});
            s->wr<1>(1304, 0);
        }
    }
}

void profiles() {
    for (Word mode : {0u, 1u, 2u, 3u}) {
        auto s = player_input(mode);
        guest::Cpu c(*s);
        if (mode >= 2) c.put32(home + 0x2c, 0);
        c.set(8, 0x5f00 | (mode & 1));
        c.set(9, 0x8500 | (mode & 2));
        const bool national = mode == 1 || mode == 2;
        auto r = generate(*s, {.national = national ? 0x80ffu : 0x5500u, .number = mode & 1, .random = 16384});
        guest::Cpu out(*r);
        require(out.u32(person) == staff_id && out.u32(person + 0x14) == destination &&
                    out.u32(destination) == player_id && out.u32(roster) == person &&
                    out.u8(destination + 14) == (mode & 1 ? 53 : 0),
                "Generated player identifiers");
        require(out.u32(person + 0x28) == (mode < 2 ? 0x6004 : 0xf0100000 + 61 * 44) &&
                    out.u32(person + 0x2c) == (mode < 2 ? 0x7800 : 0xe0200000 + 117 * 44) &&
                    out.u32(person + 0x30) == 0xabcd0000,
                "Generated names");
        require(out.u16(person + 0x36) == (mode & 1 ? 1984 : 1977) && out.u16(person + 0x4e) == 2000 &&
                    out.u16(person + 0x56) == 2007 && out.i16(person + 0x5c) == -127,
                "Generated dates and age");
        require(out.u32(person + 0x20) == (national ? home : 0) && out.u32(person + 0x24) == (national ? 0 : home) &&
                    out.u8(person + 0x6a) == (national ? 4 : 1) * (mode >= 2 ? 2 : 1),
                "Generated team status");
        require(out.u8(person + 0x39) == 0xd7 && out.u8(person + 0x6c) == 0xd7 && out.u16(destination + 70) == 0xcece,
                "Generated record padding");
    }
}
} // namespace
void check_generation() {
    profiles();
    candidates();
    affiliations();
    strengths();
    controls();
    redirects();
    conversions();
    suite.report(root, 684, {given, surname, draw, date, initial, age, range, shirt});
}
} // namespace cm::checks::virtuals
