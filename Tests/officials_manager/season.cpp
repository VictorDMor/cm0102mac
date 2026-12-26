#include "fixture.hpp"
#include "compat/officials_manager/season.hpp"

namespace cm::checks::officials_manager {
namespace {
constexpr Word name_count = fixture + 0xa001;
struct Season {
    int age = 40;
    int roll = 0;
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        switch (target) {
        case active_league: return 1;
        case age_query: return Word(age) | 0x700;
        case new_name:
            require(c.r(3) == nation, "Replacement nationality");
            c.put8(name_count, c.u8(name_count) + 1);
            return 0x70000000 + n;
        case random_word: return roll;
        case 0x102d23b0: return 0;
        default: throw std::runtime_error("Unexpected season dependency");
        }
    }
};

auto initial(int size = 1) {
    auto s = input(0x102d46c0, object, competition);
    guest::Cpu c(*s);
    c.put16(today + 2, 2002);
    c.put32(groups + 4, size);
    c.put32(groups + 8, 0);
    for (Word i = 0; i < 20 * 24; ++i) c.put8(records + i, 0xa7);
    return s;
}

void prerequisites() {
    const auto run = owner::advance_season;
    check_variants(*input(0x102d46c0, object, 0), run);
    auto s = initial();
    guest::Cpu c(*s);
    c.put32(table + 12, 0);
    check_variants(*s, run);
    c.put32(table + 12, league);
    for (int kind : {2, 4}) {
        c.put8(league + 66, kind);
        check_variants(*s, run);
    }
    c.put8(league + 66, 1);
    check_variants(*s, run, [](State&, Word, unsigned) { return 0; });
    c.put32(competition + 8, 0);
    for (int n : {0, 3, -3, 65536, -65536}) {
        c.put32(nations, n);
        c.put32(object + 12, n == -65536 ? groups + 65537 * 260 : groups);
        for (Word end : {0u, 128u}) {
            seed(c, 0, 0, end);
            c.put32(draw_table, 0);
            check_variants(*s, run, Season{});
        }
    }
}

void turnover() {
    const auto run = owner::advance_season;
    for (int age : {-1, 40, 41, 45, 46, 127}) {
        for (int pattern : {0, 1, 2}) {
            for (Word end : {0u, 2u, 128u}) {
                auto s = initial();
                guest::Cpu c(*s);
                const int roll = pattern == 2 ? 3 : pattern;
                seed(c, roll, 0, end);
                for (Word i = 0; i < 8; ++i) c.put16(draw_table + 2 * i, 0);
                const auto result = check_variants(*s, run, Season{age, roll});
                guest::Cpu out(*result);
                const bool changed = age > 45 || (age > 40 && roll % 3 == 0);
                require(out.u8(name_count) == (changed ? 2 : 0), "Retirement decision");
                if (changed) {
                    require(out.u16(official + 30) == 2002 - 27 + roll && out.u16(official + 28) == roll,
                            "Replacement birth date");
                    require(out.u8(official + 37) == (roll ? roll + 5 : 0), "Replacement rating");
                }
            }
        }
    }
    auto s = initial();
    guest::Cpu c(*s);
    seed(c, 0x80000000);
    check_variants(*s, run, Season{46});
    c.put16(draw_table + 2, 0);
    c.put32(salt, -100);
    check_variants(*s, run, Season{46});
}

void reset() {
    const auto run = owner::advance_season;
    for (int size : {-1, 0, 1, 2, 7, 8, 9, 16, 17, 23}) {
        auto s = initial(size);
        const auto result = check_variants(*s, run, Season{});
        guest::Cpu out(*result);
        for (int i = 0; i < 24; ++i) {
            const Word at = records + i * 20;
            require(out.u8(at + 16) == 0xa7 && out.u8(at + 14) == 0xa7 &&
                        out.u8(at + 15) == (i < size ? 0 : 0xa7), "Season reset bounds");
        }
    }
    // Force an unmapped base at every individual store in both batches.
    // Compare the completed prefix and the registers at the failed write.
    constexpr Word offsets[]{15, 8, 10, 12, 4};
    const auto batch = initial(17);
    guest::Cpu(*batch).put32(object, invalid);
    suite.compare(*batch, run, {.reply = Season{}, .fault = true});
    guest::Cpu(*batch).put32(object, records);
    for (Word i = 0; i < 16; ++i)
        for (Word field : offsets)
            suite.compare(*batch, run, {.reply = Season{}, .fault = true,
                .on_write = replace(records + 20 * i + field, object, invalid)});

    auto s = initial(17);
    guest::Cpu c(*s);
    c.put16(groups + 16, 3);
    c.put32(groups + 32, 6);
    c.put32(groups + 48, 3);
    c.put32(groups + 36, 1);
    c.put32(groups + 40, 9);
    c.put32(groups + 64, 3);
    c.put32(groups + 56, 0);
    check_variants(*s, run, Season{});
    suite.compare(*s, run, {.reply = Season{}, .on_write = replace(records + 35, object, output)});
    suite.compare(*s, run, {.reply = Season{}, .on_write = replace(records + 35, defaults, 0x40400000)});
    suite.compare(*s, run, {.reply = Season{}, .change = replace(groups + 48, object + 12, groups + 260)});
    c.put32(object, invalid);
    c.put32(groups + 40, 1);
    suite.compare(*s, run, {.reply = Season{}, .fault = true});
}
} // namespace
void check_season() {
    prerequisites();
    turnover();
    reset();
}
} // namespace cm::checks::officials_manager
