#include "fixture.hpp"
#include "compat/officials_manager/pools.hpp"

namespace cm::checks::officials_manager {
namespace {
constexpr Word original = fixture + 0x9000, compact = fixture + 0xa000, countries = fixture + 0xb000,
               leagues = fixture + 0xc000, league_count = leagues - 4, rows = leagues + 0x400,
               mask = fixture + 0xd000, growth = mask + 128;
struct Setup {
    Word fail = 0;
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        switch (target) {
        case 0x102d36c0:
            require(c.r(3) == object, "Initialize officials");
            return 0;
        case sort_rows:
            if (c.r(5) == 44) {
                require(c.r(3) == original && c.r(4) == c.u32(count) && c.r(6) == 0x108b8dac, "Official order");
            } else {
                require(c.r(5) == 16 && c.r(6) == 0x108b8da4, "Competition order");
                if (c.r(4) == 2) {
                    auto a = s.memory.copy_out(c.r(3), 16);
                    s.memory.copy_in(c.r(3), s.memory.copy_out(c.r(3) + 16, 16));
                    s.memory.copy_in(c.r(3) + 16, a);
                }
            }
            return 19;
        case zeroed:
            switch (c.lr()) {
            case 0x102d1668:
                require(c.r(3) == c.u32(count) && c.r(4) == 1, "Selection flags");
                return mask;
            case 0x102d1728:
                require(c.r(4) == 44, "Compaction size");
                return compact;
            case 0x102d1da8:
                require(c.r(3) == c.u32(count) && c.r(4) == 1, "Duty allocation");
                return fail == 2 ? 0 : duties;
            default: throw std::runtime_error("Unexpected zeroed allocation");
            }
        case dispose:
            require(c.r(3) == original || c.r(3) == mask, "Release roster");
            return 91;
        case allocation:
            require(c.r(3) == c.u32(nations) * 260, "Pool storage");
            return fail == 1 ? 0 : groups;
        case active_league:
            return c.r(3) == 1 ? 0x100 : 0x101;
        case friendly:
            require(c.r(3) == leagues && c.r(4) == rows + c.r(15) * 108, "Friendly filter");
            return c.r(15) == 2;
        case 0x102d1e30: {
            const Word total = c.u32(count);
            require(c.r(3) == object && c.r(4) <= 64 && total + c.r(4) <= 88, "Unexpected extra officials");
            for (Word i = 0; i < c.r(4); ++i) c.put32(compact + (i + total) * 44 + 12, c.r(5));
            c.put32(count, total + c.r(4));
            c.put32(growth, c.u32(growth) + 1);
            return 0;
        }
        case fatal:
            require(c.r(3) == ~Word{} && !c.u8(running), "Fatal error");
            if (fail == 1) c.put32(object + 12, groups);
            return 0;
        default:
            return (fail == 1 ? Alert{511, 0x68, 0x40} : Alert{733, 0x48, 0x38})(s, target, n);
        }
    }
};

auto initial(Word total, Word national, Word active) {
    auto s = input(0x102d1600);
    guest::Cpu c(*s);
    c.put32(count, total);
    c.put32(count + 4, original);
    c.put32(nations, national);
    c.put32(nations + 4, countries);
    c.put32(toc - 0x7b60, league_count);
    c.put32(league_count, active);
    c.put32(toc - 0x7b54, league_count - 4);
    c.put32(league_count - 4, leagues);
    c.put32(maximum + 4, rows);
    for (Word i = 0; i < national; ++i) c.put32(countries + 296 * i + 104, i);
    for (Word i = 0; i < active; ++i) {
        const auto record = leagues + 96 * i;
        c.put32(table + 4 * i, i ? record : 0);
        c.put16(record + 62, i == 4 ? 17 : 10);
        c.put32(rows + 108 * i + 8, i == 3 ? 0 : countries);
    }
    for (Word i = 0; i < total; ++i) {
        const auto at = original + i * 44;
        for (Word f = 0; f < 44; f += 4) c.put32(at + f, 0xff80a005 + i);
        c.put32(at + 12, countries);
    }
    return s;
}

void limits() {
    const auto run = owner::group_by_nation;
    check_variants(*initial(0, 0, 0), run, Setup{});
    auto s = initial(74, 2, 0);
    guest::Cpu c(*s);
    c.put8(countries + 296 + 288, 0x80);
    for (Word i = 8; i < 74; ++i) c.put32(original + 44 * i + 12, countries + 296);
    const auto result = check_variants(*s, run, Setup{});
    guest::Cpu out(*result);
    require(out.u32(count) == 67 && out.u32(groups + 4) == 6 && out.u32(groups + 264) == 61, "National limits");
    require(out.u8(mask + 8) == 0 && out.u8(mask + 9) == 1 && out.u8(mask + 70) == 0, "Nation transition");
    require(out.u32(compact + 32) == 0xff000000 && out.u8(compact + 43) == 0, "Compacted padding");
    require(out.u32(compact + 6 * 44) == 6 && out.u32(groups + 268) == 6, "Renumbering");

    auto small = initial(2, 3, 0);
    guest::Cpu(*small).put16(countries + 296 + 172, 4);
    guest::Cpu(*small).put16(countries + 592 + 172, 7);
    check_variants(*small, run, Setup{});
    auto missing = initial(1, 0, 0);
    guest::Cpu(*missing).put32(original + 12, 0);
    check_variants(*missing, run, Setup{});
}

void competitions_and_faults() {
    const auto run = owner::group_by_nation;
    auto s = initial(3, 1, 6);
    const auto result = check_variants(*s, run, Setup{});
    guest::Cpu out(*result);
    require(out.u32(count) == 36 && out.u16(groups + 16) == 2 && out.u32(growth) == 1, "Competition quota");
    require(out.u32(groups + 32) == 5 && out.u32(groups + 48) == 4 && out.u32(groups + 24) == 18 &&
                out.u32(groups + 36) == 18, "Sorted group shares");

    auto full = initial(21, 1, 5);
    guest::Cpu(*full).put8(countries + 288, 1);
    check_variants(*full, run, Setup{});
    check_variants(*s, run, Setup{1});
    check_variants(*s, run, Setup{2});
    suite.compare(*s, run, {.reply = Setup{}, .on_write = replace(mask, count, 1)});
    suite.compare(*s, run, {.reply = Setup{}, .on_write = replace(compact, original + 4, 0xabcdddff)});

    // The second division must fetch the count again after writing
    // the first quota. A zero there traps with the partial row intact.
    suite.compare(*s, run, {.reply = Setup{}, .zero_divisor = true,
                             .on_write = [](State& state, Effects& effects, Word at, unsigned) {
                                 guest::Cpu cpu(state);
                                 if (at == groups + 24 && cpu.u16(groups + 16) == 2 && !effects.mutated) {
                                     effects.mutated = true;
                                     cpu.put16(groups + 16, 0);
                                 }
                             }});
    guest::Cpu(*s).put32(count + 4, invalid);
    suite.compare(*s, run, {.reply = [](State&, Word, unsigned) -> Word { return mask; }, .fault = true});
}
} // namespace

void check_pools() {
    limits();
    competitions_and_faults();
}
} // namespace cm::checks::officials_manager
