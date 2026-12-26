#include "fixture.hpp"
#include "compat/officials_manager/expand.hpp"

namespace cm::checks::officials_manager {
namespace {
struct Recruitment {
    Word extra;
    bool fail = false;
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        switch (target) {
        case resize:
            require(c.r(3) == official && c.r(4) == 44 * (c.u32(count) + extra), "Resize pool");
            return fail ? 0 : output;
        case first_name:
        case surname:
            require(c.r(3) == c.r(22), "Name nation");
            return target == first_name ? 1000 + n : 2000 + n;
        case sort_rows:
            require(c.r(3) == output && c.r(4) == c.u32(count) && c.r(5) == 44 && c.r(6) == 0x108b8d9c,
                    "Sort after extension");
            return 17;
        case random_word:
            return 0xabc00000 + n;
        case fatal:
            require(c.r(3) == ~Word{} && !c.u8(running), "Expansion failure");
            c.put32(count + 4, output);
            return 0;
        default:
            return Alert{834, 0x40, 0x38}(s, target, n);
        }
    }
};
} // namespace

void check_expand() {
    const auto run = owner::extend_pool;
    auto s = input(0x102d1e30, object, 1);
    guest::Cpu c(*s);
    c.set(5, nation);
    check_variants(*s, run);
    c.put32(nation + 116, 1);
    for (Word n : {0u, ~0u, 1u, 2u}) {
        c.set(4, n);
        check_variants(*s, run, Recruitment{n});
    }
    c.set(4, 1);
    c.set(5, 0);
    seed(c, ~Word{} - 65536);
    check_variants(*s, run, Recruitment{1});
    check_variants(*s, run, Recruitment{1, true});
    seed(c, 0, 0, 0);
    check_variants(*s, run, Recruitment{1});
    seed(c, 73);
    const auto result = check_variants(*s, run, Recruitment{1});
    require(guest::Cpu(*result).u32(cursor) == draw_table + 24, "Expected twelve consecutive samples");
    suite.compare(*s, run, {.reply = Recruitment{1}, .on_write = replace(output + 4 * 44 + 26, salt, 7)});
    suite.compare(*s, run, {.reply = Recruitment{1}, .on_write = replace(output + 4 * 44 + 28, count, 6)});
    c.put32(toc - 0x7b90, invalid);
    suite.compare(*s, run, {.reply = Recruitment{1}, .fault = true});
}
} // namespace cm::checks::officials_manager
