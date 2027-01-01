#include "compat/award_base/reputation.hpp"
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool award_base_reference(State&, std::uint32_t, bool);
void award_base_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape award_base_shape(Word);
}
namespace cm::checks::awards {
using namespace cm::checks::isolated;
namespace owner = cm::aot::award_base;
using guest::Cpu;
Suite<award_base_reference> suite("Award base");
constexpr Word object = fixture + 0x100, vtable = fixture + 0x200, titles = fixture + 0x300,
               competitions = fixture + 0x600, record = fixture + 0x900, player = fixture + 0xb00,
               staff = player + 0x100, club = fixture + 0xe00, board = fixture + 0x1100,
               clubs = fixture + 0x1200, transfer = fixture + 0x2000, shortlist = fixture + 0x3000,
               factors = fixture + 0x4000, missing = 0xf0000000;
std::mt19937 random(0x10435ba0);

auto input(Word root) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x6000);
    s->memory.map(stack - 0x800, 0x900);
    s->memory.map(toc - 0x8000, 0x8000);
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    c.set({{1, stack}, {2, toc}, {3, object}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x6208, vtable);
    c.put32(toc - 0x753c, titles);
    c.put32(toc - 0x7bbc, competitions);
    c.put32(titles, titles + 8);
    c.put32(competitions, competitions + 8);
    s->pc = root;
    s->budget = 100000;
    return s;
}

Word service(State& s, Word entry, unsigned i) {
    Cpu c(s);
    require(i == 1, "Single dependency");
    if (entry == 0x107735a0)
        require(c.r(3) == object && c.u32(object) == vtable, "Delete after installing the base table");
    else
        require(entry == 0x10363ca0 && c.r(3) == shortlist && c.r(4) == record && c.r(5) == 1,
                "Notify recruiting clubs after updating a player");
    return 0xfeed4500;
}

Change replace(Word when, Word field, Word value) {
    return [=](State& state, Effects& effects, Word at, unsigned) {
        if (effects.mutated || at != when) return;
        effects.mutated = true;
        Cpu(state).put32(field, value);
    };
}

void lifecycle() {
    for (Word index : {Word(-1), 0u, 4u, Word(-2)}) {
        auto s = input(0x10435ba0);
        Cpu c(*s);
        c.set({{4, 2}, {5, 7}, {6, 3}, {7, 0x30001000}, {8, 0x1234ffff}, {9, index}});
        c.put32(stack + 0x38, 0xff654301);
        c.put32(object + 4, 0x12345678);
        c.put32(object + 28, 0xdeadbeef);
        const auto result = suite.compare(*s, owner::construct, {.repeat_unobserved = true});
        Cpu out(*result);
        require(out.r(3) == object && out.u32(object) == vtable && out.u32(object + 4) == 0x12345678 &&
                    out.u32(object + 8) == titles + 8 + 3 * 104 &&
                    out.u32(object + 12) == (index == Word(-1) ? 0 : competitions + 8 + 108 * index) &&
                    out.u32(object + 16) == 2 && out.u32(object + 20) == 7 &&
                    out.u32(object + 24) == 0x1000ffff && out.u32(object + 28) == 0x01adbeef, "Common award header");
        if (!index) {
            suite.compare(*s, owner::construct, {.change = replace(competitions, competitions, object)});
            c.put32(toc - 0x7bbc, missing);
            suite.compare(*s, owner::construct, {.fault = true, .repeat_unobserved = true});
        }
    }
    for (Word flag : {Word(-1), 0u, 1u, 0x8000u, 0x10001u}) {
        auto s = input(0x10435c00);
        Cpu c(*s);
        c.set(4, flag);
        auto result = suite.compare(*s, owner::destroy, {.reply = service, .repeat_unobserved = true});
        require(Cpu(*result).r(3) == object, "Destructor retains the receiver");
        if (std::int16_t(flag) > 0) suite.compare(*s, owner::destroy, {.reply = service, .stop_at = 1});
        if (!flag) {
            suite.compare(*s, owner::destroy, {.change = replace(toc - 0x6208, toc - 0x6208, titles)});
            c.set(3, missing);
            suite.compare(*s, owner::destroy, {.fault = true, .repeat_unobserved = true});
        }
        c.set(3, 0);
        suite.compare(*s, owner::destroy, {.repeat_unobserved = true});
    }
    for (const auto& [entry, fn] : std::array<std::pair<Word, Rewrite>, 3>{{
             {0x10436050, owner::save}, {0x10436060, owner::update}, {0x10436070, owner::describe}}}) {
        for (Word arg : {0u, missing, object}) {
            auto s = input(entry);
            Cpu(*s).set(3, arg);
            const auto out = suite.compare(*s, fn, {.repeat_unobserved = true});
            require(s->registers == out->registers, "The empty virtual method changes no registers");
        }
    }
}

#include "changes.hpp"

void report() {
    for (auto& [entry, stats] : suite.totals) {
        const bool calls = entry == 0x10435c00 || entry == 0x10435c50;
        require(entry >= 0x10436050 || (stats.faults && stats.changed), "Mutation and fault controls");
        require(stats.result_control && (!calls || (stats.call_control && stats.interrupted)), "Dependency controls");
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    const auto observed = check_coverage("Award base", suite.totals, award_base_shape);
    require(observed == CoverageTotals{6, 298, 298, 30, 60, 2}, "Award coverage changed");
}
} // namespace cm::checks::awards

int main() try {
    using namespace cm::checks::awards;
    lifecycle();
    changes();
    boundaries();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
