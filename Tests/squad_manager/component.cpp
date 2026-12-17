#include "fixture.hpp"
#include "support/isolated_coverage.hpp"
namespace cm::checks::squads {
void check_archive();
}
namespace cm::checks::isolated {
Shape squad_manager_shape(Word);

// The zero count at 0x104aebf8 is tested again at 0x104aec34
// without a write to r25. The repeated nonzero arm cannot run.
constexpr bool instruction(Word at) {
    return at < 0x104aec38 || at >= 0x104aec6c;
}

constexpr bool taken(Word at) {
    // Each of these tests repeats a null check on its fallthrough,
    // with the same comparison flags.
    switch (at) {
    case 0x104ad060:
    case 0x104ad198:
    case 0x104ad20c:
    case 0x104ad978:
    case 0x104ae1fc:
    case 0x104ae858:
        return false;
    // The loop test at 0x104ae140 already required the signed
    // index to be less than three. No callback can intervene.
    case 0x104ae054:
        return false;
    default:
        return true;
    }
}
} // namespace cm::checks::isolated
namespace cm::aot {
void squad_manager_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot
int main() try {
    using namespace cm::checks::squads;
    check_storage();
    check_archive();
    check_numbers();
    check_individual();
    check_team();
    check_season();
    check_enrollment();
    check_notifications();
    check_captions();
    const auto totals = check_coverage("Squad manager", suite.totals, squad_manager_shape, instruction, taken);
    require(totals == CoverageTotals{16, 2349, 2336, 232, 456, 175}, "Squad manager coverage changed");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
