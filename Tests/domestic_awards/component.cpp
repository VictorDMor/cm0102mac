#include "compat/domestic_awards/constructor.hpp"
#include "compat/domestic_awards/register.hpp"
#include "compat/domestic_awards/recent.hpp"
#include "compat/domestic_awards/month.hpp"
#include "compat/domestic_awards/publish.hpp"
#include "compat/domestic_awards/ranked_publication.hpp"
#include "compat/domestic_awards/national.hpp"
#include "compat/domestic_awards/variants.hpp"
#include <bit>
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool domestic_awards_reference(State&, std::uint32_t, bool);
void domestic_awards_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape domestic_awards_shape(Word);
}

namespace cm::checks::domestic {
using namespace cm::checks::isolated;
namespace owner = cm::aot::domestic_awards;
using guest::Cpu;
Suite<domestic_awards_reference> suite("Domestic awards");
constexpr Word group = fixture + 0x100, awards = fixture + 0x300, nation = fixture + 0x600,
               candidate = fixture + 0x800, competition = fixture + 0x900, file = fixture + 0xa00,
               missing = 0xf0000000, output = fixture + 0xc00;
std::mt19937 random(0x10435880);

auto input(Word root) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x4000);
    s->memory.map(stack - 0x200, 0x300);
    s->memory.map(toc - 0x8000, 0x8000);
    s->pc = root;
    s->budget = 100000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    c.set({{1, stack}, {2, toc}, {3, group}, {4, candidate}, {5, file}});
    c.set_lr(return_sentinel);
    c.put32(group + 4, awards);
    c.put32(group + 16, nation);
    c.put32(candidate + 12, competition);
    c.put32(candidate + 20, competition);
    c.put32(competition, 14);
    c.put32(output, 0);
    return s;
}

Change replace(Word when, Word field, Word value) {
    return [=](State& state, Effects& effects, Word at, unsigned) {
        if (effects.mutated || at != when) return;
        effects.mutated = true;
        Cpu(state).put32(field, value);
    };
}

#include "recent.hpp"
#include "constructor.hpp"
#include "registration.hpp"
#include "month.hpp"
#include "publish.hpp"

void report() {
    for (const auto& [entry, stats] : suite.totals) {
        require(stats.result_control, "Result mutation " + hex_address(entry));
        if (entry != 0x10435b90)
            require(stats.changed && stats.faults && stats.interrupted && stats.call_control, "Checks " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    check_coverage("Domestic awards", suite.totals, domestic_awards_shape);
}
} // namespace cm::checks::domestic

int main(int argc, char** argv) try {
    using namespace cm::checks::domestic;
    if (argc == 2 && std::string_view(argv[1]) == "--croatia") {
        auto list = std::to_array(owner::croatiaAwards);
        for (auto& spec : list)
            if (spec.competition == -0x6a44) spec.competition = croatia_second::national_division_slot;
        registration(0x106ae940, owner::registerCroatia, 6, 6, std::span(list).first(6));
        daily(0x106aed10, owner::publishCroatia, 4);
        return 0;
    }
    require(argc == 1, "Unexpected option");
    recentChecks();
    constructorChecks();
    registrationChecks();
    monthChecks();
    publishChecks();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
