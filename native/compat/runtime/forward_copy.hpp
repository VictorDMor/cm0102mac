#pragma once

#include "guest_abi.hpp"
#include "semantic_dependency_dispatch.hpp"

namespace cm::aot::compat {

// A higher overlapping destination feeds subsequent loads. A partial
// mapping, observer or budget stop must see each completed byte.
inline bool try_forward_span(guest::Cpu& c) {
    auto& s = c.s;
    const auto destination = c.r(6), source = c.r(4), count = c.r(5);
    if (destination > source && destination - source < count) return false;
    const auto steps = std::uint64_t(count) * 6;
    if (s.executed >= s.budget || steps > s.budget - s.executed) return false;
    auto* to = GuestRegisterFrame::writable_span(s.memory, destination, count);
    const auto* from = GuestRegisterFrame::readable_span(s.memory, source, count);
    if (!to || !from) return false;

    std::memmove(to, from, count);
    c.set(0, to[count - 1]);
    c.set(4, source + count);
    c.set(5, 0);
    c.set(6, destination + count);
    s.wr<1>(guest::reg::xer_ca, 1);
    c.compare(0, 0, 0);
    s.charge(steps);
    return true;
}

inline void copy_forward(State& s, SemanticDependencyDispatch*) {
    guest::Cpu c(s);
    s.step(0x10771110);
    s.charge(1);
    c.compare_logical(0, c.r(3), 0);
    if (!c.r(3)) return c.finish();
    s.step(0x10771118);
    s.charge(1);
    c.compare_logical(0, c.r(5), 0);
    if (!c.r(5)) return c.finish();

    s.step(0x10771120);
    s.charge(1);
    c.set(6, c.r(3));
    if (!try_forward_span(c)) {
        do {
            s.step(0x10771128);
            s.charge(5);
            c.set(0, c.u8(c.r(4)));
            const auto count = c.r(5);
            s.wr<1>(guest::reg::xer_ca, count != 0);
            c.set(5, count - 1);
            const auto upper = c.cr(0) & 0xf0;
            c.compare(0, std::int32_t(count - 1), 0);
            c.set_cr(0, c.cr(0) | upper);
            // A failed store leaves the source advanced and the destination
            // in place. A write observer can also change the loop condition.
            c.set(4, c.r(4) + 1);
            c.put8(c.r(6), c.r(0));
            c.set(6, c.r(6) + 1);
        } while (!(c.cr(0) & 2));
    }
    s.step(0x10771140);
    c.finish();
}
} // namespace cm::aot::compat
