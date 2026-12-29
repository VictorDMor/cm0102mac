#include "contract.hpp"
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool stadium_reference(State&, std::uint32_t, bool);
void stadium_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape stadium_shape(Word);
}

namespace cm::checks::grounds {
using namespace cm::checks::isolated;
Suite<stadium_reference> suite("Stadium");

Word reply(State& s, Word target, unsigned) {
    Cpu c(s);
    switch (target) {
    case 0x10780fd8:
        c.put32(c.sp() + 0x14, c.r(2));
        c.set(2, 0x1212);
        c.set_f(1, std::sqrt(c.f(1)));
        return 0;
    case 0x10775170:
    case 0x107735a0:
    case 0x10715880:
    case 0x10775600:
        return 0;
    case 0x10739890:
    case 0x10768810:
    case 0x1077b720:
    case 0x10769b60:
    case 0x10768300:
    case 0x104b3320:
    case 0x10739ef0: return 0;
    case 0x1077dc90: return c.u8(c.r(3));
    case 0x10775130:
    case 0x107751b0: return c.u8(cells + 80) ? 0 : (s.r<4>(guest::reg::lr) < 0x104b3400 ? bookings : indexRows);
    case 0x1049d330:
        c.put32(c.r(5), 1);
        return 1;
    case 0x107156f0:
        c.put32(c.r(3), (151 << 16) | 2003);
        return c.r(3);
    case 0x100c76c0: return home;
    default: throw std::runtime_error("Unexpected call " + hex_address(target));
    }
}
auto writes(const Effects& effects) {
    std::vector<std::array<std::uint64_t, 3>> result;
    for (const auto& item : effects.log)
        if (item.kind == 2 && (item.address < stack - 0x800 || item.address >= stack + 0x100))
            result.push_back({item.address, item.size, item.value});
    return result;
}

void check(const State& initial, Rewrite body, const Reply& service = reply, unsigned stop = 0, bool fault = false) {
    auto& stats = suite.totals[initial.pc];
    const auto label = hex_address(initial.pc) + " #" + std::to_string(stats.returned);
    auto reference = clone(initial), actual = clone(initial);
    Coverage coverage;
    Plan plan{.reply = service, .stop_at = stop, .fault = fault};
    Services old(plan), modern(plan);
    Effects before, after;
    std::string error;
    {
        Scope<Coverage> evidence(active_sites, &coverage);
        error = suite.run(*reference, old, before, nullptr);
    }
    require(plan.accepts(error, old.interrupted), label + " original " + error);
    const auto observed = suite.run(*actual, modern, after, body);
    require(error == observed && plan.accepts(observed, modern.interrupted), label + " C++ " + observed);
    const auto trace = [&] {
        require(old.calls.size() == modern.calls.size(), label + " call count");
        for (unsigned i = 0; i < old.calls.size(); ++i) {
            const auto& a = old.calls[i];
            const auto& b = modern.calls[i];
            require(a.target == b.target && a.back == b.back, label + " call order");
            abi(a.inputs, b.inputs, a.target, true, label + " call " + hex_address(a.back));
        }
    };
    trace();
    memory(*reference, *actual, label, fault);
    require(writes(before) == writes(after), label + " write order");
    if (stop || fault) {
        if (stop) ++stats.interrupted;
        else ++stats.faults;
        return;
    }
    const auto result_check = [&] { abi(reference->registers, actual->registers, initial.pc, false, label); };
    result_check();
    stats.sites.insert(coverage.sites.begin(), coverage.sites.end());
    stats.edges.insert(coverage.edges.begin(), coverage.edges.end());
    for (const auto& call : old.calls) stats.continuations.emplace(call.target, call.back);
    ++stats.returned;

    // Corrupt only the tested side after an accepted comparison. A control
    // succeeds only when the corresponding contract rejects that change.
    if (!stats.result_control) {
        actual->registers[12] ^= 1;
        try { result_check(); }
        catch (const std::runtime_error& e) {
            stats.result_control = std::string_view(e.what()).starts_with(label + " GPR");
        }
        require(stats.result_control, label + " missed result mutation");
    }
    if (!stats.call_control && !modern.calls.empty()) {
        const auto saved = modern.calls.front().inputs;
        modern.calls.front().inputs[12] ^= 1;
        bool detected = false;
        try { trace(); }
        catch (const std::runtime_error& e) {
            detected = std::string_view(e.what()).find("GPR byte 12") != std::string_view::npos;
        }
        require(detected, label + " missed argument mutation");
        modern.calls.front().inputs = saved;
        if (modern.calls.size() >= 2) std::swap(modern.calls[0], modern.calls[1]);
        else modern.calls.front().back ^= 4;
        try { trace(); }
        catch (const std::runtime_error& e) { stats.call_control = e.what() == label + " call order"; }
        require(stats.call_control, label + " missed call mutation");
    }
}

void records() {
    std::mt19937 rng(0x5ad1);
    for (unsigned i = 0; i < 24; ++i) {
        auto s = input(0x104b37a0);
        Cpu c(*s);
        c.put32(manager, rng());
        c.put32(ground, rng());
        c.put16(manager + 4, rng());
        c.put16(ground + 4, i % 3 ? rng() : c.u16(manager + 4));
        c.put16(manager + 6, 2001);
        c.put16(ground + 6, i % 4 ? 2001 : 2000 + i % 5);
        check(*s, owner::byDate);
        c.put32(manager + 12, i % 5 ? grounds : 0);
        c.put32(ground + 12, i % 4 ? grounds + 80 : 0);
        c.put32(grounds + 4, rng());
        c.put32(grounds + 84, rng());
        if (i % 2 == 0) {
            c.put32(ground, c.u32(manager));
            c.put32(ground + 4, c.u32(manager + 4));
        }
        s->pc = 0x104b36d0;
        check(*s, owner::byNation);
        s->pc = 0x104b3720;
        check(*s, owner::byRegion);
        s->pc = 0x104b3770;
        check(*s, owner::byCapacity);
        s->pc = 0x104b3000;
        c.put_f64(manager, Int(rng()) / 1.e8);
        c.put_f64(manager + 8, 1.);
        c.put_f64(ground, i ? .125 : c.f64(manager));
        c.put_f64(ground + 8, i ? 9. : 1.);
        check(*s, owner::distance);
    }
    for (Word i = 0; i <= 8; ++i) {
        auto s = input(0x104af160);
        Cpu c(*s);
        c.set(3, i == 8 ? 0 : manager);
        c.set(4, i & 1 ? 1 : -1);
        c.put32(manager, i & 2 ? bookings : 0);
        c.put32(manager + 12, i & 4 ? indexRows : 0);
        check(*s, owner::destroy);
        s->pc = 0x104b3070;
        c.set({{3, manager}, {4, ground}});
        c.put32(manager + 4, 3);
        c.put32(day, i * 65536 + 2002);
        check(*s, owner::available);
    }
}

void management() {
    for (Word i = 0; i < 7; ++i) {
        auto s = input(0x104b3110);
        Cpu c(*s);
        if (i == 0) c.set(4, 0);
        if (i == 1) c.set(5, 0);
        c.put8(cells + 80, i == 2 || i == 6);
        if (i >= 4) {
            c.put32(manager, bookings);
            c.put32(manager + 4, 3);
            c.put32(manager + 8, i == 4 ? 6 : 3);
        }
        c.put32(day, 0x432107d2);
        c.put8(day + 4, 1);
        c.put32(ground, 123);
        check(*s, owner::reserve);
    }
    for (Word i = 0; i < 10; ++i) {
        auto s = input(0x104b3320);
        Cpu c(*s);
        if (i == 1) c.put32(manager + 12, indexRows);
        c.put32(toc - 0x7568, cells + 4);
        c.put32(toc - 0x7424, cells + 8);
        c.put32(toc - 0x7548, cells + 12);
        for (Word slot : {0x7bc0, 0x6948, 0x6950}) c.put32(toc - slot, cells + 16);
        c.put32(cells + 8, i ? nation : 0);
        c.put32(cells + 12, grounds);
        c.put32(cells + 4, i < 2 ? 0 : 31);
        c.put8(cells + 80, i == 2);
        c.put32(city + 24, i == 3 ? 0 : nation);
        c.put32(nation + 0x74, i == 4 ? 0 : home);
        c.put32(nation + 0x68, i == 5 ? 2 : 1);
        c.put32(nation + 0x7c, grounds);
        c.put8(nation + 0x120, i == 6);
        for (Word j = 0; j < 31; ++j) {
            const auto row = grounds + 80 * j;
            c.put32(row + 16, i == 7 && j == 0 ? 0 : city);
            c.put8(row + 24, i == 7 && j == 1 ? 0 : 1);
            c.put32(row + 4, j == 2 ? 4000 : 5000);
        }
        check(*s, owner::rebuild, [i](State& st, Word target, unsigned n) {
            if (i == 8 && target == 0x107751b0) return Word(0);
            return reply(st, target, n);
        });
    }
    for (Word i = 0; i < 12; ++i) {
        auto s = input(0x104af1d0);
        Cpu c(*s);
        c.set(4, day);
        c.put32(toc - 0x7a10, cells + 4);
        c.put32(toc - 0x7b98, cells + 8);
        c.put32(toc - 0x7548, cells + 12);
        c.put32(cells + 8, nation);
        c.put32(cells + 12, grounds);
        c.put32(grounds, 1);
        c.put32(nation + 0x7c, i == 0 ? grounds : 0);
        c.put32(toc - 0x374c, i == 2 ? -1 : 1);
        c.put16(day, i < 2 ? 0 : i < 4 ? 151 : i == 4 ? -1 : 30);
        c.put16(day + 2, i < 2 ? 2002 : 2003);
        if (i > 5) {
            c.put32(manager, bookings);
            c.put32(manager + 4, 3);
            for (Word j = 0; j < 3; ++j) {
                c.put16(bookings + j * 12 + 4, i == 7 || j == 0 ? 20 : 31);
                c.put16(bookings + j * 12 + 6, i == 8 ? 2004 : i == 9 ? 2002 : 2003);
            }
        }
        check(*s, owner::update);
    }
}

void storage() {
    for (Word i = 0; i < 3; ++i) {
        auto s = input(0x104aef90);
        Cpu c(*s);
        c.put32(toc - 0x46d8, path + 32);
        c.put32(toc - 0x46d4, path + 64);
        c.put32(path + 32, 0x02424200);
        c.put32(path + 64, 0x02414100);
        c.put32(toc - 0x7b04, cells + 4);
        c.put32(toc - 0x7be8, cells + 8);
        c.put32(toc - 0x7b50, cells + 12);
        c.put32(cells + 4, 2);
        c.put32(cells + 8, home);
        c.put32(cells + 12, 2);
        check(*s, owner::initialize, [i](State& st, Word target, unsigned n) -> Word {
            Cpu cpu(st);
            if (target == 0x1077fee0) {
                cpu.put32(cpu.sp() + 20, cpu.r(2));
                cpu.set(2, 0);
                return i == 2 && n == 1;
            }
            if (target == 0x10727890) return 0;
            if (target == 0x104af460) return i == 0;
            if (target == 0x100ce250) return cpu.r(3) == home;
            return reply(st, target, n);
        });
    }
    for (bool read : {false, true}) {
        // Each record boundary in turn returns a short transfer. Also test
        // both allocation failures, the old save version and empty tables.
        for (int failure = -4; failure <= (read ? 10 : 8); ++failure) {
            auto s = input(read ? 0x104af460 : 0x104afa30);
            Cpu c(*s);
            c.put32(toc - 0x7548, cells + 12);
            c.put32(cells + 12, grounds);
            c.put32(toc - 0x7b74, cells + 16);
            c.put32(cells + 16, 0x3e029);
            const Word length = failure == -3 ? 0 : 2;
            c.put32(grounds + 80, 1);
            c.put32(manager + 4, length);
            c.put32(manager + 8, failure == -4 ? 0 : 2);
            c.put32(manager + 16, length);
            c.put32(manager + 20, failure == -4 ? 0 : 3);
            if (!read || failure == -4) {
                c.put32(manager, bookings);
                c.put32(manager + 12, indexRows);
            }
            c.put32(indexRows + 12, read ? 1 : grounds + 80);
            c.put32(indexRows + 28, read ? -1 : 0);
            check(*s, read ? owner::load : owner::save, [=](State& st, Word target, unsigned n) -> Word {
                Cpu cpu(st);
                switch (target) {
                case 0x10746280: return path;
                case 0x10739de0: return failure == 0 ? 0 : path + 80;
                case 0x10775130: {
                    const bool first = cpu.r(3) == 24;
                    return failure == (first ? 9 : 10) ? 0 : first ? bookings : indexRows;
                }
                case 0x10775550: return failure == -2 ? 0x3e028 : 0x3e029;
                case 0x107766f0: return 0;
                case 0x10775fe0:
                case 0x10776360: {
                    const auto addr = cpu.r(3);
                    const int item = addr == manager + 8 ? 1 : addr == manager + 4 ? 2 : addr == bookings ? 3 :
                        addr == manager + 20 ? 4 : addr == manager + 16 ? 5 : addr == manager + 24 ? 6 :
                        addr == indexRows ? 7 : 8;
                    if (item == 7 && !read) {
                        require(cpu.u32(indexRows + 12) == 1 && cpu.u32(indexRows + 28) == Word(-1),
                                "Ground IDs on disk");
                    }
                    return cpu.r(5) - (failure == item);
                }
                default: return reply(st, target, n);
                }
            });
        }
    }
}

void scoring() {
    // Distances in the original units, crossing every threshold from both sides.
    const auto trial = [](Word flags, int seats, Word missing, std::array<Word, 3> distances,
                          Word a = 0, Word b = 0, bool international = false, Word rollover = 8) {
        auto s = input(0x104b28c0);
        Cpu c(*s);
        constexpr Word match = fixture + 0x50, samples = cells + 100;
        c.set({{5, flags}, {6, home}, {7, away}, {8, missing == 7 ? 0u : match}});
        c.put32(toc - 0x7a10, cells);
        c.put32(toc - 0x7b98, cells + 4);
        c.put32(toc - 0x7b80, day);
        c.put32(cells + 4, nation);
        c.put32(nation + 0x7c, missing == 6 || missing == 8 ? ground : 0);
        c.put16(day + 2, missing == 6 ? 2003 : 2004);
        c.put32(match + 0x1c, home);
        c.put32(match + 0x20, away);
        c.put32(home + 8, a);
        c.put32(away + 8, b);
        c.put32(home + 0x3c, missing == 1 ? 0 : grounds);
        c.put32(grounds + 16, missing == 2 ? 0 : city);
        c.put32(away + 0x3c, missing == 3 ? 0 : grounds + 80);
        c.put32(grounds + 96, missing == 4 ? 0 : city + 56);
        c.put32(ground + 16, missing == 5 ? 0 : city + 112);
        c.put32(ground + 4, seats);
        c.put32(toc - 0x7b90, cells + 8);
        c.put32(toc - 0x7b8c, samples);
        c.put32(toc - 0x7b88, cells + 12);
        c.put32(toc - 0x7b84, cells + 16);
        c.put32(cells + 8, 202);
        c.put32(cells + 12, samples + rollover);
        c.put32(cells + 16, samples);
        c.put16(samples + 2, 65499);
        c.put16(samples + 4, 40533);
        for (const auto& [at, value] : {std::pair{0, 1.}, {0x80, .8}, {0x88, .1}, {0x90, 65535.},
             {0xa0, .5}, {0xb0, 1.5}, {0xd8, 4503601774854144.}, {0xf8, 200000.}, {0x100, 180000.},
             {0x108, 140000.}, {0x110, 50000.}, {0x118, 1.7}, {0x120, 1.2}, {0x128, 12000.},
             {0x130, .3}, {0x138, .7}, {0x140, .9}, {0x148, 250.}})
            c.put_f64(pool + at, value);
        check(*s, owner::score, [=](State& st, Word target, unsigned n) -> Word {
            if (target == 0x104b3000) return distances.at(n - 1);
            if (target == 0x100c7d00) return international;
            if (target == 0x1077b770) return 0x12345678;
            if (target == 0x104b21b0) return 2;
            return reply(st, target, n);
        });
    };
    for (Word missing = 0; missing < 9; ++missing) trial(8, 13000, missing, {10, 5, 6});
    trial(8, 10000, 0, {});
    for (Word d : {10, 100}) {
        for (Word x : {12, 16, 35, 70, 120}) {
            trial(8, 25000, 0, {d, x, x});
            trial(8, 25000, 0, {d, 11, x});
        }
    }
    for (int seats : {0, 1, 13000, 65535, 65536, 90000, -1, -67000})
        trial(4, seats, 0, {}, 0, 0, false, seats == 13000 || seats == 90000 ? 0 : 8);
    for (int seats : {1700, 3200, 5500, 7400, 9100, 10001, 19000}) trial(32, seats, 7, {});
    trial(32, 17000, 0, {}, 400, 200);
    trial(32, 17000, 0, {}, 5000, 5000);
    trial(32, 17000, 0, {}, 50000, 10000);
    trial(32, 17000, 0, {}, 10000, 50000);
    trial(40, 17000, 0, {29, 10, 22}, 0, 0, true, 0);
}

void searches() {
    struct Scenario {
        Word flags = 0, filter = 0, cached = 0, rows = 5, start = 0, national = 0, sides = 0;
        bool blocked = false, fixed = false, empty = false, international = false, noMatch = false;
    };
    const auto trial = [](Scenario x) {
        auto s = input(0x104b05f0);
        Cpu c(*s);
        constexpr Word game = fixture + 64;
        c.put32(manager + 12, x.empty ? 0 : indexRows);
        c.put32(manager + 16, x.rows);
        c.put8(manager + 24, x.cached);
        c.put32(toc - 0x7ad8, cells + 8);
        c.put32(toc - 0x374c, x.rows == 7 ? 1 : -1);
        c.put32(game, x.fixed ? 0 : 1);
        c.put32(nation + 0x7c, grounds);
        c.put32(nation + 0x68, 1);
        c.put32(city + 8, 1);
        for (Word j = 0; j < x.rows; ++j) {
            const Word row = indexRows + 16 * j;
            c.put32(row, j == 0 && x.start ? 0 : j + 1 < x.rows ? 1 : 2);
            c.put32(row + 4, j >= 3 ? 2 : 1);
            c.put8(row + 8, x.national == 1 && j == 0);
            c.put32(row + 12, grounds + 80 * j);
            c.put32(grounds + 80 * j, j);
        }
        c.put32(home + 0x3c, grounds);
        c.put32(away + 0x3c, grounds + 80);
        c.set({{4, x.flags}, {5, x.filter == 2 ? city : 0}, {6, x.filter == 1 ? nation : 0}, {7, day},
               {8, x.sides ? home : 0}, {9, x.sides > 1 ? away : 0}, {10, x.noMatch ? 0 : game}});
        check(*s, owner::search, [=](State& st, Word target, unsigned n) -> Word {
            Cpu cpu(st);
            switch (target) {
            case 0x10775600: return x.empty ? 0 : indexRows + x.start * 16;
            case 0x10781320: {
                cpu.put32(cpu.sp() + 20, cpu.r(2));
                cpu.set(2, 0);
                const Word key = x.filter == 1 ? 0 : 4;
                return cpu.u32(cpu.r(3) + key) - cpu.u32(cpu.r(4) + key);
            }
            case 0x100c7d00: return x.international;
            case 0x104b3070: return !x.blocked;
            case 0x104b3110: return 0;
            case 0x104b28c0: return 3;
            default: return reply(st, target, n);
            }
        });
    };
    for (Word filter = 0; filter <= 2; ++filter) {
        trial({.filter = filter, .cached = filter ? filter : 3, .start = 2});
        trial({.filter = filter, .empty = true});
    }
    trial({.rows = 1});
    trial({.rows = 32, .sides = 1});
    trial({.rows = 7, .sides = 2});
    trial({.sides = 2});
    trial({.sides = 2, .international = true, .noMatch = true});
    trial({.flags = 4, .national = 1});
    trial({.flags = 2, .national = 1});
    for (Word flags : {0, 2, 4, 8, 32}) trial({.flags = flags, .filter = 1, .blocked = true});
    for (Word slot = 0; slot < 9; ++slot)
        trial({.flags = 64u << slot, .rows = 12, .sides = 2});
    trial({.flags = 64, .national = 1, .fixed = true});
    trial({.flags = 64, .blocked = true});
    trial({.flags = 64, .noMatch = true});
    trial({.flags = 128, .rows = 12, .blocked = true});
    trial({.flags = 0x7fc0, .rows = 12, .blocked = true});
}

void selection() {
    struct Scenario {
        Word flags = 0, hosts = 0, year = 2005, mode = 0;
        bool international = false, unavailable = false, fallback = false;
    };
    const auto trial = [](Scenario x) {
        auto s = input(0x104aff20);
        Cpu c(*s);
        constexpr Word game = fixture + 64, comp = fixture + 0x290;
        const auto m = x.mode;
        c.set({{4, x.flags}, {5, m == 1 ? 0 : game}, {6, m == 2 ? Word(-1) : 1}});
        c.put32(toc - 0x7594, cells);
        c.put32(toc - 0x7a10, cells + 4);
        c.put32(toc - 0x7b98, cells + 8);
        c.put32(toc - 0x7a30, cells + 12);
        c.put32(toc - 0x7a14, cells + 16);
        c.put32(toc - 0x7a00, cells + 20);
        c.put32(toc - 0x7424, cells + 24);
        c.put32(toc - 0x7b54, cells + 28);
        c.put32(toc - 0x7314, cells + 32);
        c.put32(toc - 0x7be8, cells + 36);
        c.put32(toc - 0x757c, cells + 40);
        c.put32(toc - 0x7548, cells + 44);
        c.put32(toc - 0x374c, m == 3 ? 1 : -1);
        c.put32(cells, 1);
        c.put32(cells + 4, m == 4 ? 2 : 1);
        c.put32(cells + 8, nation);
        c.put32(cells + 16, m == 5 ? 1 : 3);
        c.put32(cells + 20, m == 6 || m == 7 ? 1 : 4);
        c.put32(cells + 36, home);
        c.put32(cells + 44, grounds);
        c.put32(home, m == 8 ? 0 : 1);
        c.put32(away, m == 9 ? 0 : 2);
        c.put32(home + 44, m == 10 ? 0 : nation);
        c.put32(home + 60, m == 11 ? 0 : ground);
        c.put32(ground + 4, m == 12 ? 40000 : 20000);
        c.put32(nation + 104, m == 13 ? 2 : 1);
        c.put32(nation + 124, m == 14 ? 0 : grounds);
        c.put32(nation + 0x128 + 124, grounds);
        c.put32(game, m == 15 ? 1 : 0);
        c.put32(game + 20, m == 17 ? 0 : comp);
        c.put32(game + 28, home);
        c.put32(game + 32, away);
        c.put16(game + 42, x.year);
        c.put8(game + 66, m == 16 ? -1 : 0);
        c.put32(comp + 8, m == 18 ? 0 : nation);
        check(*s, owner::select, [=](State& st, Word target, unsigned n) -> Word {
            Cpu cpu(st);
            switch (target) {
            case 0x107156b0:
                cpu.put16(cpu.r(3) + 2, x.year);
                return cpu.r(3);
            case 0x100c7d00: return x.international;
            case 0x104b3070: return !x.unavailable;
            case 0x104b3110: return 0;
            case 0x10494d20: return m == 7;
            case 0x1049d1c0:
                cpu.put32(cpu.r(6), 0);
                cpu.put32(cpu.r(7), 1);
                return x.hosts;
            case 0x104b05f0: return x.fallback ? 0 : grounds;
            default: return reply(st, target, n);
            }
        }, 0, m == 17);
    };
    for (Word mode : {0, 1, 5, 6, 7, 10, 11, 12, 13, 15, 16})
        trial({.mode = mode, .unavailable = mode >= 5 && mode <= 7});
    trial({.year = 2001});
    trial({.year = 2001, .mode = 4, .international = true, .unavailable = true});
    trial({.year = 2001, .international = true, .unavailable = true});
    trial({.mode = 11, .international = true});
    for (Word flags : {1, 16, 0x8000}) trial({.flags = flags});
    trial({.flags = 16, .mode = 2});
    trial({.flags = 0x8000, .mode = 8});
    trial({.flags = 0x8000, .mode = 9});
    for (Word mode : {0, 3, 4, 14, 17, 18}) trial({.flags = 4, .mode = mode});
    trial({.flags = 4, .mode = 14, .international = true});
    trial({.flags = 32, .hosts = 1, .fallback = true});
    for (Word flags : {2, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384})
        trial({.flags = flags, .hosts = 2, .fallback = true});
    trial({.flags = 64, .hosts = 2, .mode = 14, .international = true, .fallback = true});
}

void run() {
    records();
    selection();
    searches();
    scoring();
    storage();
    management();
    require(suite.totals.size() == owner::entries.size(), "Incomplete stadium set");
    unsigned returned = 0;
    for (Word entry : owner::entries) {
        const auto& stats = suite.totals.at(entry);
        require(stats.returned && stats.result_control && (stats.call_control || stadium_shape(entry).calls.empty()),
                "Incomplete controls " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << ", sites " << stats.sites.size()
                  << ", calls " << stats.continuations.size() << ", faults " << stats.faults << "\n";
        returned += stats.returned;
    }
    std::cout << returned << " returned cases, result and call controls verified\n";
    // A later year in the right record has already returned -1 at 0x104b3808.
    check_coverage("Stadium", suite.totals, stadium_shape, [](Word pc) {
        // 04b0 requires a non-null ground, stored then read back at 04d4.
        return pc != 0x104b3834 && pc != 0x104b3838 && pc != 0x104b04f0 && pc != 0x104b04f4;
    }, [](Word pc) {
        // Only completed runs count. A missing competition reaches the
        // mandatory competition ID read at 0330 (fault tested separately).
        // The fixture was checked at ff64. Its home team is dereferenced
        // at 0124 and no intervening call changes the participating teams.
        if (pc == 0x104b0070 || pc == 0x104b0208 || pc == 0x104b0214) return false;
        // Each co-host chain has already tested every earlier flag. Its
        // last flag must be present to have entered the chain at all.
        return pc != 0x104b03b8 && pc != 0x104b043c;
    });
}
}
int main() {
    try { cm::checks::grounds::run(); }
    catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
