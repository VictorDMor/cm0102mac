#include "compat/year_award/description.hpp"
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool year_award_reference(State&, std::uint32_t, bool);
void year_award_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape year_award_shape(Word);
}
namespace cm::checks::annual {
using namespace cm::checks::isolated;
namespace owner = cm::aot::year_award;
using guest::Cpu;
Suite<year_award_reference> suite("YEAR_AWARD.CPP");
constexpr Word award = fixture + 0x100, second = fixture + 0x900, stream = fixture + 0x1000,
               vtable = fixture + 0x1100, pool = fixture + 0x1200, running = fixture + 0x1800,
               message = fixture + 0x1900, title = fixture + 0x1b00, description = fixture + 0x1c00;
std::mt19937 random(0x1044cad0);

auto input(Word root) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x20000);
    s->memory.map(stack - 0x800, 0x900);
    s->memory.map(toc - 0x8000, 0x8000);
    s->pc = root;
    s->budget = 100000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    c.set({{1, stack}, {2, toc}, {3, award}, {4, stream}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x61a8, vtable);
    c.put32(toc - 0x49e8, pool);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x79e0, description);
    c.put32(toc - 0x79dc, title);
    c.put8(running, 1);
    c.put32(award + 0x28, 61);
    c.put32(award + 0x2c, 122);
    return s;
}

#include "archive.hpp"
#include "podium.hpp"
#include "publication.hpp"
#include "description.hpp"
#include "boundaries.hpp"

void report() {
    for (auto& [entry, stats] : suite.totals) {
        const bool empty = entry == 0x1044e210;
        require(empty || (stats.faults && stats.changed && stats.interrupted), hex_address(entry) + " boundary checks");
        require(stats.result_control && (empty || stats.call_control), hex_address(entry) + " controls");
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    const auto observed = check_coverage("YEAR_AWARD.CPP", suite.totals, year_award_shape);
    require(observed == CoverageTotals{9, 1472, 1472, 84, 168, 151}, "Annual award coverage changed");
}
} // namespace cm::checks::annual

int main() try {
    using namespace cm::checks::annual;
    lifetime();
    archives();
    placements();
    publication();
    descriptions();
    boundaries();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
