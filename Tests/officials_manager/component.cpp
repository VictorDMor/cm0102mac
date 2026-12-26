#include "fixture.hpp"
#include "support/isolated_coverage.hpp"

namespace cm::checks::isolated {
Shape officials_manager_shape(Word);
// The signed, wrapped tenfold product divided by 65535 lies in
// [-32768,32768]. The correction cannot enter another wide draw.
constexpr bool reachable_site(Word pc) {
    if (pc >= 0x102d2518 && pc < 0x102d2884) return false;
    // Two consecutive beq instructions test the very same home-nation
    // pointer. A null pointer has taken the first exit at 0x102d3048.
    if (pc >= 0x102d3058 && pc < 0x102d31b4) return false;
    // One official already took the single-row path at 0x102d34cc.
    return pc != 0x102d34e4 && pc != 0x102d34e8;
}
// The one-record tail has a count of exactly one on entry.
constexpr bool can_take(Word pc) {
    // The batch loop requires n > 8 before comparing n - 8 to zero.
    // It processes floor((n-1)/8) batches and leaves 1..8 tail records.
    return pc != 0x102d55d0 && pc != 0x102d4ef4 && pc != 0x102d5138;
}
}
namespace cm::aot {
void officials_manager_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot

int main() try {
    using namespace cm::checks::officials_manager;
    check_duties();
    check_lifetime();
    check_grades();
    check_sort();
    check_draw();
    check_groups();
    check_construct();
    check_archive();
    check_expand();
    check_profiles();
    check_appointments();
    check_season();
    check_pools();
    suite.report(0x102d0dc0, 37, {dispose, release});
    suite.report(0x102d15d0, 10, {});
    suite.report(0x102d36b0, 4, {});
    suite.report(0x102d5a50, 53, {split, language, dialog, format});
    suite.report(0x102d4590, 74, {});
    suite.report(0x102d51a0, 31, {});
    suite.report(0x102d5880, 16, {});
    suite.report(0x102d58c0, 11, {});
    suite.report(0x102d58f0, 29, {});
    suite.report(0x102d5970, 28, {});
    suite.report(0x102d59e0, 28, {});
    suite.report(0x102d23b0, 131, {random_word});
    suite.report(0x102d5220, 243, {0x104646d0, random_word, 0x102d23b0});
    suite.report(0x102d55f0, 162, {0x104646d0, random_word, 0x102d23b0});
    suite.report(0x102d0a50, 218, {0x1077fee0, 0x10727890, dialog, 0x102d0e60, 0x102d1600, allocation});
    suite.report(0x102d0e60, 217, {open_member, close_member, read_member, absolute, allocation, dispose, zeroed,
                                  split, language, format, dialog, fatal});
    suite.report(0x102d11d0, 256, {open_member, close_member, write_member, split, language, format, dialog});
    suite.report(0x102d1e30, 351, {resize, first_name, surname, random_word, sort_rows,
                                  split, language, format, dialog, fatal});
    suite.report(0x102d36c0, 947, {random_word, 0x102d23b0, calendar_date});
    suite.report(0x102d2930, 774, {friendly, occupied, random_word, 0x102d23b0});
    suite.report(0x102d46c0, 695, {active_league, age_query, new_name, random_word, 0x102d23b0});
    suite.report(0x102d1600, 522, {0x102d36c0, sort_rows, zeroed, dispose, allocation, active_league, friendly,
                                  0x102d1e30, split, language, format, dialog, fatal});
    for (const auto& [entry, stats] : suite.totals)
        require(stats.changed && stats.faults && (stats.dependencies.empty() || stats.interrupted),
                "Missing live change, fault or interruption at " + hex_address(entry));
    const auto totals = check_coverage("Officials manager", suite.totals, officials_manager_shape,
                                       reachable_site, can_take);
    require(totals == CoverageTotals{22, 5145, 4837, 365, 685, 208}, "Officials manager coverage changed");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
