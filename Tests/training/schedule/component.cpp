#include "fixture.hpp"
#include "support/isolated_coverage.hpp"

namespace cm::checks::isolated {
Shape training_schedule_shape(Word root);
}

namespace cm::aot {
void training_schedule_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot

int main() try {
    using namespace cm::checks::schedule;
    check_presets();
    check_load();
    check_roster();
    check_text();
    check_storage();
    const auto result = check_coverage("Training schedule", suite.totals, training_schedule_shape);
    require(result == CoverageTotals{15, 866, 866, 55, 110, 85}, "incomplete schedule coverage");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
