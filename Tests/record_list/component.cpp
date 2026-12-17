#include "fixture.hpp"
#include "support/isolated_coverage.hpp"
#include "compat/record_list/cursor.hpp"

namespace cm::checks::isolated {
Shape record_list_shape(Word root);
}
namespace cm::aot {
void record_list_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot

namespace cm::checks::lists {
void check_cursors() {
    struct Case {
        Word entry;
        Rewrite move;
        unsigned instructions;
    };
    for (auto [entry, move, size] :
         {Case{forward, owner::next, 10}, Case{backward, owner::previous, 10}, Case{peek, owner::peek, 7}}) {
        auto initial = input(entry);
        guest::Cpu c(*initial);
        for (unsigned n = 0; n <= 5; ++n)
            for (unsigned index = 0; index <= n; ++index)
                for (bool null : {false, true}) {
                    const Word cursor = index == n ? 0 : node(index);
                    chain(c, list, 0, n, cursor);
                    if (cursor && null) c.put32(cursor, 0);
                    auto result = suite.compare(*initial, move, {.mutation = null, .repeat_unobserved = true});
                    guest::Cpu actual(*result);
                    const auto expected =
                        !cursor || entry == peek ? cursor : c.u32(cursor + (entry == forward ? 8 : 12));
                    require(actual.u32(list + 12) == expected && actual.r(3) == (cursor && !null ? data(index) : 0),
                            "Cursor or payload");
                }
        // The cursor cell itself can be a payload, link or both the
        // list cursor and the backward link of the same node.
        for (Word offset : {0u, 4u, 8u, 12u}) {
            chain(c, list, 0, 1, list + offset);
            suite.compare(*initial, move, {.repeat_unobserved = true});
        }
        chain(c, list, 0, 1, node(0));
        suite.compare(*initial, move, {.change = [](State& s, Effects& e, Word at, unsigned) {
            if (at != list + 12 || e.mutated) return;
            e.mutated = true;
            guest::Cpu(s).put32(node(0), value);
        }});
        for (Word cursor : {invalid, fixture + 0x1ffc}) {
            c.put32(list + 12, cursor);
            suite.compare(*initial, move, {.fault = cursor == invalid || entry != peek, .repeat_unobserved = true});
        }
        c.set(3, invalid);
        suite.compare(*initial, move, {.fault = true, .repeat_unobserved = true});
        // Only the last field resides in the mapped low page.
        initial->memory.map(0, 0x1000);
        c.set(3, 0xfffffff4);
        c.put32(0, node(0));
        suite.compare(*initial, move, {.repeat_unobserved = true});
        suite.report(entry, size, {});
    }
}
} // namespace cm::checks::lists

int main() try {
    using namespace cm::checks::lists;
    check_cursors();
    check_append();
    check_erase();
    check_assign();
    const auto result = check_coverage("Record lists", suite.totals, record_list_shape);
    require(result == CoverageTotals{7, 229, 229, 19, 38, 9}, "Incomplete record-list coverage");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
