#include "compat/match_day/advance.hpp"
#include "compat/match_day/events.hpp"
#include "compat/match_day/ratings.hpp"
#include "compat/match_day/reactions.hpp"
#include "compat/match_day/draw.hpp"
#include "compat/match_day/result.hpp"
#include "compat/match_day/simulation.hpp"
#include "compat/match_day/viewer.hpp"
#include "compat/match_day/detail.hpp"
#include "compat/match_day/build.hpp"
#include "compat/match_day/queue.hpp"
#include "support/return_comparison.hpp"

namespace cm::aot {
bool match_day_reference(State&, std::uint32_t, bool);
void match_day_step(State&, std::uint32_t pc) {
    cm::checks::isolated::step(pc);
}
} // namespace cm::aot
namespace cm::checks::isolated {
Shape match_day_shape(Word);
}
namespace cm::checks::day {
using namespace cm::checks::isolated;
using namespace cm::aot::match_day;
using guest::Cpu;
Suite<match_day_reference> suite("MATCH_DAY.CPP");
constexpr Word queue = fixture + 0x100, rows = fixture + 0x500, club = fixture + 0x1000;
constexpr Word away = fixture + 0x1800, match = fixture + 0x2000, manager = fixture + 0x3000;
constexpr Word pool = fixture + 0x4000, flag = fixture + 0x4400, message = fixture + 0x4800;
auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x10000);
    s->memory.map(stack - 0x2000, 0x2200);
    s->memory.map(toc - 0x8000, 0x8000);
    s->budget = 100000;
    s->pc = entry;
    Cpu c(*s);
    for (Word i = 0; i < 32; ++i) c.set(i, 0x83410000 + i * 47);
    c.set({{1, stack}, {2, toc}, {3, queue}, {4, club}, {5, 0}, {6, 0}, {7, 0}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x52f0, pool);
    c.put32(toc - 0x7bac, flag);
    c.put32(toc - 0x7ba8, message);
    c.put32(queue + 0x1c, rows);
    c.put32(rows + 0x20, club);
    c.put32(rows + 0x24, away);
    return s;
}
Word alerts(State&, Word target, unsigned) {
    switch (target) {
    case 0x10739890:
    case 0x10768810:
    case 0x1077b720:
    case 0x10769b60:
        return 0;
    default:
        throw std::runtime_error("Unexpected call " + hex_address(target));
    }
}
void queries() {
    for (Word offset : {4, 0x46, 0x36, 0x38, 0x34, 0}) {
        auto s = input(0x101ce280);
        Cpu c(*s);
        c.set({{3, rows}, {4, rows + 108}});
        c.put32(rows + 108 + 0x20, away);
        if (offset) c.put8(rows + 108 + offset, 0xfe);
        check_return(suite, *s, compareFixtures, [](State& state, Word target, unsigned) {
            require(target == 0x107465f0 && state.r<4>(12) == club + 0x221, "Club name tie break");
            return ~Word{};
        });
    }
    for (Word team : {0u, club, away, manager})
        for (Word viewers : {0, 1, 256}) {
            auto s = input(0x101cd250);
            Cpu c(*s);
            c.put32(queue + 0x24, 2);
            c.put32(rows + 108 + 0x5c, manager);
            c.put32(rows + 108 + 0x24, away);
            c.set({{4, team}, {5, viewers}});
            check_return(suite, *s, containsClub, alerts);
        }
    for (Word team : {0u, club, away, manager})
        for (Word offset : {0, 0x49, 0x47, 0x43}) {
            auto s = input(0x101d1420);
            Cpu c(*s);
            c.set({{3, match}, {4, team}});
            c.put32(match + 0x1c, club);
            c.put32(match + 0x20, away);
            for (Word pair : {0x49, 0x47, 0x43}) c.put16(match + pair, pair == offset ? 0x0302 : 0xffff);
            check_return(suite, *s, isWinner, alerts);
        }
    auto s = input(0x101d1420);
    guest::Cpu(*s).set(3, 0);
    check_return(suite, *s, isWinner, alerts);
}

void groups() {
    for (int mode : {-1, 0, 1, 2, 495, 990, 1000, 1155, 1320, 1321})
        for (unsigned which : {0, 1, 0x101}) {
            auto s = input(0x101ce350);
            Cpu(*s).set({{3, Word(mode)}, {4, which}});
            check_return(suite, *s, viewerIndex, alerts);
        }
    constexpr Word sections = fixture + 0x5100, groups = sections + 0x100, base = groups + 0x200;
    {
        auto s = input(0x101cb780);
        Cpu c(*s);
        c.put32(toc - 0x6428, base);
        c.put32(queue + 28, 0);
        c.set(4, 0);
        check_return(suite, *s, releaseQueue, alerts);
    }
    for (unsigned v = 0; v < 16; ++v) {
        auto s = input(0x101cb780);
        Cpu c(*s);
        c.put32(toc - 0x6428, base);
        c.put32(toc - 0x7b20, base + 8);
        c.put32(toc - 0x73ec, flag);
        c.put32(toc - 0x7bb0, message);
        c.put32(queue + 4, sections);
        c.put32(queue + 16, groups);
        c.put32(queue + 24, 2);
        c.put32(queue + 36, 2);
        if (v)
            for (Word a : {rows + 0x58, rows + 0x5c, rows + 0x60, base}) c.put32(a, match);
        c.set({{3, v ? queue : 0}, {4, v}});
        auto service = [](State&, Word, unsigned) { return 0u; };
        check_return(suite, *s, releaseQueue, service);
        c.set(3, queue);
        s->pc = 0x101cb8d0;
        c.put8(queue + 0x2e, v != 0);
        for (Word i : {0, 1}) {
            c.put8(groups + i * 32 + 12, v & (1u << i));
            c.put8(groups + i * 32 + 13, v & (4u << i));
        }
        check_return(suite, *s, prepareScreen, service);
        s->pc = 0x101cc810;
        c.put32(toc - 0x7a54, message);
        c.put32(toc - 0x7b5c, base + 0x900);
        c.put32(toc - 0x7be4, base + 0x904);
        c.put32(toc - 0x7be0, base + 0x908);
        c.put32(base + 0x900, base + 0x910);
        c.put32(base + 0x904, 16);
        c.put32(base + 0x908, base);
        c.put32(base + 0x20, club);
        c.put32(base + 0x24, away);
        c.put32(queue + 12, v != 0);
        c.put32(groups, v == 1 ? ~Word{} : 0);
        c.put32(groups + 8, 1);
        check_return(suite, *s, classifyFixtures, [&](State& state, Word target, unsigned) {
            if (target == 0x10451570) return Word(state.r<4>(16) == (v == 3 ? club : away) && v > 2);
            if (target == 0x1014c2e0) return Word(v >= 5 && state.r<4>(12) == (v == 5 ? club : away));
            return Word((target == 0x10149690 && v >= 7) || (target == 0x101cdda0 && v == 4));
        });
    }
}

void build() {
    for (int v = -2; v <= 13; ++v) {
        auto s = input(0x101cb060);
        Cpu c(*s);
        constexpr Word data = fixture + 0x5000, games = data + 0x100, source = games + 0x100;
        for (int slot : {0x6428, 0x73f0, 0x7428, 0x7aac, 0x7a60, 0x7b34}) c.put32(toc - slot, data + (slot & 0xff));
        c.put32(toc - 0x52f4, manager);
        c.put8(data + 0xf0, v == 12 ? 2 : 1);
        c.set({{4, v == -2 ? 0 : match}, {5, v == -1 ? 3u : unsigned(v >= 0 ? v % 3 : 0)}});
        c.put16(games, v != 1);
        c.put32(games + 12, 0);
        for (int i = 0; i < 8; i++) {
            c.put32(source + i * 80, i / 2);
            c.put8(source + i * 80 + 0x43, v == 2 ? 0 : v == 3 ? 0xfe : 0xff);
        }
        check_return(suite, *s, buildQueue, [&](State& state, Word target, unsigned) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x1048d420:
                return v == 0 ? 0 : games;
            case 0x10738e00: {
                const auto n = cpu.u32(games + 12);
                cpu.put32(games + 12, n + 1);
                return n < (v == 13 ? 8u : 1u) ? source + n * 80 : 0;
            }
            case 0x10433da0:
                return v == 4;
            case 0x107751b0: {
                auto site = cpu.lr();
                if (site == 0x101cb270) return v == 5 ? 0 : fixture + 0x6000;
                if (site == 0x101cb348) return v == 6 ? 0 : rows;
                return v == 7 ? 0 : fixture + 0x7000;
            }
            case 0x10773520:
                return v == 8 ? 0 : manager;
            default:
                return 0;
            }
        });
    }
}

void detail() {
    for (int slot : {0, 0x7a50, 0x7aa8, 0x6940, 0x6944, 0x7a2c, 0x7ae8, 0x6950, 0x7ae0, 0x7adc, 0x7aec, 0x6948, 0x7af0,
                     0x7ad8, 0x7ae4, 0x694c, 0x7a40})
        for (int v = 0; v < ((slot == 0 || slot == 0x7a2c || slot == 0x7aa8) ? 20 : 1); ++v) {
            auto s = input(0x101cdda0);
            Cpu c(*s);
            constexpr Word comp = match + 200, nation = club + 256, second = away + 256, region = fixture + 0x6400;
            constexpr Word human = fixture + 0x5000 + 15 * 112;
            c.set(3, match);
            c.put32(match + 20, comp);
            c.put32(comp, 1);
            c.put32(match + 28, club);
            c.put32(match + 32, away);
            for (int i = 0x6900; i <= 0x7be4; i += 4) c.put32(toc - i, fixture + 0x7000 + i);
            auto set = [&](int offset, Word val) { c.put32(c.toc(-offset), val); };
            set(0x7be0, fixture + 0x5000);
            set(0x7be4, 16);
            set(0x7b5c, fixture + 0x6000);
            set(0x7520, region);
            if (slot) set(slot, 1);
            c.put8(human + 107, v != 3);
            c.put32(human + 36, v == 4 || v == 19 ? 0 : manager);
            c.put32(human + 12, second);
            c.put32(manager + 44, nation);
            c.put32(club + 44, nation);
            c.put32(away + 44, second);
            c.put8(nation + 0x120, v == 1);
            c.put8(second + 0x120, v == 2);
            if (v < 6 && (slot == 0 || slot == 0x7a2c) && (v != 0 || slot == 0)) c.put32(comp + 4, region);
            if (v == 1) c.put32(nation + 116, region);
            if (v == 2) c.put32(second + 116, region);
            if (v >= 6 && v <= 15) {
                c.put32(comp + 8, v == 6 ? second : nation);
                if (v != 7) set(0x7b34, club);
                if (v >= 9) c.put32(club + (v == 9 ? 48 : 56), comp);
                if (v >= 11) c.put32(manager + (v == 11 ? 48 : 56), comp);
                if (v == 15) c.put32(human + 36, 0);
            }
            check_return(suite, *s, matchDetail, [=](State&, Word target, unsigned n) -> Word {
                switch (target) {
                case 0x10494d20:
                    return v >= 16;
                case 0x104648c0:
                    return v == 5 ? 149 : 150;
                case 0x104abf40:
                    return v == 8;
                case 0x100c76c0:
                    return away;
                case 0x10451570:
                    return v == 17 || v == 5 || (v == 0 && n == 5 && !slot) || (v == 3 && n >= 4);
                case 0x100c7d00:
                    return v != 0;
                default:
                    throw std::runtime_error(hex_address(target));
                }
            });
        }
}

void viewers() {
    for (bool closing : {false, true})
        for (int v = 0; v < 16; ++v) {
            auto s = input(closing ? 0x101cea10 : 0x101cca40);
            Cpu c(*s);
            constexpr Word sessions = fixture + 0x5000, engine = fixture + 0x8000;
            c.put32(toc - 0x7bb0, sessions);
            for (int i : {0x7420, 0x7be4, 0x7be0, 0x7b20, 0x7b4c}) c.put32(toc - i, fixture + 0x1000 + i);
            c.put32(c.toc(-0x7420), away);
            c.put32(c.toc(-0x7be4), 16);
            c.put32(c.toc(-0x7be0), manager);
            c.put32(sessions + 4, v == 0 ? 0 : manager);
            c.put8(manager + 107, 1);
            c.put8(manager + 112 + 107, v >= 3 && v <= 5);
            c.put32(away + 236, v == 2 ? 0 : rows);
            c.put32(rows + 92, closing && v == 6 ? 0 : match);
            c.put32(rows + 88, v == 12 ? engine : 0);
            c.put32(engine + 0x79f4, v == 14 ? 0 : club);
            c.put8(rows + 104, v == 12 ? 2 : 0);
            c.set(4, v == 0 ? 0 : rows);
            c.put8(match + 72, v == 1 ? 2 : 1);
            if ((closing && v != 15) || v == 2)
                for (Word i = 0; i < 4; ++i) c.put8(match + 8 + 16 * i, 1);
            int steps = 0;
            check_return(
                suite, *s, closing ? closeViewer : openViewer, [&](State& state, Word target, unsigned n) -> Word {
                    switch (target) {
                    case 0x102aa3d0:
                        return v == 1 ? 0 : (v == 5 && n > 1 ? club : away);
                    case 0x1073ffe0:
                        return v == 3 ? 0 : 1;
                    case 0x10773520:
                        return Cpu(state).r(3) == 0xe0bc ? (v == 7 ? 0 : engine) : ((v == 8 || v == 13) ? 0 : club);
                    case 0x101d1760:
                        return v >= 13;
                    case 0x101d3f60:
                        return ++steps % 2 == 1 ? 1 : (v == 10 ? 8 : 2);
                    default:
                        return 0;
                    }
                });
        }
}

void simulation() {
    for (int v = 0; v < 15; ++v) {
        auto s = input(0x101cd350);
        Cpu c(*s);
        c.put32(toc - 0x7b20, manager);
        c.put32(queue + 36, 1);
        c.put32(queue + 48, v == 0 ? -2 : (v == 1 || v == 13) ? 0 : -1);
        c.put8(queue + 52, v == 2 || v == 3);
        c.put32(rows + 100, match);
        c.put8(match + 13, v == 3);
        c.put8(rows + 71, v == 4 ? -2 : v == 5 ? 0 : -1);
        c.put32(rows + 88, (v == 1 || v == 6) ? away : 0);
        c.put8(rows + 84, v == 7);
        check_return(suite, *s, startNext, [=](State& state, Word target, unsigned) -> Word {
            if (target == 0x1014c2e0)
                return (v == 8 && Cpu(state).r(3) == club) || (v == 14 && Cpu(state).r(3) == away) || v == 9;
            return target == 0x10773520 && v != 10 ? match : 0;
        });
    }
    for (int v = 0; v < 65; ++v) {
        auto s = input(0x101ce4d0);
        Cpu c(*s);
        constexpr Word comp = match + 100, country = fixture + 0x5000, region = fixture + 0x6000;
        constexpr Word nations = fixture + 0x7000;
        c.set(3, match);
        c.put32(match, 1);
        c.put32(match + 20, comp);
        c.put32(match + 28, club);
        c.put32(match + 32, away);
        for (int i = 0x6400; i <= 0x7be4; i += 4) c.put32(toc - i, fixture + 0x8000 + i);
        auto set = [&](int offset, Word val) { c.put32(c.toc(-offset), val); };
        c.put32(toc - 0x52f8, region + 100);
        c.put32(toc - 0x7b44, nations);
        set(0x7be0, manager);
        set(0x7be4, 16);
        set(0x7b98, country);
        set(0x757c, 1);
        if (v == 6) set(0x6960, 1);
        if (v == 7) set(0x68bc, 1);
        if (v == 8 || v == 9) set(0x6af4, 1);
        if (v == 10) set(0x7aa8, 1);
        if (v == 13) set(0x7a2c, 1);
        c.put8(c.toc(-0x6438), v % 2);
        c.put8(c.toc(-0x745c), v != 0);
        c.put32(nations, country);
        c.put32(nations + 76, country + 296);
        c.put8(country + 288, v == 9 ? 0 : 2);
        c.put8(country + 296 + 288, v != 8 ? 2 : 0);
        c.put32(country + 116, region);
        c.put32(country + 296 + 116, region);
        c.put32(comp + 4, region);
        if (v == 11 || v == 12) {
            const auto human = manager + (v == 11 ? 15 : 14) * 112;
            c.put8(human + 107, 1);
            c.put32(human + 36, away);
            c.put32(club + 48, 1);
        }
        c.put16(club + 492, 6000);
        c.put16(away + 492, v == 13 ? 6001 : 6000);
        if (v >= 15 && v < 43) {
            c.put8(nations + (v - 15) * 76 + 20, 42);
            if (v == 23) c.put32(nations + 8 * 76, country);
        }
        if (v == 45) c.put32(country + 296 + 116, 0);
        if (v == 47) c.put32(country + 116, 0);
        if (v == 49) c.put8(country + 296 + 288, 0);
        if (v == 50) {
            set(0x6af4, 1);
            c.put8(country + 288, 0);
            c.put8(country + 296 + 288, 0);
        }
        if (v == 51 || v == 52) set(0x7aa8, 1);
        if ((v >= 53 && v <= 58) || v == 64) {
            const auto human = manager + (v % 2 ? 15 : 14) * 112;
            c.put8(human + 107, 1);
            if (v >= 55) c.put32(human + 36, manager + 2500);
            if (v >= 56 && v != 58) c.put32(club + 48, 1);
            if (v >= 57) c.put32(away + 48, 2);
        }
        if (v == 59 || v == 60) {
            c.put8(nations + 3 * 76 + 20, 42);
            c.put32(comp + 4, 0);
            c.put32(nations + 3 * 76, country);
            c.put8(country + 288, 0);
        }
        check_return(suite, *s, simulateFixture, [=](State& state, Word target, unsigned) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x1014c2e0:
                if (v >= 51 && v <= 52) return cpu.lr() == (v == 51 ? 0x101ce730 : 0x101ce750);
                return v >= 1 && v <= 4 && cpu.r(3) == (v == 1 ? club : v == 2 ? away : v == 3 ? club + 4 : away + 4);
            case 0x100ce320:
                return v > 4 && v != 5 ? 0 : cpu.r(3) + 4;
            case 0x100c7d00:
                return v == 15;
            case 0x1048fa30:
                return v == 14;
            case 0x10451800:
                return v == 43 ? -1 : v == 44 ? 0 : 42;
            default:
                return 0;
            }
        });
    }
}

void results() {
    for (int v = 0; v < 13; ++v) {
        auto s = input(0x101cd880);
        Cpu c(*s);
        for (int i = 0x6400; i <= 0x7be4; i += 4) c.put32(toc - i, fixture + 0x7000 + i);
        c.put32(toc - 0x52f0, pool);
        c.put32(stack - 0xe0 + 20, toc);
        c.set(4, v ? rows : 0);
        c.put32(rows, match);
        c.put32(rows + 24, v >= 2 ? manager : 0);
        c.put32(rows + 36, v == 3 ? 0 : away);
        c.put32(rows + 96, queue);
        c.put32(away + 48, manager);
        c.put32(c.toc(-0x7b5c), message);
        c.put32(c.toc(-0x7b34), flag);
        if (v == 7) c.put32(c.toc(-0x7aa8), 1);
        c.put32(message, flag);
        c.put32(flag, pool);
        c.put32(flag + 8, club);
        // Both clubs satisfy the league check. Their lookup records differ.
        c.put32(club + 48, manager);
        c.put32(club + 100 + 48, 2);
        c.put32(away + 100 + 48, 5);
        c.put8(rows + 71, v == 2 ? 253 : 1);
        c.put8(rows + 83, 255);
        c.put16(toc - 0x391c, 0x0101);
        if (v == 8) c.put32(away + 48, 0);
        if (v == 9) c.put32(away + 48, club + 100 + 48);
        if (v == 10) {
            c.put32(manager, 1);
            c.put32(away + 48, club + 100);
        }
        if (v == 11) c.put32(flag + 8, 0);
        if (v == 12) c.put32(away + 100 + 48, 1);
        unsigned lookups = 0, deliveries = 0;
        check_return(suite, *s, fileResult, [=, &lookups, &deliveries](State& state, Word target, unsigned) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x1014c2e0:
                return v != 4;
            case 0x10459b50:
                if (v == 6) {
                    require(cpu.r(4) == away, "Original looks up the away club twice");
                    ++lookups;
                }
                return v == 5 ? 0 : (cpu.r(4) == away ? away : club) + 100;
            case 0x10739ef0:
                for (Word i = 0; i < 80; ++i) cpu.put8(cpu.r(3) + i, cpu.u8(cpu.r(4) + i));
                break;
            case 0x101d0de0:
                if (v == 6) {
                    require(cpu.r(3) == (deliveries % 2 ? away : club) && cpu.r(6) == 5,
                            "Both clubs receive the away lookup");
                    ++deliveries;
                }
                break;
            }
            return 0;
        });
        if (v == 6) require(lookups == 4 && deliveries == 4, "Two lookups and two deliveries per implementation");
    }
}

void draws() {
    for (Int limit : {0, 1, -1, 9, -9, 65535, -65535, 65536, -65536, 2147483647, -2147483647 - 1, 429496730})
        for (int rollover = 0; rollover < 3; ++rollover) {
            auto s = input(0x101cf8b0);
            Cpu c(*s);
            c.set(3, limit);
            c.put32(toc - 0x7b90, queue);
            c.put32(toc - 0x7b8c, club);
            c.put32(toc - 0x7b88, queue + 4);
            c.put32(toc - 0x7b84, queue + 8);
            c.put32(toc - 0x52fc, pool);
            c.put32(queue, limit == -65536 && rollover == 2 ? Word(-99999) : 15);
            c.put32(queue + 4, club + 2 * rollover);
            c.put32(queue + 8, club);
            c.put32(club, 0xfffd1234);
            c.put_f64(pool + 72, 4503601774854144.);
            c.put_f64(pool + 80, 65535.);
            check_return(suite, *s, drawBounded, [](State&, Word target, unsigned) -> Word {
                require(target == 0x1077b770, "correction fits small arm");
                return 0xabcd000d;
            });
        }
}

void reactions() {
    for (int v = 0; v < 52; ++v) {
        auto s = input(0x101d0de0);
        Cpu c(*s);
        constexpr Word stats = fixture + 0x5000, comp = club + 600;
        c.set({{3, v == 0 ? 0 : club},
               {4, v == 2 ? 0 : away},
               {5, v == 1 ? 0 : match},
               {6, v == 9 ? 2u : 5u},
               {7, stats}});
        for (int slot : {0x7b90, 0x7b8c, 0x7b88, 0x7b84, 0x7b3c, 0x7b7c, 0x7be4, 0x7be0})
            c.put32(toc - slot, fixture + 0x7000 + slot);
        c.put32(c.toc(-0x7be4), 1);
        c.put32(c.toc(-0x7be0), manager);
        c.put32(club + 144, v != 3);
        c.put32(club + 152, manager);
        c.put32(manager + 20, away);
        c.put8(manager + 99, 16);
        c.put8(manager + 100, 11);
        c.put8(manager + 101, 16);
        c.put16(away + 10, v < 12 ? 4251 : 4249);
        c.put32(club + 48, comp);
        c.put32(match + 20, comp);
        c.put8(match + 64, 1);
        c.put8(match + 65, 1);
        c.put32(c.toc(-0x7b84), rows);
        c.put32(c.toc(-0x7b88), v % 2 ? rows + 4 : rows);
        c.put16(rows + 2, 1);
        c.put16(c.toc(-0x7b8c), 2);
        c.put8(stats + 466, 1);
        c.put32(stats + 404, v == 18 ? -1 : 0);
        if (v >= 24 && v <= 34) c.put16(away + 10, 4251);
        if (v == 24) c.put16(club + 492, 4750);
        if (v == 25 || v == 41) c.put8(match + 64, 0);
        if (v == 26 || v == 42) c.put8(match + 65, 0);
        if (v == 29 || v == 40) c.put32(flag + 80, 1);
        if (v == 30 || v == 35) c.put32(manager + 20, 0);
        if (v == 31) c.put16(away + 10, 4250);
        if (v == 32) c.put8(manager + 101, 5);
        if (v == 33) c.put8(manager + 99, 15);
        if (v == 34) c.put8(manager + 100, 10);
        if (v == 36) c.put32(manager, 1);
        if (v == 37) c.put16(manager + 92, 21);
        if (v == 43) c.put32(match + 20, 0);
        if (v == 44) c.put32(club + 48, 0);
        if (v == 46) c.put8(manager + 101, 15);
        if (v == 47) c.put8(manager + 99, 10);

        if (v == 50) c.set(6, 255);
        if (v == 51) {
            c.put32(stats, 1);
            c.put8(stats + 0x664 + 466, 1);
        }
        check_return(suite, *s, playerReactions, [=](State& state, Word target, unsigned) -> Word {
            switch (target) {
            case 0x1014c2e0:
                return v > 5 && v != 24;
            case 0x101d1420:
                return v < 10 || (v >= 24 && v <= 34);
            case 0x10082f20:
                if (v == 48) Cpu(state).put32(manager + 20, 0);
                return v == 28 || v == 39 ? 0 : flag;
            case 0x100c7d00:
                return v == 27 || v == 45;
            case 0x10305700:
                return v == 49;
            case 0x100da0b0:
                return v == 14;
            case 0x1077b770:
                return v == 4 ? 98 : 1;
            default:
                return 0;
            }
        });
    }
}

void ratings() {
    for (int v = 0; v < 72; ++v) {
        auto s = input(0x101ced90);
        Cpu c(*s);
        constexpr Word stats = fixture + 0x5000, table = fixture + 0x7000, data = table + 100, comp = table + 400;
        constexpr Word player = table + 800, other = manager + 112;
        c.set({{3, match}, {4, stats}});
        for (int i = 0x6400; i <= 0x7bec; i += 4) c.put32(toc - i, fixture + 0x7000 + i);
        auto set = [&](int offset, Word val) { c.put32(c.toc(-offset), val); };
        set(0x7be0, manager);
        set(0x7be4, 64);
        set(0x7be8, club);
        set(0x7b5c, table);
        set(0x7b40, data);
        set(0x7b3c, data);
        set(0x7b84, rows);
        set(0x7b88, v % 2 ? rows + 100 : rows);
        set(0x7978, queue);
        c.put8(c.toc(-0x797c), v == 2);
        c.put32(toc - 0x52fc, pool);
        c.put32(toc - 0x5300, flag);
        c.put32(table, comp);
        c.put32(comp + 8, data);
        c.put32(stats + 4, 1);
        c.put32(match, v == 0 ? -1 : 0);
        c.put32(match + 20, comp);
        c.put32(club + 48, comp);
        for (Word side : {stats, stats + 0x664}) {
            for (int i = 0; i < 20; ++i) c.put32(side + 404 + 76 * i, -1);
            c.put32(side + 392, v < 2 ? -1 : 0);
            c.put16(side + 402, 2000);
            c.put16(side + 396, 5000);
            c.put16(side + 398, 9999);
            c.put16(side + 400, 40);
        }
        c.put32(manager + 28, table + 1200);
        c.put32(other + 28, table + 1300);
        if (v == 2 || v == 3)
            for (int offset : {40, 42, 44}) c.put16(table + 1300 + offset, v == 2 ? -10000 : 20000);
        if (v == 10) c.put8(manager + 104, 10);
        c.put32(club + 148, other);
        c.put32(club + 352, manager);
        c.put32(club + 44, away);
        c.put32(club + 584 + 44, away);
        c.put32(manager + 12, away + 512);
        c.put8(away + 280, 1);
        c.put8(manager + 99, 12);
        c.put8(manager + 101, 10);
        c.put32(manager + 20, player);
        c.put8(player + 69, 255);
        c.put8(message + 96, 2);
        if (v >= 3) c.put32(stats + 404, 0);
        c.put16(stats + 460, v == 4 ? 4000 : 6000);
        c.put8(stats + 449, v >= 6);
        c.put8(stats + 457, v % 3 ? 5 : 9);
        c.put_f64(pool + 72, 4503601774854144.);
        c.put_f64(pool + 64, 0.5);
        c.put_f64(pool + 56, 10);
        c.put_f64(pool + 40, 30);
        c.put_f64(pool, v == 8 ? 5 : 1);
        c.put_f64(pool + 8, 1);
        c.put_f64(pool + 16, 1);
        c.put_f64(data + 24, v < 14 ? 0 : 1);
        c.put_f64(data + 16, 3);
        c.put16(c.toc(-0x7b8c), 0);
        c.put32(away + 512 + 104, v < 12 ? 0 : 1);
        if (v == 20) {
            c.put8(c.toc(-0x797c), 1);
            set(0x7978, 0);
        }
        if (v == 21) c.put32(manager + 20, 0);
        if (v == 22) c.put32(manager, 64);
        if (v == 23) c.put32(comp + 8, 0);
        if (v == 24) c.put32(club + 48, 0);
        if (v == 25) c.put8(stats + 76, 1);
        if (v == 27) c.put8(message + 96, 3);
        if (v == 28) c.put8(message + 96, 1);
        if (v == 29) c.put8(message + 96, 4);
        if (v == 32) c.put32(message + 16, 3);
        if (v == 34 || v == 35 || v == 36) {
            c.put_f64(pool, 10);
            if (v == 34) c.put16(stats + 464, 3000);
            if (v == 35) c.put16(player + 4, 3000);
        }
        if (v == 37) c.put8(stats + 288, 1);
        if (v == 40) c.put8(player + 69, 20);
        if (v == 41) c.put_f64(data + 16, -40);
        if (v == 43) c.put_f64(data + 16, 75);
        if (v == 45) c.put8(stats + 0x664 + 288, 1);
        if (v == 48) {
            c.put32(stats + 480, 0);
            c.put8(stats + 533, 9);
        }
        if (v == 51) c.put_f64(data + 16, 100);
        if (v == 52) c.put32(club + 584 + 44, club);
        if (v == 54) c.put32(manager + 12, 0);
        if (v == 55) {
            c.put32(club + 44, 0);
            c.put32(club + 584 + 44, 0);
        }
        if (v == 56) c.put8(away + 280, 0);
        if (v == 57) c.put16(stats + 460, 5750);
        if (v == 58) c.put8(manager + 99, 10);
        if (v == 59) c.put8(manager + 101, 15);
        if (v == 60) {
            c.put8(manager + 104, 10);
            c.put8(manager + 105, 10);
        }
        if (v == 61 || v == 62) {
            if (v == 61) c.put32(away + 512 + 104, 0);
            c.put16(rows + 2, 1);
            c.put16(rows + 4, 1);
            c.put16(rows + 6, 1);
        }
        if (v == 65) c.put32(manager + 28, 0);
        if (v == 66) c.put32(other + 28, 0);
        if (v == 67) {
            set(0x7be0, 0);
            c.put32(stats + 404, -1);
        }
        if (v == 70) c.put8(message + 96, 0);
        if (v == 71) {
            c.put32(stats + 0x664 + 404, 0);
            c.put8(stats + 0x664 + 457, 9);
        }
        check_return(suite, *s, reportFixture, [=](State& state, Word target, unsigned) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x102aed80:
                return v != 44;
            case 0x10082f90:
                return v == 26 || (v == 63 && cpu.lr() == 0x101cf600) ? 0 : message;
            case 0x1014c2e0:
                return v == 30;
            case 0x1037fa70:
                return v == 64 ? 32 : 0;
            case 0x1077b770:
                return v == 62 ? 1 : 0;
            case 0x1036d240:
                return v == 31 ? 0 : message;
            case 0x10458280:
                cpu.set_f(1, v == 38 || v == 42 ? 0. : 15.);
                break;
            case 0x10303560:
                cpu.set_f(1, v == 53 ? 0. : 1.);
                if (v == 68) cpu.put32(manager + 20, 0);
                break;
            }
            return 0;
        });
    }
}

void incidents() {
    for (int type : {130, 19, 10, 11, 30, 17})
        for (int v = 0; v < 39; ++v) {
            auto s = input(0x101cfe30);
            Cpu c(*s);
            constexpr Word record = fixture + 0x5000;
            c.set(3, match);
            for (int i = 0x6400; i <= 0x7bec; i += 4) c.put32(toc - i, fixture + 0x7000 + i);
            auto set = [&](int offset, Word val) { c.put32(c.toc(-offset), val); };
            set(0x6428, v ? queue : 0);
            set(0x7be8, club);
            set(0x7be0, manager);
            set(0x7b84, rows);
            set(0x7b88, v < 10 ? rows : rows + 20);
            set(0x79f0, flag);
            c.put32(flag, away);
            c.put16(queue, v == 13 ? 2 : 1);
            c.put32(match + 28, club);
            c.put32(record + 8, v != 2);
            if (v == 12) c.put32(match + 28, away);

            c.put16(record + 20, type);
            c.put32(manager + 20, pool);
            c.put32(manager + 28, pool);
            c.put16(manager + 92, v == 2 ? 25 : v >= 14 ? 33 : Word(v % 3) * 10 + 15);
            c.put16(pool + 10, 6000);
            c.put8(pool + 52, v % 2 ? 16 : 10);
            c.put32(club + 144, manager);
            c.put32(message + 80, v == 2 ? 0x2000000 : 0);
            c.put16(away + 10, v < 4 ? 1 : v < 7 ? 22000 : 500);
            c.put16(away + 12, v < 4 ? 1 : v < 7 ? 22000 : 500);
            for (Word i : {102, 103, 105}) c.put8(manager + i, v < 4 || v == 14 ? 0 : v == 15 ? 1 : v < 8 ? 5 : 10);
            c.put16(rows + 2, 3);
            c.put16(rows + 4, 6);
            if (v == 16) {
                c.put32(match + 28, away);
                c.put32(match + 32, club);
            }
            if (v == 19) c.put32(record + 8, 0);
            if (v == 20) c.put8(manager + 103, 6);
            if (v == 21) {
                c.put8(manager + 103, 1);
                c.put32(message + 80, 0x02000000);
            }
            if (v == 23) c.put32(manager + 20, 0);
            if (v == 24) c.put32(message + 80, 0x04000000);
            if (v == 25) c.put16(pool + 10, 4000);
            if (v == 26) c.put32(club + 144, 0);
            if (v == 27) c.put32(manager + 28, 0);
            if (v == 28) {
                c.put16(manager + 92, 18);
                c.put8(manager + 103, 15);
            }
            if (v >= 30) {
                c.put8(manager + 102, -4);
                c.put8(manager + 103, -3);
                c.put8(manager + 105, -2);
                c.put16(manager + 92, v % 3 * 10 + 15);
            }
            check_return(suite, *s, reportResults, [=](State& state, Word target, unsigned) -> Word {
                switch (target) {
                case 0x10738e00:
                    return v == 1 ? 0 : record;
                case 0x1077b770:
                    return v % 4;
                case 0x10082f90:
                    return v == 18 ? 0 : message;
                case 0x100c7d00:
                    return v == 17;
                case 0x10658480:
                    return v == 22;
                case 0x1014c2e0:
                    return v == 29;
                case 0x1037fa70:
                    return v == 2 || v == 4 || v == 20 || (Cpu(state).lr() == 0x101d0148 && v == 16) ? 64 : 0;
                }
                return 0;
            });
        }
}

void advancement() {
    for (int v = 0; v < 16; ++v) {
        auto s = input(0x101cd5c0);
        Cpu c(*s);
        c.set(4, v > 7);
        c.put32(toc - 0x7ac8, manager);
        c.put32(manager, away);
        c.put32(away + 4, v == 0 ? 0x40000 : v == 1 ? 0x80000 : v == 2 ? 0xc0000 : 0);
        c.put8(toc - 0x391a, v == 2);
        c.put32(toc - 0x3918, 100);
        c.put32(queue + 48, v == 2 ? -1 : 0);
        c.put32(rows + 88, v == 3 ? 0 : match);
        c.put32(toc - 0x7b4c, club);
        c.put32(toc - 0x7b20, club);
        c.put8(rows + 104, v == 11 ? 2 : 0);
        check_return(suite, *s, advanceBackground, [=](State&, Word target, unsigned n) -> Word {
            switch (target) {
            case 0x101d3f60:
                return (v == 4 || v == 9) && n == 1 ? 1 : v % 2 ? 8 : 2;
            case 0x10773520:
                return v == 7 ? 0 : manager;
            default:
                return 0;
            }
        });
    }
    for (int v = 0; v < 29; ++v) {
        auto s = input(0x101ccdb0);
        Cpu c(*s);
        constexpr Word engine = fixture + 0x1000, screen = fixture + 0x9000, viewers = fixture + 0xe000;
        constexpr Word summary = viewers + 256, previous = fixture + 0xf000;
        c.set(4, v == 0 || v == 27 ? 0 : rows);
        c.put32(toc - 0x7bb0, fixture + 0x5000);
        c.put32(toc - 0x7b4c, manager);
        c.put32(rows + 88, engine);
        c.put32(rows + 92, viewers);
        c.put32(rows + 96, summary);
        c.put32(queue + 56, rows + 108);
        if (v > 14) c.put32(rows + 108 + 96, previous);
        c.put32(engine + 0x79f4, screen);
        c.put8(screen + 0x4070, v == 7 ? 90 : 20);
        c.put8(screen + 5, (v >= 8 && v <= 10) || v == 28);
        c.put8(viewers, (v >= 3 && v <= 6) ? 8 : v == 1 || v == 2 ? 1 : 0);
        c.put8(viewers + 72, v == 1 || v == 2);
        c.put8(viewers + 40, v == 1);
        c.put8(viewers + 75, v == 11);
        c.put8(viewers + 85, v == 6);
        c.put32(viewers + 76, 10);
        c.put8(viewers + 84, v >= 8);
        if (v >= 16) {
            c.put8(engine + 0xe03d, 1);
            c.put8(engine + 0xe073, 2);
            c.put8(engine + 0x7928, 1);
            c.put16(engine + 0x7948, 22);
            c.put16(summary + 78, v % 2);
        }
        check_return(suite, *s, advanceWatched, [=](State& state, Word target, unsigned) -> Word {
            switch (target) {
            case 0x101cd5c0:
                return v != 7 && v != 27;
            case 0x102036f0:
                return v != 3;
            case 0x10201ef0:
                return v == 6 || v == 9 ? 0 : match;
            case 0x101ff180:
                return v % 2 || v == 28 ? 1 : 2;
            case 0x101d3f60:
                return v == 12 ? 2 : v == 13 ? 8 : v == 14 ? 4 : 1;
            case 0x101ce350:
                return v == 18 && Cpu(state).r(5) == summary;
            default:
                return 0;
            }
        });
    }
}

void driver() {
    for (int v = 0; v < 41; ++v) {
        auto s = input(0x101cb9d0);
        Cpu c(*s);
        for (int i = 0x6400; i <= 0x7bec; i += 4) c.put32(toc - i, fixture + 0x7000 + i);
        c.put32(queue + 36, v < 3 ? v : 1);
        for (int i = 0; i < v && i < 2; ++i) c.put8(rows + i * 108 + 71, v < 3 ? -2 : v == 3 ? 0 : -1);
        if (v == 3) c.put32(rows + 96, manager);
        c.put8(match, v != 9 && v < 19);
        if (v == 19 || v == 20 || v == 26 || v == 27) c.put32(rows + 24, pool);
        if (v == 20 || v == 21 || v == 27 || v == 28) c.put8(rows + 75, -1);
        c.put8(c.toc(-0x745c), v == 6 || v == 22 || v == 23);
        c.put32(c.toc(-0x7be4), 16);
        c.put32(c.toc(-0x7be0), manager);
        if (v >= 10 && v < 19) {
            if (v >= 11 && v <= 13) c.put8(manager + 112 + 107, 1);
            c.put8(c.toc(-0x642c), 1);
            c.put8(rows + 84, 1);
            c.put8(manager + 107, 1);
            c.put32(rows + 96, fixture + 0x6000);
        }
        if (v == 22 || v == 23) {
            c.put8(manager + 107, 1);
            if (v == 22) c.put32(manager + 36, club);
        }
        if (v == 24) c.put8(c.toc(-0x642c), 1);
        if (v >= 30 && v <= 36) {
            c.put8(c.toc(-0x642c), 1);
            c.put8(rows + 71, v == 30 ? -2 : v == 31 ? 1 : -1);
            c.put32(rows + 96, fixture + 0x6000);
            if (v == 32) c.put32(rows + 88, match);
            if (v >= 33) {
                c.put8(rows + 84, 1);
                c.put8(manager + 107, 1);
                c.put32(queue + 56, rows);
            }
        }
        if (v == 37 || v == 38) c.put8(c.toc(-0x745c), 1);
        if (v == 37) {
            c.put8(manager + 107, 1);
            c.put32(manager + 32, club);
        }
        check_return(suite, *s, runDay, [=](State& state, Word target, unsigned) -> Word {
            switch (target) {
            case 0x10773520:
                if (Cpu(state).r(3) == 0x58) return v == 10 ? 0 : fixture + 0x5000;
                return Cpu(state).r(3) == 0xe0bc ? (v == 4 ? 0 : match) : (v == 5 ? 0 : manager);
            case 0x102aa3d0:
                return fixture + 0x4000;
            case 0x1076fe80:
                if (v == 38) return 0;
                Cpu(state).put8(Cpu(state).toc(-0x7bac), 1);
                return 0;
            case 0x10147e70:
                return v != 33;
            case 0x101cd5c0:
                if (v == 24) Cpu(state).put8(Cpu(state).toc(-0x642c), 0);
                return 0;
            case 0x1014c2e0:
                return v == 24 || v == 39 || (v == 40 && Cpu(state).r(3) == away) ||
                       (v == 11 && Cpu(state).r(3) == club) || (v == 12 && Cpu(state).r(3) == away);
            case 0x101494b0:
                return v == 13 || v == 14 || v == 33;
            case 0x10147bc0:
                return Cpu(state).r(4) == manager ? 55 : 90;
            case 0x10430550:
                if (v >= 26 && v < 30) Cpu(state).put32(queue + 36, 0);
                return 0;
            case 0x1073ffe0:
                return v == 34 ? Word(-1) : v == 13 || Cpu(state).r(4) == manager ? 0 : 1;
            case 0x1073c730:
                if (v == 33) Cpu(state).put8(rows + 84, 0);
                if (v != 35) Cpu(state).put32(rows + 88, match);
                Cpu(state).put8(rows + 71, 0);
                return 0;
            case 0x100c96e0:
                return v == 39 ? 0 : manager;
            case 0x101d3f60:
                if ((v == 36 || v == 39) && Cpu(state).u8(rows + 104) != 1) return 1;
                return v == 7 || v == 14 ? 8 : 2;
            default:
                return 0;
            }
        });
    }
}

void variations() {
    // Fixed seed, changing signed draw limits, salt, rollover and samples.
    Word seed = 0x6d617463;
    auto next = [&] {
        seed = seed * 1664525u + 1013904223u;
        return seed;
    };
    for (unsigned trial = 0; trial < 128; ++trial) {
        auto s = input(0x101cf8b0);
        Cpu c(*s);
        c.set(3, next());
        c.put32(toc - 0x7b90, queue);
        c.put32(toc - 0x7b8c, club);
        c.put32(toc - 0x7b88, queue + 4);
        c.put32(toc - 0x7b84, queue + 8);
        c.put32(toc - 0x52fc, pool);
        c.put32(queue, next() & 65535);
        c.put32(queue + 4, club + 2 * (trial % 3));
        c.put32(queue + 8, club);
        c.put32(club, next());
        c.put32(club + 4, next());
        c.put_f64(pool + 72, 4503601774854144.);
        c.put_f64(pool + 80, 65535.);
        const Word refill = next();
        check_return(suite, *s, drawBounded, [=](State&, Word target, unsigned) -> Word {
            require(target == 0x1077b770, "Unexpected recursion at case " + std::to_string(trial));
            return refill;
        });
    }
    // The first call may abort after the frame has been published.
    for (auto [pc, body] : std::initializer_list<std::pair<Word, Rewrite>>{{0x101cb9d0, runDay},
                                                                           {0x101ccdb0, advanceWatched},
                                                                           {0x101cd880, fileResult},
                                                                           {0x101cca40, openViewer},
                                                                           {0x101d0de0, playerReactions}}) {
        auto s = input(pc);
        Cpu(*s).set({{3, queue}, {4, 0}});
        check_return(suite, *s, body, alerts, 1);
    }
}

bool reachableDay(Word pc) {
    // All corrections fit a signed 16-bit magnitude after the wrapped
    // tenfold product and division. The incident and reaction limits
    // are signed bytes, so their inlined wide draws cannot run either.
    if (pc >= 0x101cfa18 && pc <= 0x101cfd80) return false;
    for (Word start : {0x101cfff8, 0x101d0208, 0x101d04cc, 0x101d087c, 0x101d0a60, 0x101d0c28, 0x101d10f4})
        if (pc >= start && pc < start + 53 * 4) return false;
    return pc != 0x101d10a4 && pc != 0x101d10a8; // winner draw already requires factor > 2
}
bool possibleJump(Word pc) {
    switch (pc) {
    // Addresses within an allocated 16-manager table are nonzero.
    case 0x101ce79c:
    case 0x101ce7f8:
    // The person or club has already been dereferenced on this path.
    case 0x101ceeb8:
    case 0x101d1288:
    case 0x101d06b8:
    case 0x101d071c:
    case 0x101d077c:
    // Negative remainder arm after the winner's positive-bound guard.
    case 0x101d11ec:
        return false;
    default:
        return true;
    }
}
void report() {
    unsigned complete = 0, stops = 0;
    for (const auto& [entry, stats] : suite.totals) {
        require(stats.returned && stats.result_control && stats.call_control, hex_address(entry) + " controls");
        complete += stats.returned;
        stops += stats.interrupted;
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " interrupted " << stats.interrupted << "\n";
    }
    const auto counts = check_coverage("MATCH_DAY.CPP", suite.totals, match_day_shape, reachableDay, possibleJump);
    require(counts.entries == 21 && counts.instructions == 6496 && counts.reached == 5904 && counts.calls == 411 &&
                stops == 5,
            "Incomplete match day checks");
    std::cout << complete << " matching returns, " << stops << " interrupted calls\n";
}
} // namespace cm::checks::day
int main() try {
    using namespace cm::checks::day;
    queries();
    groups();
    build();
    detail();
    viewers();
    simulation();
    results();
    draws();
    reactions();
    ratings();
    incidents();
    advancement();
    driver();
    variations();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
