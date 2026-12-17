#include "fixture.hpp"
#include "support/isolated_coverage.hpp"
namespace cm::checks::isolated {
Shape virtual_staff_shape(Word);
}
namespace cm::aot {
void virtual_staff_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot
int main() try {
    using namespace cm::checks::virtuals;
    check_selection();
    check_positions();
    check_lifetime();
    check_reservations();
    check_relocation();
    check_match_setup();
    check_clubs();
    check_match_release();
    check_assessment();
    check_fill();
    check_generation();
    const auto totals = check_coverage(
        "Virtual staff", suite.totals, virtual_staff_shape, reachable,
        // Two consecutive branches test the same equality flag, with
        // no intervening instruction capable of changing the condition.
        [](Word branch) { return branch != 0x104309c8 && branch != 0x10431164 && branch != 0x1043204c; });
    require(totals.entries == 15 && totals.reached == 2473, "Virtual staff coverage");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
