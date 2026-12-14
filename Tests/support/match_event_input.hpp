#pragma once

#include "match_event.hpp"
#include "semantic_io_checks.hpp"

namespace cm::checks::event_fixture {
using namespace cm::semantic_io_checks;
namespace selection = cm::aot::match_event;

constexpr auto queue = fixture + 0x10000, match = fixture + 0x20000, packet = fixture + 0x30000, other = packet + 0x100;
constexpr auto catalog = fixture + 0x40000, weights = fixture + 0x48000, doubles = fixture + 0x60000;
constexpr auto cursor = fixture + 0x20, salt = fixture + 0x24, pool_end = fixture + 0x28;
constexpr auto pool = fixture + 0x1000, logging = fixture + 0x62000;

inline void fill_pool(State& s, std::uint32_t value) {
    for (unsigned off = 0; off <= 0x100; off += 2) s.memory.write<2>(pool + off, value);
}

// The component checker and the production-route test start from the
// same small, fully mapped match and pool. No installed game is needed.
inline std::unique_ptr<State> seed(unsigned index) {
    auto s = std::make_unique<State>();
    s->registers.fill(0xa5);
    s->unique.fill(0xb7);
    for (unsigned n = 1280; n < 1312; ++n) s->wr<1>(n, 0);
    auto& mem = s->memory;
    mem.map(fixture, 0x90000);
    mem.map(stack - 0x4000, 0x5000);
    mem.map(toc - 0x8000, 0x9000);
    s->wr<4>(4, stack);
    s->wr<4>(8, toc);
    s->wr<4>(4128, return_sentinel);
    s->pc = selection::entries.at(index);
    s->wr<4>(12, queue);
    s->wr<4>(16, packet);
    s->wr<4>(20, match);
    s->wr<4>(24, 0);

    mem.write<4>(toc - 0x52a4, doubles);
    mem.write<8>(doubles, float_bits<8>(65535));
    mem.write<8>(doubles + 8, UINT64_C(0x4330000080000000));
    mem.write<4>(toc - 0x7b90, salt);
    mem.write<4>(toc - 0x7b8c, pool);
    mem.write<4>(toc - 0x7b88, pool_end);
    mem.write<4>(toc - 0x7b84, cursor);
    mem.write<4>(cursor, pool);
    mem.write<4>(pool_end, pool + 0x100);
    fill_pool(*s, 0);

    mem.write<4>(toc - 0x5298, catalog);
    mem.write<4>(toc - 0x7ba8, logging);
    mem.write<4>(toc - 0x52a0, logging + 0x1000);
    mem.write<4>(toc - 0x7bac, fixture + 0x80);
    for (unsigned n = 0; n < 0x2a5; ++n) {
        const auto row = catalog + n * 20;
        mem.write<1>(row, 0);
        mem.write<1>(row + 4, 1);
        mem.write<4>(row + 8, weights);
        mem.write<2>(row + 12, 2);
        mem.write<4>(row + 16, 100);
    }
    mem.write<2>(weights, 50);
    mem.write<2>(weights + 0x10c, 50);
    for (unsigned slot = 0; slot < 12; ++slot) {
        mem.write<2>(queue + 0x30 + slot * 20, 0x1f40);
        mem.write<1>(queue + 0x40 + slot * 20, 255);
    }
    for (auto event : {packet, other}) {
        mem.write<2>(event, 0x1f40);
        mem.write<1>(event + 7, 255);
    }
    mem.write<2>(match + 0x7948, 100);
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned slot = 0; slot < 20; ++slot) {
            const auto actor = match + 0x311c + side * 0x2350 + slot * 0x1c4;
            const auto record = fixture + 0x70000 + (side * 20 + slot) * 0x100;
            mem.write<4>(actor + 0x1a4, match);
            mem.write<4>(actor + 0x6c, record);
            mem.write<4>(actor + 0x70, record);
            mem.write<1>(actor + 0x27, side);
        }
    }

    switch (index) {
    case 0: case 1:
        s->wr<4>(12, match);
        s->wr<4>(16, 0);
        s->wr<4>(20, 0);
        break;
    case 2: s->wr<4>(20, 0); break;
    case 3: s->wr<4>(12, 10); break;
    case 4: mem.write<2>(queue + 8, 1); break;
    case 5: case 6: s->wr<4>(20, other); break;
    case 7:
        s->wr<4>(16, 0x1f40);
        s->wr<4>(28, 0);
        s->wr<4>(32, 255);
        s->wr<4>(36, 255);
        s->wr<4>(40, 0);
        break;
    case 8: s->wr<4>(16, 0x1f40); break;
    default: throw std::logic_error("Missing event input");
    }
    s->budget = 100000;
    return s;
}

} // namespace cm::checks::event_fixture
