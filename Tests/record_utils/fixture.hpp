#pragma once
#include "support/isolated_calls.hpp"
#include "compat/record_utils/call.hpp"

namespace cm::aot {
bool record_utils_reference(State&, std::uint32_t, bool);
}
namespace cm::checks::record_utils {
using namespace cm::checks::isolated;
namespace owner = cm::aot::record_utils;
inline Suite<record_utils_reference> suite("Record utilities");
inline constexpr Word record = fixture + 0x101, previous = fixture + 0x221, source = fixture + 0x451,
                      club = fixture + 0x640, message = fixture + 0x844, pool = fixture + 0x1200,
                      running = fixture + 0x1800, notice = fixture + 0x2001, cursor = fixture + 0x3003,
                      invalid = fixture + 0x100000;
inline constexpr Word split = 0x10739890, language = 0x10768810, format = 0x1077b720, dialog = 0x10769b60;

inline auto input(Word entry, Word a = record, Word b = previous, Word d = cursor) {
    auto s = std::make_unique<State>();
    s->pc = entry;
    s->budget = 10000;
    s->registers.fill(0xa5);
    s->unique.fill(0xb7);
    s->memory.map(fixture, 0x5000);
    s->memory.map(toc - 0x8000, 0x9000);
    s->memory.map(stack - 0x3000, 0x4000);
    guest::Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) {
        c.set(i, 0x868b6f00u + i * 37);
        s->wr<1>(1280 + i, 0);
    }
    c.set({{1, stack}, {2, toc}, {3, a}, {4, b}, {5, d}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x5030, pool);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 1);
    return s;
}
struct Alert {
    Word line, name = 0x40, extension = 0x38;
    Word operator()(State& s, Word entry, unsigned) const {
        guest::Cpu c(s);
        switch (entry) {
        case split:
            require(c.r(3) == pool && !c.r(4) && !c.r(5) && c.r(6) == c.sp() + name && c.r(7) == c.sp() + extension,
                    "Alert source");
            c.put8(c.r(6), 0xd3);
            c.put8(c.r(7), 0x73);
            return 0;
        case language:
            return 0x104af;
        case format:
            require(c.r(3) == message && c.r(4) == pool + 0x11 && c.r(5) == 0x104af && c.r(6) == c.sp() + name &&
                        c.r(7) == c.sp() + extension && c.r(8) == line,
                    "Alert format");
            c.put32(message, line);
            return line;
        case dialog:
            require(c.r(3) == pool + 0x1e && c.r(4) == message && !c.r(5), "Dialog arguments");
            return 0x192c37;
        default:
            throw std::runtime_error("Unexpected alert dependency");
        }
    }
};
inline void fails(const State& s, Rewrite rewrite, Alert alert) {
    auto result = check_calls(suite, s, rewrite, alert);
    guest::Cpu c(*result);
    require(!c.r(3) && !c.u8(running) && c.u32(message) == alert.line, "Missing failure report");
}
inline Change change_byte(Word when, Word address, Word value) {
    return [=](State& s, Effects& e, Word at, unsigned) {
        if (when != at || e.mutated) return;
        e.mutated = true;
        guest::Cpu(s).put8(address, value);
    };
}
void check_scores();
void check_summary();
void check_notices();
void check_text();
} // namespace cm::checks::record_utils
