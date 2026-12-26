#pragma once
#include "support/isolated_calls.hpp"
#include "compat/officials_manager/call.hpp"

namespace cm::aot {
bool officials_manager_reference(State&, std::uint32_t, bool);
}

namespace cm::checks::officials_manager {
using namespace cm::checks::isolated;
namespace owner = cm::aot::officials_manager;
inline Suite<officials_manager_reference> suite("Officials manager");
inline constexpr Word object = fixture + 0x101, official = fixture + 0x221, other = fixture + 0x331,
                      nation = fixture + 0x445, match = fixture + 0x751, today = fixture + 0x940,
                      message = fixture + 0xe00, pool = fixture + 0x1200, running = fixture + 0x1800,
                      constants = fixture + 0x1900, defaults = fixture + 0x1a00, maximum = fixture + 0x1b00,
                      count = fixture + 0x1c00, competitions = fixture + 0x1d00, duties = fixture + 0x2200,
                      records = fixture + 0x2800, groups = fixture + 0x3800, invalid = fixture + 0x200000,
                      league = fixture + 0x5400, table = fixture + 0x5500, competition = fixture + 0x5600,
                      nations = fixture + 0x5700, output = fixture + 0x5800,
                      archive = fixture + 0x6800, allocation = 0x10775130;
inline constexpr Word split = 0x10739890, language = 0x10768810, format = 0x1077b720, dialog = 0x10769b60,
                      dispose = 0x10775170, release = 0x107735a0, random_word = 0x1077b770;

inline constexpr Word salt = fixture + 0x1b10, cursor = salt + 4, pool_end = salt + 8,
                      draw_table = fixture + 0x1e80;
inline void seed(guest::Cpu& c, Word bias = 0, Word from = 0, Word end = 128) {
    c.put32(toc - 0x7b90, salt);
    c.put32(toc - 0x7b8c, draw_table);
    c.put32(toc - 0x7b88, pool_end);
    c.put32(toc - 0x7b84, cursor);
    c.put32(salt, bias);
    c.put32(cursor, draw_table + from);
    c.put32(pool_end, draw_table + end);
    for (Word i = 0; i <= 128; ++i) c.put16(draw_table + 2 * i, bias == 0x80000000u ? 0 : 0xfff9 - 13 * i);
}

inline auto input(Word entry, Word a = object, Word b = official) {
    auto s = std::make_unique<State>();
    s->pc = entry;
    s->budget = 1000000;
    s->registers.fill(0xa5);
    s->unique.fill(0xb7);
    s->memory.map(fixture, 0x10000);
    s->memory.map(toc - 0x8000, 0x9000);
    s->memory.map(stack - 0x3000, 0x4000);
    guest::Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) {
        c.set(i, 0x868b6f00u + i * 37);
        s->wr<1>(1280 + i, 0);
    }
    c.set({{1, stack}, {2, toc}, {3, a}, {4, b}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x50cc, pool);
    c.put32(toc - 0x50d0, defaults);
    c.put32(toc - 0x50e0, constants);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x7b80, today);
    c.put32(toc - 0x7528, count);
    c.put32(toc - 0x7ab4, count + 4);
    c.put32(toc - 0x7b64, maximum);
    c.put32(toc - 0x7bbc, maximum + 4);
    c.put32(count, 4);
    c.put32(count + 4, official);
    c.put32(maximum, 3);
    c.put32(maximum + 4, competitions);
    c.put32(constants, 0x40efffe0);
    c.put64(constants + 8, 0x4330000080000000ull);
    c.put_f64(constants + 16, 0.75);
    c.put_f64(constants + 24, 0.25);
    c.put_f32(defaults + 4, 6.0f);
    c.put8(running, 1);
    c.put32(object, records);
    c.put32(object + 4, 4);
    c.put32(object + 8, duties);
    c.put32(object + 12, groups);
    c.put32(official, 2);
    c.put32(official + 12, nation);
    c.put32(other, 1);
    c.put32(other + 12, nation + 0x100);
    c.put32(match, 2);
    c.put32(match + 4, 0xfe8008cc);
    c.put32(duties, 0x04030201);
    c.put32(toc - 0x7b5c, table - 4);
    c.put32(table - 4, table);
    c.put32(competition, 3);
    c.put32(competition + 8, nation);
    c.put32(table + 12, league);
    c.put32(toc - 0x7b04, nations);
    c.put32(nations, 4);
    c.put32(toc - 0x7b98, nations + 4);
    c.put32(nations + 4, nation);
    c.put32(toc - 0x50dc, 0x108b8d9c);
    c.put32(toc - 0x50d8, 0x108b8da4);
    c.put32(toc - 0x50d4, 0x108b8dac);
    seed(c);
    return s;
}

struct Alert {
    Word line, name, extension;
    Word operator()(State& state, Word target, unsigned) const {
        guest::Cpu c(state);
        switch (target) {
        case split:
            require(c.r(3) == pool + 0x3f && !c.r(4) && !c.r(5) && c.r(6) == c.sp() + name &&
                        c.r(7) == c.sp() + extension, "Alert buffers");
            c.put8(c.r(6), 0x64);
            c.put8(c.r(7), 0x5d);
            return 0;
        case language:
            return 0x104af;
        case format:
            require(c.r(3) == message && c.r(4) == pool + 0x55 && c.r(5) == 0x104af && c.r(6) == c.sp() + name &&
                        c.r(7) == c.sp() + extension && c.r(8) == line, "Alert format");
            c.put32(message, line);
            return line;
        case dialog:
            require(c.r(3) == pool + 0x62 && c.r(4) == message && !c.r(5), "Alert title");
            return 0x1234567;
        default:
            throw std::runtime_error("Unexpected alert dependency " + hex_address(target));
        }
    }
};

inline auto replace(Word when, Word field, Word value) {
    return [=](State& state, Effects& effects, Word at, unsigned) {
        if (when != at || effects.mutated) return;
        effects.mutated = true;
        guest::Cpu(state).put32(field, value);
    };
}
inline constexpr Word open_member = 0x107475b0, close_member = 0x10747900, read_member = 0x10747a80,
                      write_member = 0x10747cc0, absolute = 0x10775550, zeroed = 0x10775200, fatal = 0x1076f7d0;
inline constexpr Word sort_rows = 0x10768300, resize = 0x107751b0, first_name = 0x100c42b0, surname = 0x100c4ba0;
inline constexpr Word calendar_date = 0x107156f0;
constexpr Word friendly = 0x10494d20, occupied = 0x102d36b0;
constexpr Word active_league = 0x104646d0, age_query = 0x102d5a50, new_name = 0x100c4400;

// The call signatures use at most three integer arguments. Vary the
// incoming scratch, saved registers and prior frame bytes independently
// of the record mutations. Repeat cases without memory observers too.
inline auto check_variants(const State& input, Rewrite rewrite, const Reply& reply = {}, bool interrupt = true) {
    auto result = isolated::check_calls(suite, input, rewrite, reply, interrupt);
    for (Word seed : {0x43e36f7du, 0x1a2c9f81u, 0xa5bf0823u, 0x8630914fu}) {
        const auto next = [&] { return seed = 1664525u * seed + 1013904223u; };
        auto state = clone(input);
        guest::Cpu c(*state);
        c.set(0, next());
        for (unsigned r = 6; r < 32; ++r) c.set(r, next());
        for (unsigned r = 0; r < 32; ++r) c.set_f(r, std::int32_t(next()) / 65536.0);
        for (unsigned field = 0; field < 8; ++field) c.set_cr(field, next() >> 28);
        state->wr<1>(guest::reg::xer_so, next() >> 31);
        state->wr<1>(guest::reg::xer_ca, next() >> 31);
        state->wr<4>(guest::reg::ctr, next());
        for (Word i = 4; i <= 0x360; i += 4) c.put32(c.sp() - i, next());
        suite.compare(*state, rewrite, {.reply = reply, .mutation = true, .repeat_unobserved = true});
    }
    return result;
}

void check_pools();
void check_season();
void check_appointments();
void check_profiles();
void check_expand();
void check_archive();
void check_persistence();
void check_construct();
void check_groups();
void check_draw();
void check_duties();
void check_grades();
void check_sort();
void check_lifetime();
} // namespace cm::checks::officials_manager
