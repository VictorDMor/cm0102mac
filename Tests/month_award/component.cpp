#include "compat/month_award/archive.hpp"
#include "compat/month_award/description.hpp"
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool month_award_reference(State&, std::uint32_t, bool);
void month_award_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape month_award_shape(Word);
}
namespace cm::checks::award {
using namespace cm::checks::isolated;
namespace owner = cm::aot::month_award;
using guest::Cpu;
Suite<month_award_reference> suite("MONTH_AWARD.CPP");
constexpr Word award = fixture + 0x100, second = fixture + 0x900, stream = fixture + 0x1000,
               vtable = fixture + 0x1100, pool = fixture + 0x1200, running = fixture + 0x1800,
               message = fixture + 0x1900, title = fixture + 0x1b00, description = fixture + 0x1c00;
std::mt19937 random(0x10442920);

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
    c.put32(toc - 0x61d4, vtable);
    c.put32(toc - 0x4a38, pool);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x79e0, description);
    c.put32(toc - 0x79dc, title);
    c.put8(running, 1);
    for (Word i = 0; i < 12; ++i) {
        const Word row = award + 0x20 + i * 12;
        c.put32(row, 3);
        c.put32(row + 4, 4);
        c.put8(row + 8, i);
        c.put8(row + 9, 0x57);
        c.put16(row + 10, 2001);
    }
    c.put8(award + 0xb0, 12);
    return s;
}

#include "calendar.hpp"
#include "archive.hpp"
#include "publication.hpp"
#include "description.hpp"

#include "boundaries.hpp"
void report() {
    for (auto& [entry, stats] : suite.totals) {
        const bool leaf = entry == 0x10442f70;
        require(stats.faults && stats.changed && (leaf || stats.interrupted), hex_address(entry) + " boundary checks");
        require(stats.result_control && (leaf || stats.call_control), hex_address(entry) + " controls");
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    const auto observed = check_coverage("MONTH_AWARD.CPP", suite.totals, month_award_shape);
    require(observed == CoverageTotals{9, 957, 957, 50, 100, 100}, "Monthly award coverage changed");
}
} // namespace cm::checks::award

int main() try {
    using namespace cm::checks::award;
    lifetime();
    rollover();
    archives();
    choice();
    registration();
    publication();
    descriptions();
    boundaries();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
