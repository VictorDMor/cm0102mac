#include "compat/team_award/selection.hpp"
#include "compat/team_award/description.hpp"
#include "compat/team_award/publication.hpp"
#include "compat/team_award/archive.hpp"
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool team_award_reference(State&, std::uint32_t, bool);
void team_award_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape team_award_shape(Word);
}
namespace cm::checks::teams {
using namespace cm::checks::isolated;
namespace owner = cm::aot::team_award;
using guest::Cpu;
Suite<team_award_reference> suite("TEAM_AWARD.CPP");
constexpr Word award = fixture + 0x100, stream = fixture + 0x1000,
               vtable = fixture + 0x1100, pool = fixture + 0x1200, running = fixture + 0x1800,
               message = fixture + 0x1900, title = fixture + 0x1b00, description = fixture + 0x1c00;
std::mt19937 random(0x1044a5d0);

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
    c.put32(toc - 0x61b4, vtable);
    c.put32(toc - 0x49fc, pool);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x79e0, description);
    c.put32(toc - 0x79dc, title);
    c.put8(running, 1);
    c.put32(toc - 0x4a00, pool + 256);
    c.put_f32(pool + 256, -1.75f);
    c.put8(award + 0x298, 3);
    return s;
}

Change replace(Word when, Word field, Word value) {
    return [=](State& s, Effects& effects, Word at, unsigned) {
        if (at != when || effects.mutated) return;
        effects.mutated = true;
        Cpu(s).put32(field, value);
    };
}

#include "team.hpp"
#include "selection.hpp"
#include "archive.hpp"
#include "publication.hpp"
#include "description.hpp"
#include "boundaries.hpp"

void report() {
    for (auto& [entry, stats] : suite.totals) {
        const bool leaf = stats.continuations.empty();
        require(stats.faults && stats.changed && (leaf || stats.interrupted), hex_address(entry) + " boundary checks");
        require(stats.result_control && (leaf || stats.call_control), hex_address(entry) + " controls");
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    const auto observed = check_coverage("TEAM_AWARD.CPP", suite.totals, team_award_shape);
    require(observed == CoverageTotals{15, 1686, 1686, 76, 152, 168}, "Team award coverage changed");
}
} // namespace cm::checks::teams

int main() try {
    using namespace cm::checks::teams;
    team();
    nominations();
    lifetime();
    archives();
    histories();
    registrations();
    stories();
    descriptions();
    boundaries();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
