#include "cases.hpp"
#include "oracle.hpp"
#include "coverage.hpp"

namespace cm::aot {
void training_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot

int main() try {
    using namespace cm::checks::training;
    check_managers();
    check_player();
    check_progression();
    check_initialization();
    check_append();
    check_find();
    check_prune();
    check_developed();
    check_retraining();
    check_grids();
    check_assign();
    check_squad();
    check_club();
    check_adjustments();
    check_effects();
    check_aptitude();
    check_direction();
    check_coaching();
    check_staff();
    check_defaults();
    check_lifecycle();
    check_archive();
    check_draw();
    check_day();
    check_coverage();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
