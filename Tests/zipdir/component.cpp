#include "fixture.hpp"
#include "support/isolated_coverage.hpp"

namespace cm::checks::isolated {
Shape zipdir_shape(Word root);
}
namespace cm::aot {
void zipdir_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot

int main() try {
    using namespace cm::checks::zip;
    check_directory();
    check_read();
    check_write();
    check_position();
    check_close();
    check_open();
    check_catalog();
    check_names();
    check_transfer();
    const auto result = check_coverage("Archive", suite.totals, zipdir_shape);
    require(result == CoverageTotals{14, 1385, 1385, 109, 218, 128}, "Incomplete ZIPDIR coverage");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
