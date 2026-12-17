#include "fixture.hpp"
#include "support/isolated_coverage.hpp"
namespace cm::checks::isolated {
Shape ruling_body_shape(Word);
constexpr bool taken(Word pc) {
    // Home and away skip an empty slot. The next beq reuses the same
    // condition without an intervening write to CR0.
    return pc != 0x105bbfd0 && pc != 0x105bc0a4;
}
} // namespace cm::checks::isolated
namespace cm::aot {
void ruling_body_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot
int main() try {
    using namespace cm::checks::rulebooks;
    check_defaults();
    check_lifetime();
    check_archive();
    check_review();
    check_reset();
    check_fixture();
    check_bookings();
    check_changes();
    check_eligibility();
    check_description();
    check_report();
    suite.report(0x105b3360, 2, {});
    suite.report(0x105b3370, 2, {});
    suite.report(0x105b3380, 1, {});
    suite.report(0x105bb3e0, 56, {0x105bb540, 0x10738c00, 0x10739890, 0x10768810, 0x10769b60, 0x10773520, 0x1077b720});
    suite.report(0x105bb4c0, 30, {0x10738c20, 0x107735a0, 0x10775170});
    suite.report(
        0x105bb540, 214,
        {0x10715880, 0x10738d10, 0x10739890, 0x10747a80, 0x10768810, 0x10769b60, 0x10775130, 0x1077b720, 0x10781320});
    suite.report(0x105bb8a0, 152, {0x10738e00, 0x10739890, 0x10747cc0, 0x10768810, 0x10769b60, 0x1077b720, 0x10781320});
    suite.report(0x105bbb10, 140, {0x100dfb30, 0x100e0250, 0x100e0700, 0x105bc2b0, 0x10738e00, 0x10738e60});
    suite.report(0x105bbd40, 102, {0x100e0090, 0x100e7080, 0x100e70b0, 0x105bd320});
    suite.report(0x105bbee0, 239,
                 {0x10082f20, 0x100c7d00, 0x100ce250, 0x100e0250, 0x100e05c0, 0x100e8780, 0x10494d20, 0x10781320});
    suite.report(0x105bc2a0, 1, {});
    suite.report(0x105bc2b0, 144,
                 {0x100e7040, 0x100e7080, 0x100e70b0, 0x10739890, 0x10768810, 0x10769b60, 0x10775130, 0x107751b0,
                  0x10778300, 0x1077b720});
    suite.report(0x105bc4f0, 52, {0x100e0090, 0x105bc2b0});
    suite.report(0x105bc5c0, 13, {0x105bc2b0});
    suite.report(0x105bc600, 258,
                 {0x100e0250, 0x100e7040, 0x1048b180, 0x107156b0, 0x10718130, 0x10738c00, 0x10738c20, 0x10738e00,
                  0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x105bca10, 304,
                 {0x100e0250, 0x100e7040, 0x100e7780, 0x1030e880, 0x10715e00, 0x10717dd0, 0x10727890, 0x10739890,
                  0x10768810, 0x10769b60, 0x1077b720, 0x10781320});
    suite.report(0x105bcee0, 2, {});
    suite.report(0x105bcef0, 33, {0x105bc2b0, 0x10781320});
    suite.report(0x105bcf80, 34, {0x10739890, 0x10768810, 0x10769b60, 0x1077b720});
    suite.report(0x105bd010, 194, {});
    suite.report(0x105bd320, 88,
                 {0x100e7080, 0x100e70b0, 0x10739890, 0x10739ef0, 0x10768810, 0x10769b60, 0x107751b0, 0x1077b720});
    suite.report(0x105bd480, 25, {});
    suite.report(0x105bd4f0, 28, {0x10738e00, 0x10738e60});
    for (const auto& [entry, record] : suite.totals) {
        // Five constant/default answers do not access any memory.
        const bool pure = entry == 0x105b3360 || entry == 0x105b3370 || entry == 0x105b3380 || entry == 0x105bc2a0 ||
                          entry == 0x105bcee0;
        require((pure || (record.changed && record.faults)) &&
                    (bool(record.interrupted) == !record.dependencies.empty()),
                "Missing boundary case at " + hex_address(entry));
    }
    auto totals = check_coverage("Rulebook", suite.totals, ruling_body_shape, reachable, taken);
    require(totals == CoverageTotals{23, 2114, 2114, 190, 378, 163}, "Rulebook coverage changed");
} catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
}
