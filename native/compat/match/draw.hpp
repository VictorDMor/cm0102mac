#pragma once

#include "../../engine/random/draw.hpp"
#include "../../guest_abi.hpp"

namespace cm::aot {

// Both the direct entry and the side calculation use the same guest pool.
// The cursor is visible before the end test and again before the callback.
// Neither its sample nor the salt may be retained across a refill.
struct MatchDrawPool {
    std::uint32_t salt, cursor;

    explicit MatchDrawPool(const guest::Cpu& c) : salt(c.toc(-0x7b90)), cursor(c.toc(-0x7b84)) {}

    template<bool publish_cursor = false>
    std::uint32_t take(guest::Cpu& c, std::int32_t limit, const auto& refill) const {
        const auto next = c.u32(cursor) + 2;
        if constexpr (publish_cursor) c.set(4, next);
        c.put32(cursor, next);
        const auto end = c.toc(-0x7b88);
        const auto last = c.u32(end);
        if constexpr (publish_cursor) c.compare_logical(0, next, last);
        if (next > last) {
            c.put32(cursor, c.toc(-0x7b8c));
            // Publish r28-r30 only on the rare call out. The
            // inline caller has its own live table pointers in r30/r31.
            const auto saved28 = c.r(28), saved29 = c.r(29), saved30 = c.r(30);
            c.set(28, salt);
            c.set(29, cursor);
            c.set(30, std::uint32_t(limit));
            c.set(3, end);
            c.set(4, next);
            refill();
            c.put32(salt, c.r(3) & 0xffff);
            c.set(28, saved28);
            c.set(29, saved29);
            c.set(30, saved30);
        }
        const auto sample = c.u16(c.u32(cursor));
        return std::uint32_t(sample) + c.u32(salt);
    }
};

}  // namespace cm::aot
