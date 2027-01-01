#include "compat/national_transfer_rules/calendar.hpp"
#include "compat/national_transfer_rules/quotas.hpp"
#include "compat/national_transfer_rules/contracts.hpp"
#include "compat/national_transfer_rules/counters.hpp"
#include "compat/national_transfer_rules/availability.hpp"
#include "compat/national_transfer_rules/registration.hpp"
#include "compat/national_transfer_rules/exchanges.hpp"
#include "compat/national_transfer_rules/news.hpp"
#include "compat/national_transfer_rules/description.hpp"
#include "compat/national_transfer_rules/domestic.hpp"
#include "compat/national_transfer_rules/loan_limits.hpp"
#include "support/transfer_rules.hpp"

namespace cm::aot {
bool national_transfer_rules_reference(State&, std::uint32_t, bool);
void national_transfer_rules_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape national_transfer_rules_shape(Word);
}
namespace cm::checks::transfer_rules {
namespace owner = cm::aot::national_transfer_rules;
Checks<national_transfer_rules_reference> suite("National transfer rules");
std::mt19937 random(0x105bd570);
#include "construction.hpp"
#include "calendar.hpp"
#include "quotas.hpp"
#include "contracts.hpp"
#include "counters.hpp"
#include "availability.hpp"
#include "registration.hpp"
#include "offers.hpp"
#include "exchanges.hpp"
#include "news.hpp"
#include "description.hpp"
#include "domestic.hpp"
#include "loans.hpp"
void report() {
    require(suite.totals.size() == owner::entries.size(), "National rule count");
    for (Word pc : owner::entries) require(suite.totals.contains(pc), "Unchecked entry " + hex_address(pc));
    for (const auto& [entry, metrics] : suite.totals) {
        const bool calls = !national_transfer_rules_shape(entry).calls.empty();
        const bool pure = entry == 0x106bd100 || entry == 0x106bd8e0 || entry == 0x106be630;
        require(metrics.result_control && metrics.variants && metrics.call_control == calls &&
                metrics.interrupted == metrics.continuations.size() && (pure ? !metrics.changed && !metrics.faults : metrics.changed && metrics.faults),
                "Checks missing " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << metrics.returned << " sites " << metrics.sites.size()
                  << " calls " << metrics.continuations.size() << " stops " << metrics.interrupted << " faults "
                  << metrics.faults << " live " << metrics.changed << '\n';
    }
    check_coverage("National transfer rules", suite.totals, national_transfer_rules_shape, reachable,
        [](Word pc) { switch (pc) {
            // Belgium reaches this second test only with a source club.
            case 0x105bded4:
            // The previous branch just excluded an empty squad slot.
            case 0x105c1f28: case 0x105c2cbc: case 0x105c2124: case 0x105c2234:
            case 0x105c2f5c: case 0x105c30dc: case 0x105c1728: return false;
            default: return true;
            } });
}
} // namespace cm::checks::transfer_rules

int main() try {
    using namespace cm::checks::transfer_rules;
    construction::check();
    calendars::check();
    quotas::check();
    contractsByCountry::check();
    counters::check();
    selection::check();
    registration::check();
    offers::check();
    swaps::check();
    notices::check();
    descriptions::check();
    domestic::check();
    loans::check();
    report();
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
