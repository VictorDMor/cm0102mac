#include "compat/setup/competitions.hpp"
#include "support/return_comparison.hpp"
#include <random>

namespace cm::aot {
bool setup_reference(State&, std::uint32_t, bool);
void setup_step(State&, std::uint32_t pc) {
    cm::checks::isolated::step(pc);
}
} // namespace cm::aot
namespace cm::checks::isolated {
Shape setup_shape(Word);
}
namespace cm::checks::setup_checks {
using namespace cm::checks::isolated;
using namespace cm::aot::setup;
using guest::Cpu;
Suite<setup_reference> suite("SETUP.CPP");
constexpr Word rows = fixture + 0x1000, lists = fixture + 0x2000, table = fixture + 0x3000,
               objects = fixture + 0x4000, defs = fixture + 0x5000;
constexpr Word cell(int offset) {
    return fixture + 0x8000 + (offset + 0x8000);
}
auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x10000);
    s->memory.map(stack - 0x2000, 0x2200);
    s->memory.map(toc - 0x8000, 0x8000);
    s->budget = 100000;
    s->pc = entry;
    Cpu c(*s);
    for (Word i = 0; i < 32; ++i)
        c.set(i, 0x80002000 + i * 23);
    c.set({{1, stack}, {2, toc}, {3, rows}});
    c.set_lr(return_sentinel);
    for (int k : {-0x7b44, -0x7b64, -0x7b60, -0x7b5c, -0x7b54, -0x7ba8, -0x7bac, -0x4e18})
        c.put32(toc + k, cell(k));
    c.put32(toc - 0x7b44, rows);
    c.put8(cell(-0x7bac), 1);
    return s;
}
Word alert(Word target) {
    switch (target) {
    case 0x10739890:
    case 0x10768810:
    case 0x1077b720:
    case 0x10727890:
    case 0x10769b60:
        return 0;
    default:
        throw std::runtime_error("Unexpected call " + hex_address(target));
    }
}
constexpr Word initialSeed = 0x53455431;
void indexCases() {
    for (int mode : {0, 1, 2, 3, 4}) {
        auto s = input(0x10354cb0);
        Cpu c(*s);
        c.put32(cell(-0x7b64), 16);
        c.put32(cell(-0x7b54), fixture + 12);
        if (mode == 0 || mode == 3) {
            for (Word i : {0, 1, 32, 33}) {
                const Word row = rows + Calendar::bytes * i, list = lists + i * 16;
                const Word object = objects + i * 8, definition = defs + i * 4;
                c.put32(row + Calendar::competitions, 3);
                c.put32(row + Calendar::list, list);
                c.put32(list + (mode == 0 ? 0 : 8), object);
                c.put32(object + 4, definition);
                c.put32(definition, i % 2);
            }
        }
        check_return(
            suite, *s, buildIndex,
            [=](State& state, Word target, unsigned) -> Word {
                Cpu cpu(state);
                if (target == 0x10775200) {
                    require(cpu.r(3) == 64 && cpu.r(4) == 1, "Index allocation");
                    return mode == 1 || mode == 4 ? 0 : table;
                }
                if (target == 0x10498ef0) {
                    if (mode != 2)
                        require(cpu.u32(table) == objects + 32 * 8 && cpu.u32(table + 4) == objects + 33 * 8,
                                "Replacement order");
                    return 93;
                }
                return alert(target);
            },
            mode == 4 ? 5 : 0);
    }
    std::mt19937 random(initialSeed);
    for (unsigned trial = 0; trial < 5; ++trial) {
        const Word id = random() % 32, position = random() % 4;
        const Word row = rows + (random() % engine::key_nation::count) * Calendar::bytes;
        const Word address = table + (random() % 16) * 4;
        if (trial) {
            auto s = input(0x10354cb0);
            Cpu c(*s);
            c.put32(cell(-0x7b64), 32);
            c.put32(row + Calendar::list, lists);
            c.put32(row + Calendar::competitions, position + 1);
            c.put32(lists + 4 * position, objects);
            c.put32(objects + 4, defs);
            c.put32(defs, id);
            check_return(suite, *s, buildIndex, [=](State& state, Word target, unsigned) -> Word {
                if (target == 0x10775200) return address;
                require(target == 0x10498ef0 && Cpu(state).u32(address + 4 * id) == objects, "Sparse index");
                return id;
            });
        }
        auto s = input(0x10354e60);
        Cpu c(*s);
        c.put32(cell(-0x7b5c), trial ? address : 0);
        c.put32(cell(-0x7b60), random());
        check_return(suite, *s, releaseIndex, [=](State& state, Word target, unsigned) -> Word {
            require(trial && target == 0x10775170 && Cpu(state).r(3) == address, "Index release");
            return 0;
        });
    }
}
constexpr std::array<Rewrite, setup::entries.size()> bodies{
#define CM_SETUP_ENTRY(entry, body) setup::body,
#include "compat/setup/entries.inc"
#undef CM_SETUP_ENTRY
};
enum class Case { regular, full, inactive, empty, noList, noObjects, alternate, noRow, interrupted, mutation };
void groupCase(unsigned n, Case mode, Word seed) {
    const auto entry = setup::entries[n];
    auto s = input(entry);
    Cpu c(*s);
    constexpr Word nation = fixture + 0x800, region = fixture + 0x600;
    constexpr Word firstYear = cell(-0x7b80) + 2, altYear = cell(-0x7a9c) + 2;
    const bool extended = mode != Case::regular && mode != Case::empty;
    c.put32(rows, nation);
    c.put32(rows + 4, region);
    c.put32(rows + 0x28, 0x2a2a2a2a);
    c.put32(rows + Calendar::competitions, 42);
    c.put32(rows + Calendar::list, 0xabababab);
    c.put8(nation + 0x120, (seed & 0xfb) | (extended ? 4 : 0));
    for (int offset : {-0x7b80, -0x7a9c, -0x7bbc, -0x79dc, -0x79e0})
        c.put32(toc + offset, cell(offset));
    c.put32(cell(-0x7bbc), defs);
    c.put16(firstYear, mode == Case::mutation ? seed : 2001);
    c.put16(altYear, mode == Case::mutation ? seed >> 16 : 2002);
    for (const auto& spec : bindings[n].objects) {
        if (!spec.constructor) break;
        c.put32(toc + spec.id, cell(spec.id));
        c.put32(cell(spec.id), Word(spec.id + seed) % 32);
    }
    if (!extended) {
        c.put32(cell(-0x6b00), Word(-1));
        c.put32(cell(-0x6af8), Word(-1));
    }
    if (mode == Case::noRow || mode == Case::interrupted) c.set(3, 0);
    for (unsigned reg = 4; reg < 32; ++reg)
        c.set(reg, seed + reg * 0x11111111u);
    const Reply services = [=](State& v, Word target, unsigned call) -> Word {
        Cpu cpu(v);
        const auto a = cpu.r(3), b = cpu.r(4);
        switch (target) {
        case 0x10775200:
            require(a * b <= 17 * 4 && a * b == cpu.u32(rows + Calendar::competitions) * 4, "List span");
            return mode == Case::noList ? 0 : lists;
        case 0x10773520:
            if (mode == Case::noObjects || mode == Case::empty || (mode == Case::alternate && call % 3 == 0))
                return 0;
            return objects + call * 16;
        case 0x101926b0:
            require(a == region, "Active region");
            return mode == Case::inactive ? 0x100 : 0x1ff;
        case 0x10717a10:
            require(b == cell(-0x7a9c) && cpu.r(5) == 4, "Brazil weeks");
            cpu.put16(a + 2, 2003);
            return a;
        case 0x107156f0:
            require(cpu.r(6) == 2001 && cpu.r(7) == Word(-1), "Changeover epoch");
            cpu.put16(a, seed % 365);
            return a;
        case 0x1077b720:
            if (mode == Case::noList) {
                // Five original diagnostics name another region or country.
                switch (Row(n)) {
                case Row::oceania:
                    require(cpu.r(9) == cell(-0x4e18) + 0x209b, "Asian diagnostic");
                    break;
                case Row::brazil:
                    require(cpu.r(9) == cell(-0x4e18) + 0x216f, "Norwegian diagnostic");
                    break;
                case Row::greece:
                    require(cpu.r(9) == cell(-0x4e18) + 0x22a2, "German diagnostic");
                    break;
                case Row::turkey:
                case Row::wales:
                    require(cpu.r(9) == cell(-0x4e18) + 0x24a6, "Spanish diagnostic");
                    break;
                default:
                    break;
                }
            }
            return alert(target);
        case 0x10739890:
        case 0x10768810:
        case 0x10727890:
        case 0x10769b60:
            return alert(target);
        default:
            require(a >= objects && a < defs && cpu.r(5) >= defs && cpu.r(5) < defs + 0x1000,
                    "Constructor parameters");
            cpu.put32(a + 4, cpu.r(5));
            cpu.put16(a + 8, b);
            // Constructors may update the base year or move the definition bank.
            if (mode == Case::mutation) {
                cpu.put16(firstYear, seed + call);
                cpu.put32(cell(-0x7bbc), defs + (call % 3) * 8);
                for (unsigned r = 4; r <= 10; ++r)
                    cpu.set(r, seed + 17 * r + call);
            }
            return a + 4;
        }
    };
    check_return(suite, *s, bodies[n], services, mode == Case::interrupted ? 4 : 0);
}
void groups() {
    std::mt19937 random(initialSeed);
    for (unsigned n = 0; n < engine::key_nation::count; ++n) {
        auto run = [n](Case mode, Word seed) {
            try {
                groupCase(n, mode, seed);
            } catch (const std::exception& e) {
                throw std::runtime_error(hex_address(setup::entries[n]) + " case " +
                                         std::to_string(unsigned(mode)) + " seed " + hex_address(seed) + " " +
                                         e.what());
            }
        };
        for (auto mode : {Case::regular, Case::full, Case::inactive, Case::empty, Case::noList, Case::noObjects,
                          Case::alternate, Case::noRow, Case::interrupted})
            run(mode, initialSeed);
        for (unsigned trial = 0; trial < 4; ++trial)
            run(Case::mutation, random());
    }
}

void report() {
    unsigned returns = 0, stops = 0;
    for (const auto& [entry, stats] : suite.totals) {
        require(stats.returned && stats.result_control && stats.call_control, hex_address(entry) + " controls");
        returns += stats.returned;
        stops += stats.interrupted;
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << '\n';
    }
    require(check_coverage("SETUP.CPP competitions", suite.totals, setup_shape) ==
                CoverageTotals{36, 6345, 6345, 267, 534, 759},
            "Competition coverage");
    require(returns == 421 && stops == 35, "Case count");
    std::cout << returns << " matching returns, " << stops << " interrupted calls\n";
}
} // namespace cm::checks::setup_checks
int main() try {
    using namespace cm::checks::setup_checks;
    indexCases();
    groups();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
