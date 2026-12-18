#pragma once
#include "support/isolated_calls.hpp"
#include "compat/linked_text/call.hpp"

namespace cm::aot {
bool linked_text_reference(State&, std::uint32_t, bool);
}

namespace cm::checks::linked_text {
using namespace cm::checks::isolated;
namespace owner = cm::aot::linked_text;
inline Suite<linked_text_reference> suite("Linked text");
inline constexpr Word object = fixture + 0x101, source = fixture + 0x221, list = fixture + 0x331,
                      row = fixture + 0x445, label = fixture + 0x751, text = fixture + 0x940,
                      message = fixture + 0xe00, pool = fixture + 0x1200, running = fixture + 0x1800,
                      invalid = fixture + 0x200000;
inline constexpr Word assign = 0x1074b830, link = 0x1074bab0, length = 0x1077dbd0, copy = 0x1077dbf0,
                      next = 0x10738e00, split = 0x10739890, language = 0x10768810, format = 0x1077b720,
                      dialog = 0x10769b60;

inline auto input(Word entry, Word a = object, Word b = label) {
    auto s = std::make_unique<State>();
    s->pc = entry;
    s->budget = 500000;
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
    c.put32(toc - 0x3e20, pool);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 1);
    c.put32(object, text);
    c.put32(object + 4, list);
    c.put32(list + 4, row);
    c.put32(row + 200, 0x12345678);
    c.put32(row + 204, 0x87654321);
    return s;
}

struct Alert {
    Word line, name, extension;
    Word operator()(State& state, Word entry, unsigned) const {
        guest::Cpu c(state);
        switch (entry) {
        case split:
            require(c.r(3) == pool && !c.r(4) && !c.r(5) && c.r(6) == c.sp() + name && c.r(7) == c.sp() + extension,
                    "Alert source");
            c.put8(c.r(6), 0x67);
            c.put8(c.r(7), 0x5d);
            return 0;
        case language:
            return 0x104af;
        case format:
            require(c.r(3) == message && c.r(4) == pool + 0xe && c.r(5) == 0x104af && c.r(6) == c.sp() + name &&
                        c.r(7) == c.sp() + extension && c.r(8) == line, "Alert format");
            c.put32(message, line);
            return line;
        case dialog:
            require(c.r(3) == pool + 0x1b && c.r(4) == message && !c.r(5), "Alert title");
            c.put32(toc - 0x7bac, running + 1);
            return 0x1234567;
        default:
            throw std::runtime_error("Unexpected alert dependency " + hex_address(entry));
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
void check_lifetime();
void check_content();
void check_layout();
} // namespace cm::checks::linked_text
