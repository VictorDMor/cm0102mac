#include "fixture.hpp"
#include "support/isolated_coverage.hpp"

namespace cm::checks::isolated {
Shape linked_text_shape(Word);

// The caller has already returned on a zero row count. A nonempty
// paragraph has 1..50 lines, so clamping to one cannot select zero.
constexpr bool reachable_site(Word pc) { return pc != 0x1074c540; }
constexpr bool taken(Word pc) {
    switch (pc) {
    case 0x1074c14c: // Once found, the local offset is below every later line's cumulative start.
    case 0x1074c170: // The first end match exits the scan immediately.
    case 0x1074c3ec: // Middle rows start at the first row plus one.
    case 0x1074c484: // A distinct last row follows the first. Neither index can be negative.
        return false;
    default:
        return true;
    }
}
}
namespace cm::aot {
void linked_text_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot

int main() try {
    using namespace cm::checks::linked_text;
    check_lifetime();
    check_content();
    check_layout();
    suite.report(0x1074b6e0, 17, {assign});
    suite.report(0x1074b730, 36, {next, assign, link});
    suite.report(0x1074b7c0, 28, {0x10738c20, 0x107735a0, 0x10773610});
    suite.report(0x1074b830, 75, {split, language, dialog, format, 0x107735f0, 0x10773610, length, copy});
    suite.report(0x1074b960, 84, {split, language, dialog, format, 0x107735f0, 0x10773610, length, assign});
    suite.report(0x1074bab0, 133, {split, language, dialog, format, 0x10773520, 0x10738c00, 0x10738d10,
                                  next, length, copy, 0x1077dc90});
    suite.report(0x1074bcd0, 547, {0x10719740, next, split, language, dialog, 0x1076d1e0, format,
                                   length, copy, 0x1077dd10, 0x1077dda0});
    suite.report(0x1074c570, 24, {0x10738c20, 0x10773610});
    for (const auto& [entry, stats] : suite.totals)
        require(stats.changed && stats.faults && stats.interrupted, "No live or cut check at " + hex_address(entry));
    const auto totals = check_coverage("Linked text", suite.totals, linked_text_shape, reachable_site, taken);
    require(totals == CoverageTotals{8, 945, 944, 74, 143, 89}, "Linked text coverage changed");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
