#pragma once
#include "commentary_oracle.hpp"
#include "compat/match/commentary_catalog.hpp"

namespace cm::checks::commentary {
inline void cleanup_cases() {
    using namespace event_fixture;
    using match_event::native::release_catalog;
    constexpr Word sentinel = weights - 0x200, other_table = weights + 0x1000, last = catalog + 676 * 20;
    const auto discard = [](State& state, Word target, unsigned ordinal) {
        require(target == 0x10775170, "Unexpected catalog service");
        state.memory.write<4>(logging + ordinal * 4, state.r<4>(12));
        return 0xbad00000u + ordinal;
    };
    auto s = input(0x101fee90);
    auto& m = s->memory;
    m.write<4>(toc - 0x529c, sentinel);
    for (unsigned i = 0; i < 677; ++i)
        m.write<4>(catalog + 20 * i + 8, i % 2 ? sentinel : 0);
    m.write<1>(toc - 0x3903, 0xee);
    m.write<1>(toc - 0x390c, 0x11);
    compare(*s, release_catalog);
    m.write<4>(last + 8, other_table);
    m.write<2>(last + 12, 0);
    m.write<4>(catalog + 8, weights);
    for (Word count : {0x8000u, 0xffffu, 0u, 1u, 2u, 3u}) {
        m.write<2>(catalog + 12, count);
        for (unsigned mask = 0; mask < 4; ++mask) {
            for (unsigned i = 0; i < 3; ++i) {
                m.write<4>(weights + 0x10c * i + 0x104, mask & 1 ? packet + 8 * i : 0);
                m.write<4>(weights + 0x10c * i + 0x108, mask & 2 ? packet + 8 * i + 4 : 0);
            }
            auto result = compare(*s, release_catalog, {.reply = discard, .mutation = true});
            auto& out = result->memory;
            require(!out.read<4>(catalog + 8) && out.read<4>(catalog + 28) == sentinel &&
                    !out.read<4>(last + 8) && !out.read<1>(toc - 0x3903) && out.read<1>(toc - 0x390c) == 255 &&
                    result->r<4>(2432) == stack, "Catalog cleanup did not restore the frame and flags");
        }
    }
    for (unsigned stop = 1; stop <= 8; ++stop)
        compare(*s, release_catalog, {.reply = discard, .stop_at = stop});
    for (Word marker : {0u, 1u, 2u}) {
        const auto changed = compare(*s, release_catalog, {.reply = discard,
            .change = [marker](State& state, Effects& effects, Word at, unsigned) {
                if (at != weights + 0x104 || effects.mutated) return;
                effects.mutated = true;
                state.memory.write<4>(catalog + 8, other_table);
                state.memory.write<4>(other_table + 0x108, other);
                state.memory.write<2>(catalog + 12, marker);
            }});
        require(changed->memory.read<4>(logging + 8) == other && changed->memory.read<4>(logging + 12) == other_table,
                "Stale private line or table during cleanup");
    }
    // A release may rewrite both the slot and the signed count. The
    // second string belongs to the new table, even when the count shrinks.
    for (Word count : {0xffffu, 0u, 1u, 2u, 3u}) {
        const auto service = [=](State& state, Word target, unsigned ordinal) {
            const auto result = discard(state, target, ordinal);
            if (ordinal == 1) {
                state.memory.write<4>(catalog + 8, other_table);
                state.memory.write<4>(other_table + 0x108, other);
                state.memory.write<4>(other_table + 0x10c + 0x104, other + 4);
                state.memory.write<2>(catalog + 12, count);
            }
            return result;
        };
        auto result = compare(*s, release_catalog, {.reply = service, .mutation = true});
        require(result->memory.read<4>(logging + 8) == other &&
                result->memory.read<4>(logging + 12) == (std::int16_t(count) > 1 ? other + 4 : other_table),
                "Release did not reload the variant count and line table");
    }
    const auto invalidate = [](State& state, Effects& effects, Word at, unsigned) {
        if (at == weights + 0x104 && !effects.mutated) {
            effects.mutated = true;
            state.memory.write<4>(catalog + 8, 0xffff0000);
        }
    };
    const auto interrupted = compare(*s, release_catalog, {.reply = discard, .change = invalidate, .fault = true});
    require(interrupted->memory.read<4>(logging + 4) == packet, "Missing release before table fault");
    m.write<4>(toc - 0x5298, fixture + 0x90000 - 20);
    compare(*s, release_catalog, {.fault = true});
    m.write<4>(toc - 0x5298, 0);
    compare(*s, release_catalog, {.fault = true});
    constexpr Word alternate_toc = 0x43000000;
    m.map(alternate_toc - 0x529c, 8);
    m.map(alternate_toc - 0x3903, 1);
    m.write<4>(alternate_toc - 0x529c, sentinel);
    m.write<4>(alternate_toc - 0x5298, catalog);
    m.write<1>(alternate_toc - 0x3903, 0xbb);
    s->wr<4>(8, alternate_toc);
    auto partial = compare(*s, release_catalog, {.reply = discard, .fault = true});
    require(!partial->memory.read<1>(alternate_toc - 0x3903), "Fault suppressed the first flag reset");
    frame_faults(s->pc, release_catalog);
    report(s->pc, 52, {0x10775170});
}
} // namespace cm::checks::commentary
