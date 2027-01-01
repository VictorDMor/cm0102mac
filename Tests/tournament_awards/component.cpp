#include "compat/tournament_awards/registration.hpp"
#include "compat/tournament_awards/publication.hpp"
#include <bit>
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool tournament_awards_reference(State&, std::uint32_t, bool);
void tournament_awards_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape tournament_awards_shape(Word);
}
namespace cm::checks::tournaments {
using namespace cm::checks::isolated;
namespace owner = cm::aot::tournament_awards;
using guest::Cpu;
Suite<tournament_awards_reference> suite("Tournament awards");
constexpr Word group = fixture + 0x100, awards = fixture + 0x300, candidate = fixture + 0x800,
               file = fixture + 0xa00, missing = 0xf0000000, output = fixture + 0xc00,
               vtable = fixture + 0x1000, ready = fixture + 0x1200;
std::mt19937 random(0x1044c7d0);

auto input(Word root) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x4000);
    s->memory.map(stack - 0x200, 0x300);
    s->memory.map(toc - 0x8000, 0x8000);
    s->pc = root;
    s->budget = 100000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    c.set({{1, stack}, {2, toc}, {3, group}, {4, candidate}});
    c.set_lr(return_sentinel);
    c.put32(group + 4, awards);
    c.put32(group + 16, 0xbad);
    c.put32(group + 24, 11);
    c.put32(toc - 0x7bac, ready);
    c.put8(ready, 1);
    return s;
}

Change replace(Word when, Word field, Word value) {
    return [=](State& state, Effects& effects, Word at, unsigned) {
        if (effects.mutated || at != when) return;
        effects.mutated = true;
        Cpu(state).put32(field, value);
    };
}

#include "construction.hpp"
#include "publication.hpp"

void report() {
    require(suite.totals.size() == 9, "Three callback sets");
    for (const auto& [entry, stats] : suite.totals) {
        require(stats.result_control && stats.call_control && stats.changed && stats.faults && stats.interrupted,
                "Checks " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    check_coverage("Tournament awards", suite.totals, tournament_awards_shape);
}
} // namespace cm::checks::tournaments

int main() try {
    using namespace cm::checks::tournaments;
    construction();
    publication();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
