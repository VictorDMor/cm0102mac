#include "fixture.hpp"
#include "compat/officials_manager/profile.hpp"

namespace cm::checks::officials_manager {
namespace {
constexpr Word first = fixture + 0x8800, second = first + 0x100;

struct Profile {
    int sample = 0;
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        if (target == random_word) return Word(sample);
        if (target == 0x102d23b0) {
            require(c.r(3) == 10 || c.r(3) == Word(-10), "Profile correction");
            return 0;
        }
        require(target == calendar_date && c.r(3) == c.sp() + 0x40 && c.r(4) == 1 && c.r(5) == 1 &&
                    c.r(6) == 1910 && c.r(7) == ~Word{}, "Profile cutoff");
        c.put32(c.r(3), 1910);
        c.put32(c.r(3) + 4, 0x70000003);
        return c.r(3);
    }
};

auto profile(int reputation = 100, int trait = 0) {
    auto s = input(0x102d36c0);
    guest::Cpu c(*s);
    c.put32(count, 1);
    c.put32(official + 4, first);
    c.put32(official + 8, second);
    c.put16(official + 22, reputation);
    c.put16(official + 24, reputation);
    c.put16(official + 26, reputation);
    c.put32(official + 28, 1977);
    c.put16(nation + 172, 46);
    for (Word i = 36; i <= 42; ++i) c.put8(official + i, trait);
    return s;
}

void countries(Rewrite run) {
    auto s = profile(0);
    guest::Cpu c(*s);
    c.put32(official + 12, 0);
    for (int index : {0, -1}) {
        c.put32(first + 36, index);
        check_variants(*s, run, Profile{});
    }
    c.put32(second + 36, -1);
    for (int n : {0, 3, -3, 65536, -65536}) {
        c.put32(nations, n);
        c.put32(nations + 4, n == -65536 ? nation + 65537 * 296 : nation);
        for (bool rollover : {false, true}) {
            seed(c, 0, 0, rollover ? 0 : 128);
            c.put32(draw_table, 0);
            if (rollover) check_variants(*s, run, Profile{});
            else suite.compare(*s, run, {.reply = Profile{}});
        }
    }
    c.put32(nations, 0);
    c.put32(nations + 4, 0);
    for (Word end : {0u, 128u}) {
        seed(c, 0, 0, end);
        check_variants(*s, run, Profile{});
    }
}
} // namespace

void check_profiles() {
    // This guard belongs to the adapter. All distribution widths in
    // the game are fixed and have a validated signed division recipe.
    bool rejected = false;
    try {
        (void)owner::profiles::Division::for_range(0);
    } catch (const std::logic_error& e) {
        rejected = std::string_view(e.what()) == "Unknown officials distribution";
    }
    require(rejected, "Missing guard on an unsupported distribution");
    const auto run = owner::initialize_officials;
    auto empty = profile();
    guest::Cpu(*empty).put32(count, 0);
    check_variants(*empty, run);
    countries(run);

    for (int reputation : {-1, 0, 80, 81, 100, 101, 120, 121, 200, 201}) {
        for (Word end : {0u, 128u}) {
            auto input = profile(reputation);
            guest::Cpu cpu(*input);
            seed(cpu, 0, 0, end);
            check_variants(*input, run, Profile{1});
        }
    }
    // Exercise the signed conversion of a nation's contribution, both
    // directions of the reputation comparison and all cutoff relations.
    for (int v : {-128, 1, 20, 21, 127}) {
        auto input = profile(80, v);
        guest::Cpu cpu(*input);
        cpu.put16(official + 24, 0);
        cpu.put16(nation + 172, v == 1 ? 25 : 0);
        seed(cpu, v == 127 ? ~Word{} - 0x10000 : 0);
        check_variants(*input, run, Profile{});
    }
    auto s = profile(100, 20);
    guest::Cpu c(*s);
    for (int year : {1909, 1910, 1911}) {
        for (int day : {-32768, -1, 0, 1, 32767}) {
            c.put16(official + 28, day);
            c.put16(official + 30, year);
            seed(c, 0, 0, day == -1 ? 0 : 128);
            check_variants(*s, run, Profile{});
        }
    }
    c.put8(official + 42, 0);
    for (Word sample : {0u, 1u}) {
        for (Word end : {0u, 2u, 128u}) {
            seed(c, 0, 0, end);
            c.put32(draw_table, sample);
            check_variants(*s, run, Profile{int(sample)});
        }
    }
    seed(c, 0);
    suite.compare(*s, run, {.reply = Profile{}, .change = replace(draw_table + 2, cursor, draw_table + 42)});
    suite.compare(*s, run, {.reply = Profile{}, .change = replace(official + 36, official + 37, 0)});
    c.put32(toc - 0x7b90, invalid);
    suite.compare(*s, run, {.reply = Profile{}, .fault = true});
}
} // namespace cm::checks::officials_manager
