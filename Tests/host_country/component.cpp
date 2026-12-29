#include "input.hpp"
#include "support/return_comparison.hpp"
#include <random>

namespace cm::aot {
bool host_country_reference(State&, std::uint32_t, bool);
void host_country_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape host_country_shape(Word);
}

namespace cm::checks::hosts {
using namespace cm::checks::isolated;
Suite<host_country_reference> suite("HostCountry");

void queries() {
    std::mt19937 rng(0x49d1c0);
    for (unsigned i = 0; i < 36; ++i) {
        for (bool season : {true, false}) {
            auto s = input(season ? 0x1049d1c0 : 0x1049d330, i ? 3 : 0);
            Cpu c(*s);
            const auto dest = i % 7 ? second : first;
            c.set(4, 42);
            if (season) c.set({{5, 0xf00007d6}, {6, first}, {7, dest}, {8, i / 6}});
            else c.set({{5, first}, {6, dest}});
            for (Word j : {1, 2}) {
                const Word row = rows + j * 40;
                c.put32(row, 42);
                c.put16(row + 4, j == 1 ? i % 4 ? 2006 : 0 : 2007);
                c.put8(row + 32, j == 1 ? (i + 2) % 6 - 3 : -3);
                for (Word k = 0; k < 6; ++k) c.put32(row + 8 + 4 * k, rng() % 2 ? rng() : ~0u);
            }
            check_return(suite, *s, season ? owner::bySeason : owner::current, {});
        }
        auto s = input(0x1049e4c0);
        Cpu c(*s);
        c.set({{3, rows}, {4, rows + 40}});
        c.put16(rows + 4, rng());
        c.put16(rows + 44, i % 2 ? rng() : c.u16(rows + 4));
        c.put16(rows + 34, rng());
        c.put16(rows + 74, rng());
        check_return(suite, *s, owner::byDate, {});
    }
    auto s = input(0x1049db40);
    Cpu c(*s);
    c.put32(rows, 0x6970);
    c.put32(rows + 8, 0x7650);
    c.put32(rows + 40, 0x6970);
    check_return(suite, *s, owner::alternate, {});
    s->pc = 0x1049d7c0;
    check_return(suite, *s, owner::order, [](State&, Word target, unsigned) {
        require(target == 0x10768300, "Expected sort");
        return 0;
    });
}

void archive() {
    for (int mode = 0; mode < 6; ++mode) {
        for (Word entry : {0x1049ba30, 0x1049bc00, 0x1049e1f0, 0x1049e3d0}) {
            auto s = input(entry);
            Cpu c(*s);
            c.put32(toc - 0x4730, names + 64);
            c.put32(toc - 0x4734, names + 96);
            c.put32(names + 64, 0x02414300);
            c.put32(names + 96, 0x02424400);
            if (entry == 0x1049bc00) {
                if (!mode) c.set(3, 0);
                c.set(4, mode == 4 ? -1 : mode % 2);
                if (mode < 3) c.put32(manager, 0);
            }
            const auto service = [=](State& state, Word target, unsigned step) -> Word {
                Cpu r(state);
                switch (target) {
                case 0x1077fee0:
                    r.put32(r.sp() + 0x14, r.r(2));
                    r.set(2, 0);
                    require(r.u32(r.r(5) + 1) == 0x41424344, "Interleaved name");
                    return mode == 1 && step == 1;
                case 0x1049e1f0: return mode == 0;
                case 0x10746280: return names;
                case 0x10739de0: return mode ? names : 0;
                case 0x10775130: return mode == 2 ? 0 : rows;
                case 0x10775fe0:
                case 0x10776360: {
                    const bool header = r.r(4) == 2;
                    const Word transferred = r.r(5) - (header ? mode == 1 : mode == 3);
                    if (target == 0x10775fe0) {
                        if (header && transferred) r.put16(r.r(3), mode == 5 ? 0 : 4);
                        if (!header) {
                            for (Word i = 0; i < transferred * r.r(4); ++i) r.put8(r.r(3) + i, i * 11);
                        }
                    }
                    return transferred;
                }
                case 0x107766f0: return mode == 4 ? -1 : 0;
                default: return 0;
                }
            };
            const auto body = entry == 0x1049ba30 ? owner::construct : entry == 0x1049bc00 ? owner::destroy :
                              entry == 0x1049e1f0 ? owner::read : owner::write;
            check_return(suite, *s, body, service);
        }
    }
}

void sampling() {
    for (Int bound : {0, 1, -1, -65535, 65535, 65536, -65536, 300000, -1000000, 0x40000000,
                      0x7fffffff, -2147483647 - 1, 1234567890}) {
        for (Word index : {0, 126, 128}) {
            auto s = input(0x1049cc40);
            Cpu c(*s);
            c.set(3, bound);
            c.put32(cells + 0x7b84, samples + index);
            check_return(suite, *s, owner::draw, [](State&, Word, unsigned) { return 0xa52a0123; });
        }
    }
    for (Int count : {57, 58, 59}) {
        auto s = input(0x1049bc60, count);
        Cpu c(*s);
        c.put32(rows + 57 * 40 + 20, -1);
        if (count != 57) c.put32(cells + 0x7b84, samples + 128);
        check_return(suite, *s, owner::seed, [](State& state, Word target, unsigned) {
            Cpu r(state);
            if (target == 0x107158a0) r.put16(r.r(3), 120 + r.r(4));
            return 0x1000u;
        });
    }
}

void candidates() {
    for (bool renew : {true, false}) {
        for (int count : {0, 1, 2, 3, 8, 51}) {
            auto s = input(renew ? 0x1049dba0 : 0x1049d800, 6);
            Cpu c(*s);
            const Word continent = fixture + 0x1800, stadium = fixture + 0x1900;
            c.put32(cells + 0x7b98, nations);
            c.put32(cells + 0x7b04, count + 6);
            c.put32(cells + 0x7970, 1);
            c.put32(cells + 0x7520, continent);
            c.put32(continent + 8, 0x7a70);
            c.put32(stadium + 4, 40001);
            c.put32(stadium + 12, 40000);
            if (count == 8) c.put32(cells + 0x7b84, samples + 128);
            for (int i = 0; i < count + 6; ++i) {
                const Word p = nations + i * 296;
                c.put32(p + 104, !renew && i < 2 ? (i ? 0x7a18 : 0x7a10) : i);
                c.put32(p + 116, renew && !i ? 0 : i == 2 ? continent + 200 : continent);
                c.put32(p + 124, i == 4 ? 0 : i == 5 ? stadium + 8 : stadium);
                c.put8(p + 284, i != 1);
                c.put8(p + 287, i == 3 || (!renew && i >= 4 && i < 6) ? 7 : 13);
            }
            const Word contest[] = {0, 0x6960, 0x6b00, 0x7ad8, 0x7ad8, 0};
            const Word cups[] = {0, 0x7a30, 0x7a4c, 0x68c0, 0x7a30, 0};
            for (Word i = 0; i < 6; ++i) c.put32(rows + i * 40, renew ? cups[i] : contest[i]);
            c.put32(rows + 3 * 40 + 8, 0x7650);
            check_return(suite, *s, renew ? owner::renew : owner::replace,
                         [](State& state, Word target, unsigned) {
                Cpu r(state);
                if (target == 0x10778300) {
                    for (Word i = 0; i < r.r(5); ++i) r.put8(r.r(3) + i, 0);
                }
                return 0x1234u;
            });
        }
    }
}

void notices() {
    for (int scenario = 0; scenario < 12; ++scenario) {
        auto s = input(0x1049df70);
        Cpu c(*s);
        c.put32(cells + 0x7bbc, nations);
        c.put32(cells + 0x7bc0, 1);
        c.put32(cells + 0x7a40, 2);
        c.put16(cells + 0x7b80 + 2, 2003);
        c.put32(nations + 4, scenario == 1 || scenario == 3 ? first : 0);
        c.put32(rows, scenario == 7 ? 2 : scenario >= 8 ? 1 : 0);
        c.put16(rows + 4, scenario == 8 ? 2007 : scenario == 5 || scenario == 6 ? 2011 : 2006);
        c.put32(rows + 8, scenario == 9 ? 0x7af4 : 10);
        const int choices[] = {-1, -1, 0, 1, -3, -3, 1, -1, -1, 0, 0, 2};
        c.put8(rows + 32, choices[scenario]);
        c.put32(first, rows);
        check_return(suite, *s, owner::announce, [](State&, Word target, unsigned step) -> Word {
            return target == 0x10738e00 && step == 1 ? first : 0;
        });
    }
}

void timeline() {
    for (unsigned mode = 0; mode < 8; ++mode) {
        auto s = input(0x1049d430, mode == 7 ? 0 : 9);
        Cpu c(*s);
        const Word year = mode == 0 ? 2001 : 2005;
        const Word today = mode > 4 ? 0 : mode == 1 ? 152 : 151;
        c.put16(day, today);
        c.put16(day + 2, year);
        if (mode == 3) c.put32(cells + 0x7b84, samples + 128);
        for (Word i = 0; i < 9; ++i) {
            const Word row = rows + 40 * i;
            const int choices[] = {-3, -3, 0, -2, -1, -3, -2, -1, 1};
            const Word years[] = {0, year - 4, year - 1, year + 5, year + 5, year + 5, year + 8, year + 8, year + 8};
            const int position = mode == 4 ? (i + 3) % 9 : i;
            c.put16(row + 4, years[position]);
            c.put16(row + 34, today);
            c.put8(row + 32, choices[position]);
            c.put8(row + 36, 8);
        }
        if (mode == 6) c.put16(rows + 8 * 40 + 4, year + 9);
        // Include hits at either end of a sorted table, with no predecessor
        // or successor. Single-season tables isolate both date searches.
        if (mode == 4 || mode == 5) {
            c.put16(manager + 4, 3);
            for (Word i = 0; i < 3; ++i) c.put16(rows + i * 40 + 4, year + (mode == 4 ? 5 : 8));
        }
        check_return(suite, *s, owner::advance, [=](State& state, Word target, unsigned) -> Word {
            Cpu r(state);
            switch (target) {
            case 0x107156f0:
                r.put32(r.r(3), 151 * 65536 + year + (mode == 2));
                return r.r(3);
            case 0x10775600: {
                Word found = 0;
                for (Word i = 0; i < r.r(5); ++i) {
                    const Word row = r.r(4) + i * 40;
                    if (r.u16(row + 4) == r.u16(r.r(3) + 4) && r.u16(row + 34) == r.u16(r.r(3) + 34))
                        found = row;
                }
                return found;
            }
            case 0x1049e4c0: return r.u16(r.r(3) + 4) - r.u16(r.r(4) + 4);
            case 0x1077b770: return 0x4321;
            default: return 0;
            }
        });
    }
}

void run() {
    notices();
    timeline();
    candidates();
    sampling();
    archive();
    queries();
    require(suite.totals.size() == owner::entries.size(), "Incomplete calendar");
    unsigned returned = 0;
    for (Word entry : owner::entries) {
        const auto& stats = suite.totals.at(entry);
        require(stats.returned && stats.result_control && (stats.call_control || host_country_shape(entry).calls.empty()),
                "Incomplete controls " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << ", sites " << stats.sites.size()
                  << ", calls " << stats.continuations.size() << "\n";
        returned += stats.returned;
    }
    std::cout << returned << " returned cases, result and call controls verified\n";
    check_coverage("HostCountry", suite.totals, host_country_shape, [](Word pc) {
        // The wrapped product divided by 65535 cannot leave [-32768, 32768].
        if (pc >= 0x1049cda8 && pc < 0x1049d114) return false;
        // Bounds passed to the two inlined draws are 1..20 and 3..50
        // respectively. Neither the zero nor the wide arm is reachable.
        if ((pc >= 0x1049d984 && pc < 0x1049d98c) || (pc >= 0x1049d9d4 && pc < 0x1049daa8)) return false;
        if ((pc >= 0x1049dd6c && pc < 0x1049dd74) || (pc >= 0x1049ddbc && pc < 0x1049de90)) return false;
        // The prior countries all occupy different 296-byte records.
        return pc != 0x1049dc88;
    }, [](Word pc) {
        // Rechecking a cap inside its guarded loop, nonpositive bounds,
        // and finding a duplicate among strictly earlier records.
        return pc != 0x1049d888 && pc != 0x1049dacc && pc != 0x1049dcb0 &&
               pc != 0x1049dcbc && pc != 0x1049deb4;
    }, [](Word pc) {
        // Only the impossible pointer match at dc88 could break this scan early.
        return pc != 0x1049dca8;
    });
}
}
int main() try {
    cm::checks::hosts::run();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
