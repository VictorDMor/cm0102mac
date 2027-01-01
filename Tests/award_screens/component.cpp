#include "compat/award_screens/history.hpp"
#include "compat/award_screens/team.hpp"
#include "compat/award_screens/actions.hpp"
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool award_screens_reference(State&, std::uint32_t, bool);
void award_screens_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape award_screens_shape(Word);
}
namespace cm::checks::award_ui {
using namespace cm::checks::isolated;
namespace owner = cm::aot::award_screens;
using guest::Cpu;
Suite<award_screens_reference> suite("Award screens");
std::mt19937 random(0x10000070);
constexpr Word manager = fixture, active = manager + 0x2c0,
               display = fixture + 0x100000, panel = display + 0xba864, button = panel + 0x17c,
               pending = manager + 0x25819e, stateFlag = fixture + 0x3300, pool = fixture + 0x3400,
               award = fixture + 0x4000, subject = fixture + 0x4100, shortlist = fixture + 0x4200,
               voter = fixture + 0x4300, person = fixture + 0x4400,
               awards = fixture + 0x5000, groups = fixture + 0x5100, category = fixture + 0x5200,
               list = fixture + 0x5300, marked = fixture + 0x5600, missing = 0xf0000000;

auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x9000);
    s->memory.map(panel & ~4095u, 0x2000);
    s->memory.map(pending & ~4095u, 0x1000);
    s->memory.map(stack - 0x2000, 0x2100);
    s->memory.map(toc - 0x8000, 0x8000);
    s->pc = entry;
    s->budget = 100000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    c.set({{1, stack}, {2, toc}, {3, 1}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x5a10, pool);
    c.put32(toc - 0x7bb0, manager);
    c.put32(toc - 0x7bac, stateFlag);
    c.put8(stateFlag, 1);
    c.put32(toc - 0x7ba8, fixture + 0x6000);
    c.put32(toc - 0x7bb4, awards - 4);
    c.put32(awards - 4, awards);
    c.put32(awards + 8, groups);
    c.put32(groups + 8, category);
    c.put32(category + 4, list);
    c.put32(list + 4, award);
    c.put32(award + 8, subject);
    c.put32(award + 16, 2);
    c.put32(award + 20, 1);
    c.put32(award + 36, shortlist);
    c.put16(manager + 0x2c58, 1);
    c.put32(active + 4, voter);
    c.put32(active + 0x24, display);
    c.put32(button + 0x48, award);
    for (Word slot : {0x5a14, 0x5a18, 0x5a20, 0x5a24}) c.put32(toc - slot, pool + slot);
    return s;
}

Change replace(Word when, Word field, Word value) {
    return [=](State& s, Effects& effects, Word at, unsigned) {
        if (!effects.mutated && at == when) {
            effects.mutated = true;
            Cpu(s).put32(field, value);
        }
    };
}

// Stop at each new call site once. Even repeated sites compare all
// calls, live arguments, writes and memory access order on return.
std::map<Word, std::set<Word>> stopped;
auto check(const State& source, Rewrite fn, const Reply& reply = {}) {
    std::vector<unsigned> interrupt;
    const auto record = [&](State& s, Word target, unsigned i) {
        if (stopped[source.pc].insert(Cpu(s).lr()).second) interrupt.push_back(i);
        require(bool(reply), "Unexpected call " + hex_address(target));
        return reply(s, target, i);
    };
    auto result = suite.compare(source, fn, {.reply = record, .mutation = true, .repeat_unobserved = true});
    for (unsigned i : interrupt) suite.compare(source, fn, {.reply = reply, .stop_at = i});
    return result;
}

#include "navigation.hpp"
#include "results.hpp"
#include "nominees.hpp"
#include "history.hpp"
#include "team.hpp"

void report() {
    for (const auto& [entry, stats] : suite.totals) {
        const bool calls = !award_screens_shape(entry).calls.empty();
        require(stats.result_control && stats.variants && stats.call_control == calls &&
                (!calls || (stats.changed && stats.faults && stats.interrupted == stats.continuations.size() + (entry == 0x10001500))),
                "Controls " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    // Command one without a control sets the pointer to zero and
    // faults on its very next instruction. It has no complete return.
    require(suite.totals.at(0x100020b0).reached.contains(0x10002150), "Missing control fault");
    check_coverage("Award screens", suite.totals, award_screens_shape, [](Word pc) { return pc != 0x10002150; });
}
} // namespace cm::checks::award_ui

int main() try {
    using namespace cm::checks::award_ui;
    callbacks();
    opening();
    events();
    monthly();
    annual();
    nominees();
    menu();
    history();
    teams();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
