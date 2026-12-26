#include "fixture.hpp"
#include "compat/officials_manager/draw.hpp"
#include <limits>

namespace cm::checks::officials_manager {
void check_draw() {
    const Reply refill = [](State& s, Word target, unsigned n) -> Word {
        require(target == random_word && n <= 2 && guest::Cpu(s).u32(cursor) == draw_table, "refill boundary");
        return n == 1 ? 0x87654321 : 0x1234ffff;
    };
    auto s = input(0x102d23b0);
    guest::Cpu c(*s);
    const auto run = owner::draw_index;
    for (Word limit : {0u, 1u, 65535u, 65536u, 65537u, 0xffff0000u, 0xffff0001u, ~0u, 0x80000000u,
                       0x7fffffffu, 0x1999999au, 0x33333333u, 0x0ccccccdu, 0xf3333333u}) {
        c.set(3, limit);
        for (Word salt_value : {0u, 1u, 0x10000u, 0x7fffffffu, 0x80000000u, ~0u}) {
            for (auto [start, end] : {std::pair{0, 128}, {128, 128}, {0, 2}, {0, 0}}) {
                seed(c, salt_value, start, end);
                const auto result = suite.compare(*s, run, {.reply = refill, .mutation = true});
                if (!limit) require(guest::Cpu(*result).u32(cursor) == c.u32(cursor), "Zero range consumed a sample");
            }
        }
    }
    c.set(3, 65536);
    seed(c, 1, 0, 0);
    check_variants(*s, run, refill);
    seed(c, 1);
    suite.compare(*s, run, {.reply = refill, .change = replace(draw_table + 4, salt, 73)});
    s->wr<1>(1308, 1);
    suite.compare(*s, run, {.reply = refill, .trap = Trap::inexact});
    s->wr<1>(1308, 0);
    c.put_f64(constants, 0.0);
    s->wr<1>(1304, 1);
    suite.compare(*s, run, {.reply = refill, .trap = Trap::invalid});
    s->wr<1>(1304, 0);
    for (auto divisor : {0.0, -0.0, -1.0, 65535.0, std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()}) {
        c.put_f64(constants, divisor);
        suite.compare(*s, run, {.reply = refill});
    }
    for (auto address : {toc - 0x7b90, toc - 0x7b84, toc - 0x7b88, toc - 0x50e0, cursor}) {
        const Word saved = c.u32(address);
        c.put32(pool_end, 0xf0000000);
        c.put32(address, invalid);
        suite.compare(*s, run, {.reply = refill, .fault = true});
        c.put32(address, saved);
    }
}
} // namespace cm::checks::officials_manager
