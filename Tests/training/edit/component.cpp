#include "fixture.hpp"
#include "support/isolated_coverage.hpp"

namespace cm::checks::isolated {
Shape training_edit_session_shape(Word root);
}
namespace cm::aot {
void training_edit_session_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot

int main() try {
    using namespace cm::checks::edit;
    check_session();
    check_roster();
    check_files();
    check_plans();
    const auto result = check_coverage("Training edit session", suite.totals, training_edit_session_shape);
    require(result == CoverageTotals{12, 517, 517, 17, 34, 33}, "incomplete edit session coverage");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
