#include "fixture.hpp"
#include "support/isolated_coverage.hpp"
namespace cm::checks::isolated {
Shape record_utils_shape(Word);
constexpr bool possible(Word pc) {
    // Only days 14..42 reach the numeric week label. The quotient is
    // at least two, so its four-instruction singular arm cannot execute.
    return pc < 0x1030eae4 || pc > 0x1030eaf0;
}
} // namespace cm::checks::isolated
namespace cm::aot {
void record_utils_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot
int main() try {
    using namespace cm::checks::record_utils;
    check_scores();
    check_summary();
    check_notices();
    check_text();
    suite.report(0x1030d4a0, 144, {0x10462b80, 0x107156b0, 0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030d6e0, 94, {0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030d860, 64, {0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030d960, 64, {0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030da60, 60, {0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030db50, 93, {0x10727890, 0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030dcd0, 132, {0x102cb4b0, 0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030dee0, 137, {0x102cb570, 0x107156b0, 0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030e110, 99, {0x102cb4b0, 0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030e2a0, 107, {0x102cb570, 0x107156b0, 0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030e450, 93, {0x102cb4b0, 0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030e5d0, 110, {0x102cb570, 0x107156b0, 0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030e790, 58, {0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x1030e880, 185, {0x10727890, 0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    for (const auto& [entry, stats] : suite.totals)
        require(stats.changed && stats.faults && stats.interrupted, "No live or cut check at " + hex_address(entry));
    auto totals = check_coverage("Record utilities", suite.totals, record_utils_shape, possible);
    require(totals == CoverageTotals{14, 1444, 1440, 68, 135, 165}, "Record utility coverage changed");
} catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
}
