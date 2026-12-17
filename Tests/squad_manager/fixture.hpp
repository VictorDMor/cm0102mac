#pragma once
#include "support/isolated_oracle.hpp"
#include "compat/squad_manager/call.hpp"
namespace cm::aot {
bool squad_manager_reference(State&, std::uint32_t, bool);
}
namespace cm::checks::squads {
using namespace cm::checks::isolated;
namespace owner = cm::aot::squad_manager;
inline Suite<squad_manager_reference> suite("Squad manager");
inline constexpr Word controller = fixture + 0x80, cells = fixture + 0x140, pool = fixture + 0x410,
                      message = fixture + 0x550, running = fixture + 0x670;
inline constexpr Word league = fixture + 0x900, club = fixture + 0x1111, person = fixture + 0x1501,
                      player = fixture + 0x1607;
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
    c.set({{1, stack}, {2, toc}, {3, controller}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x46fc, pool);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 1);
    return s;
}
inline Word alert(State& s, Word entry, Word line, Word name = 0x40, Word extension = 0x38) {
    guest::Cpu c(s);
    switch (entry) {
    case split:
        require(c.r(3) == pool + 0x49 && !c.r(4) && !c.r(5) && c.r(6) == c.sp() + name && c.r(7) == c.sp() + extension,
                "Source split");
        c.put8(c.r(6), 0x51);
        c.put8(c.r(7), 0x17);
        return 0;
    case language:
        return 0x915633;
    case format:
        require(c.r(3) == message && c.r(4) == pool + 0x5b && c.r(5) == 0x915633 && c.r(6) == c.sp() + name &&
                    c.r(7) == c.sp() + extension && c.r(8) == line,
                "Alert text");
        c.put32(message, 0xf0223300 | line);
        return line;
    case dialog:
        require(c.r(3) == pool + 0x68 && c.r(4) == message && !c.r(5), "Alert title");
        return 0x55555555;
    default:
        throw std::runtime_error("Unexpected alert service");
    }
}
void check_storage();
void check_numbers();
void check_individual();
void check_team();
void check_season();
void check_enrollment();
void check_notifications();
void check_captions();
} // namespace cm::checks::squads
