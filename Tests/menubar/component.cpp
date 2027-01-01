#include "compat/menubar/storage.hpp"
#include "compat/menubar/lists.hpp"
#include "compat/menubar/managers.hpp"
#include "compat/menubar/competitions.hpp"
#include "compat/menubar/chat.hpp"
#include "compat/menubar/chat_action.hpp"
#include "compat/menubar/shortcut.hpp"
#include "compat/menubar/action.hpp"
#include "compat/replay/session_ui.hpp"
#include "compat/menubar/sidebar.hpp"
#include "support/isolated_coverage.hpp"
#include <filesystem>
#include <fstream>
#include <random>
#include <unistd.h>

namespace cm::aot {
bool menubar_reference(State&, std::uint32_t, bool);
void menubar_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape menubar_shape(Word);
}
namespace cm::checks::menubar {
namespace owner = cm::aot::menubar;
using namespace cm::checks::isolated;
using guest::Cpu;
std::mt19937 random(0x102a1070);
Suite<menubar_reference> suite("Menu bar");
#include "input.hpp"
#include "storage.hpp"
#include "lists.hpp"
#include "managers.hpp"
#include "competitions.hpp"
#include "chat.hpp"
#include "chat_action.hpp"
#include "shortcut.hpp"
#include "action.hpp"
#include "status.hpp"
#include "advance.hpp"
#include "answers.hpp"
#include "navigation.hpp"
#include "sidebar.hpp"
#include "host.hpp"
void report() {
    for (const auto& [entry, metrics] : suite.totals) {
        const bool calls = !menubar_shape(entry).calls.empty();
        require(metrics.result_control && metrics.variants && metrics.call_control == calls &&
                metrics.interrupted == metrics.continuations.size() && metrics.changed && metrics.faults,
                "Checks missing " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << metrics.returned << " sites " << metrics.sites.size()
                  << " calls " << metrics.continuations.size() << " stops " << metrics.interrupted << " faults "
                  << metrics.faults << " live " << metrics.changed << '\n';
    }
    const auto coverage = check_coverage("Menu bar", suite.totals, menubar_shape, reachable, [](Word pc) {
        // 0x102a6124 has just branched away on the same equality flag.
        // At 0x102a85d0 the ten-bit competition ID cannot be negative.
        return pc != 0x102a6128 && pc != 0x102a85d0;
    });
    require(coverage == CoverageTotals{15, 10017, 10017, 631, 1260, 730}, "Menu coverage drift");
    for (Word entry : owner::entries) require(suite.totals.contains(entry), "Untested menu entry");
}
} // namespace cm::checks::menubar

int main() try {
    using namespace cm::checks::menubar;
    storage::check();
    lists::check();
    managers::check();
    competition::check();
    chat::check();
    conversation::check();
    shortcuts::check();
    actions::check();
    status::check();
    advance::check();
    answers::check();
    navigation::check();
    sidebar::check();
    host::check();
    report();
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
