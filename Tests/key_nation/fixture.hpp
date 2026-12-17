#pragma once
#include "support/isolated_oracle.hpp"
#include "compat/key_nation/call.hpp"
namespace cm::aot {
bool key_nation_reference(State&, std::uint32_t, bool);
}
namespace cm::checks::nations {
using namespace cm::checks::isolated;
namespace owner = cm::aot::key_nation;
inline Suite<key_nation_reference> suite("Key nation");
inline constexpr Word club = fixture + 0x100, nation = fixture + 0x301, continent = fixture + 0x601,
                      table = fixture + 0x810, cells = fixture + 0x1550, today = fixture + 0x1811,
                      pool = fixture + 0x1921, running = fixture + 0x1c04, message = fixture + 0x1c51,
                      competition = fixture + 0x1e10;
inline constexpr Word invalid = fixture + 0x100000;
inline constexpr Word split = 0x10739890, language = 0x10768810, format = 0x1077b720, dialog = 0x10769b60;

inline auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->pc = entry;
    s->budget = 2000000;
    s->registers.fill(0xa5);
    s->unique.fill(0xb7);
    s->memory.map(fixture, 0x6000);
    s->memory.map(toc - 0x8000, 0x9000);
    s->memory.map(stack - 0x5000, 0x6000);
    guest::Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) {
        c.set(i, 0x868b6f00u + i * 37);
        s->wr<1>(1280 + i, 0);
    }
    c.set({{1, stack}, {2, toc}, {3, club}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x5424, pool);
    c.put32(toc - 0x7b80, today);
    c.put32(toc - 0x7b44, table);
    c.put32(club + 0x2c, nation);
    c.put32(nation + 0x74, continent);
    c.put8(nation + 0x120, 1);
    c.put16(today, 96);
    c.put16(today + 2, 2001);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 1);
    return s;
}
inline Word alert(State& s, Word entry, Word line, Word name = 0x40, Word extension = 0x38) {
    guest::Cpu c(s);
    switch (entry) {
    case split:
        require(c.r(3) == pool && !c.r(4) && !c.r(5) && c.r(6) == c.sp() + name && c.r(7) == c.sp() + extension,
                "Source split");
        c.put8(c.r(6), 0x51);
        c.put8(c.r(7), 0x17);
        return 0;
    case language:
        return 0x915633;
    case format:
        require(c.r(3) == message && c.r(4) == pool + 0xf && c.r(5) == 0x915633 && c.r(6) == c.sp() + name &&
                    c.r(7) == c.sp() + extension && c.r(8) == line,
                "Alert text");
        c.put32(message, 0xf0223300 | line);
        return line;
    case dialog:
        require(c.r(3) == pool + 0x1c && c.r(4) == message && !c.r(5), "Alert title");
        return 0x55555555;
    default:
        throw std::runtime_error("Unexpected alert service");
    }
}
inline constexpr Word row(unsigned n) {
    return table + n * 0x4c;
}
inline Change replace_at(Word trigger, Word destination, Word value) {
    return [=](State& s, Effects& e, Word at, unsigned) {
        if (at != trigger || e.mutated) return;
        e.mutated = true;
        guest::Cpu(s).put32(destination, value);
    };
}
void scan_limits(const State&, Rewrite, const Reply&, Word loop, unsigned cursor, unsigned index);
void check_lookups();
void check_dates();
void check_indices();
void check_defaults();
void check_seasons();
void check_lifetime();
void check_initials();
void check_order();
void check_options();
void check_bootstrap();
void check_setup();
} // namespace cm::checks::nations
