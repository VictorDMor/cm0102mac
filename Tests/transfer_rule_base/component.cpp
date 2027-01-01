#include "compat/transfer_rule_base/calendar.hpp"
#include "compat/transfer_rule_base/registration.hpp"
#include "compat/transfer_rule_base/availability.hpp"
#include "compat/transfer_rule_base/news.hpp"
#include "support/transfer_rules.hpp"

namespace cm::aot {
bool transfer_rule_base_reference(State&, std::uint32_t, bool);
void transfer_rule_base_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape transfer_rule_base_shape(Word);
}
namespace cm::checks::transfer_rules {
namespace owner = cm::aot::transfer_rule_base;
Checks<transfer_rule_base_reference> suite("Transfer rule base");
std::mt19937 random(0x105c4120);

void lifetime() {
    auto s = input(0x105c4120, random);
    Cpu c(*s);
    const Word retained = c.u8(object + 8);
    for (const auto& [nation, continent] : {std::pair{0, -1}, {2, 0}, {-1, 0}, {-5, 1}, {-1, -1}}) {
        c.set({{4, 0x123}, {5, Word(nation)}, {6, Word(continent)}});
        auto result = suite.runCase(*s, owner::construct);
        Cpu out(*result);
        const Word location = nation >= 0 ? nations + 296 * nation : 0;
        const Word area = nation >= 0 ? continents + 200 * (nation % 3) :
                          continent >= 0 ? continents + 200 * continent : 0;
        require(out.r(3) == object && out.u32(object) == table && !out.u32(object + 4) &&
                out.u8(object + 8) == retained && out.u8(object + 9) == 0x23 &&
                out.u32(object + 12) == location && out.u32(object + 16) == area &&
                out.u8(object + 20) == (location ? 1 : area ? 2 : 4) &&
                out.u8(object + 21) == 50 && out.u8(object + 22) == 30 && !out.u8(object + 23), "Rule record");
    }
    c.set(5, 1);
    auto changed = suite.compare(*s, owner::construct, {.on_write = replace(object + 12, object + 12, nations)});
    require(Cpu(*changed).u32(object + 16) == continents, "Reread the stored nation");
    c.put32(cells, missing);
    suite.compare(*s, owner::construct, {.fault = true});

    auto source = input(0x105c41c0, random);
    Cpu del(*source);
    const auto release = [](State& state, Word entry, unsigned i) {
        Cpu c(state);
        require(c.u32(object) == table, "Restore the shared table before releasing storage");
        if (entry == 0x10775170) require(i == 1 && c.r(3) == windows, "Release windows first");
        else require(entry == 0x107735a0 && c.r(3) == object && i == (c.u32(object + 4) ? 2u : 1u),
                     "Release the object last");
        c.put32(marked + i * 4, c.r(3));
        return 7;
    };
    for (Word dates : {0u, windows}) for (Word mode : {0u, 1u, 0xffffu, 0x10001u, 0x8000u}) {
        del.put32(object + 4, dates);
        del.set(4, mode);
        auto result = suite.runCase(*source, owner::destroy, release);
        Cpu out(*result);
        require(out.r(3) == object && out.u32(marked + (dates ? 8 : 4)) ==
                (std::int16_t(mode) > 0 ? object : 0), "Signed deletion mode");
    }
    suite.compare(*source, owner::destroy, {.reply = release, .change = replace(stack + 8, stack - 4, 3)});
    del.set(3, 0);
    suite.runCase(*source, owner::destroy);
    del.set(3, missing);
    suite.compare(*source, owner::destroy, {.fault = true});
}

#include "calendar.hpp"
#include "registration.hpp"
#include "news.hpp"
#include "availability.hpp"

void report() {
    for (const auto& [entry, metrics] : suite.totals) {
        const bool calls = !transfer_rule_base_shape(entry).calls.empty();
        require(metrics.result_control && metrics.variants && metrics.call_control == calls &&
                metrics.interrupted == metrics.continuations.size() && metrics.changed && metrics.faults,
                "Checks missing " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << metrics.returned << " sites " << metrics.sites.size()
                  << " calls " << metrics.continuations.size() << " stops " << metrics.interrupted << " faults "
                  << metrics.faults << " live " << metrics.changed << '\n';
    }
    // These two beq instructions have just fallen through an identical
    // beq without modifying CR0. Their taken edges are impossible.
    check_coverage("Transfer rule base", suite.totals, transfer_rule_base_shape, reachable,
                   [](Word pc) { return pc != 0x105c4350 && pc != 0x105c4464; });
}
} // namespace cm::checks::transfer_rules

int main() try {
    using namespace cm::checks::transfer_rules;
    lifetime();
    monthBounds();
    query(0x105c4a70, owner::inWindow);
    query(0x105c4d10, owner::findWindow);
    query(0x105c5030, owner::daysLeft);
    quotas::registration();
    quotas::proposals();
    availability();
    notices::announce();
    notices::describe();
    report();
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
