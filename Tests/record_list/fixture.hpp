#pragma once
#include "support/isolated_oracle.hpp"
#include "compat/record_list/call.hpp"

namespace cm::aot {
bool record_list_reference(State&, std::uint32_t root, bool first);
}
namespace cm::checks::lists {
using namespace cm::checks::isolated;
namespace owner = cm::aot::record_list;
inline Suite<record_list_reference> suite("Record list");

inline constexpr Word append = 0x10738d10, forward = 0x10738e00, backward = 0x10738e30;
inline constexpr Word remove_value = 0x10738e60, remove_node = 0x10738f50, peek = 0x10738ff0, assign = 0x10739010;
inline constexpr Word allocate = 0x10773520, construct = 0x10738b20, destroy = 0x10738ba0, compare = 0x10778390;
// Use independent offsets and deliberately unaligned nodes.
inline constexpr Word list = fixture + 0x121, source = fixture + 0x302, value = fixture + 0x4c3;
inline constexpr Word invalid = fixture + 0x50505, fresh = fixture + 0x72d;
inline constexpr Word node(unsigned n) {
    return fixture + 0x913 + n * 23;
}
inline constexpr Word data(unsigned n) {
    return fixture + 0x1001 + n * 41;
}

inline auto input(Word entry) {
    auto result = std::make_unique<State>();
    auto& s = *result;
    s.pc = entry;
    s.registers.fill(0xa5);
    s.unique.fill(0xb7);
    s.budget = 10000;
    s.memory.map(fixture, 0x2000);
    s.memory.map(stack - 0x1000, 0x1800);
    guest::Cpu c(s);
    for (unsigned i = 0; i < 32; ++i) {
        c.set(i, 0x91829289u + i * 23);
        s.wr<1>(1280 + i, 0);
    }
    c.set({{1, stack}, {2, toc}, {3, list}, {4, value}, {5, 7}});
    c.set_lr(return_sentinel);
    return result;
}

inline void chain(guest::Cpu c, Word header, unsigned first, unsigned count, Word cursor = 0) {
    c.put16(header, count);
    c.put16(header + 2, 0xbefe);
    c.put32(header + 4, count ? node(first) : 0);
    c.put32(header + 8, count ? node(first + count - 1) : 0);
    c.put32(header + 12, cursor);
    for (unsigned i = first; i < first + count; ++i) {
        c.put32(node(i), data(i));
        c.put16(node(i) + 4, i + 1);
        c.put16(node(i) + 6, 0xd15c);
        c.put32(node(i) + 8, i + 1 == first + count ? 0 : node(i + 1));
        c.put32(node(i) + 12, i == first ? 0 : node(i - 1));
        c.put32(data(i), 0x10000000 + 17 * i);
    }
}

inline void stop_calls(const State& initial, Rewrite rewrite, const Reply& reply, unsigned count) {
    for (unsigned i = 1; i <= count; ++i)
        suite.compare(initial, rewrite, {.reply = reply, .stop_at = i, .repeat_unobserved = true});
}

inline void frame_faults(Word entry, Rewrite rewrite) {
    auto initial = input(entry);
    for (Word sp : {invalid, fixture, fixture + 4, fixture + 8, fixture + 12, fixture + 16, fixture + 0x1ff8}) {
        guest::Cpu(*initial).set(1, sp);
        suite.compare(*initial, rewrite, {.fault = true, .repeat_unobserved = true});
    }
}
void check_cursors();
void check_append();
void check_erase();
void check_assign();
} // namespace cm::checks::lists
