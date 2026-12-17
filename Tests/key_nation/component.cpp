#include "fixture.hpp"
#include "support/isolated_coverage.hpp"
namespace cm::checks::isolated {
Shape key_nation_shape(Word);
constexpr bool taken(Word pc) {
    switch (pc) {
    // The empty list item just branched away on the same CR field.
    case 0x10191e70:
    // The preceding test left the identical low byte equal to zero.
    case 0x1019266c:
    // Each special-index comparison is gated on two vacant rows. A
    // vacant left and occupied right already returned at 0x1019308c.
    // No call or load intervenes between these repeated checks.
    case 0x101930d0:
    case 0x101930d8:
    case 0x1019310c:
    case 0x10193114:
    case 0x10193148:
    case 0x10193150:
    case 0x10193188:
    case 0x10193190:
    case 0x101931c4:
    case 0x101931cc:
    case 0x10193200:
    case 0x10193208:
    // A missing right region returned at 0x1019323c. With no regions
    // a missing right nation would already have returned at 0x101930b4.
    case 0x10193268:
    case 0x10193290:
        return false;
    default:
        return true;
    }
}
} // namespace cm::checks::isolated
namespace cm::aot {
void key_nation_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot
int main() try {
    using namespace cm::checks::nations;
    check_lookups();
    check_dates();
    check_indices();
    check_defaults();
    check_seasons();
    check_lifetime();
    check_initials();
    check_order();
    check_options();
    check_bootstrap();
    check_setup();
    suite.report(0x10190180, 1712, {0x107156f0, split, language, dialog, 0x10778300, format});
    suite.report(0x10191c40, 36, {});
    suite.report(0x10191cd0, 82, {0x107156f0, split, language, dialog, format, 0x10781320});
    suite.report(0x10191e20, 46, {0x10775170, 0x10781320});
    suite.report(0x10191ee0, 38, {0x10781320});
    suite.report(0x10191f80, 15, {});
    suite.report(0x10191fd0, 86, {0x100c7d00, split, language, dialog, format});
    suite.report(0x10192130, 71, {0x10192740, 0x10192860});
    suite.report(0x10192250, 34, {});
    suite.report(0x101922e0, 28, {});
    suite.report(0x10192350, 87, {0x100c7d00, 0x10191fd0, split, language, dialog, format});
    suite.report(0x101924b0, 85, {0x10192130, split, language, dialog, format});
    suite.report(0x10192610, 40, {0x100c7d00, 0x10191fd0});
    suite.report(0x101926b0, 34, {});
    suite.report(0x10192740, 70, {split, language, dialog, format});
    suite.report(0x10192860, 82, {split, language, dialog, format});
    suite.report(0x101929b0, 233, {0x107156b0, 0x10715880});
    suite.report(0x10192d60, 113, {0x10727890, split, language, dialog, format});
    suite.report(0x10192f30, 54, {0x10768300});
    suite.report(0x10193010, 182, {0x107465f0});
    suite.report(0x101932f0, 64, {0x10193550});
    suite.report(0x101933f0, 10, {});
    suite.report(0x10193420, 51, {0x10727890, split, language, dialog, format});
    suite.report(0x101934f0, 23, {});
    suite.report(0x10193550, 23, {});
    suite.report(0x101935b0, 13, {0x10773320});
    suite.report(0x101935f0, 15, {0x10715880});
    for (const auto& [entry, record] : suite.totals) {
        require(record.changed && record.faults && (bool(record.interrupted) == !record.dependencies.empty()),
                "Missing boundary case at " + hex_address(entry));
    }
    auto totals = check_coverage("Key nation", suite.totals, key_nation_shape, reachable, taken);
    require(totals == CoverageTotals{27, 3327, 3327, 216, 416, 184}, "Key nation coverage changed");
} catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
}
