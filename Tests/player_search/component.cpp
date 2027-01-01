#include "compat/player_search/candidates.hpp"
#include "compat/player_search/history.hpp"
#include "compat/player_search/assignment.hpp"
#include "compat/player_search/archive.hpp"
#include "compat/player_search/destinations.hpp"
#include "compat/player_search/refresh.hpp"
#include "compat/player_search/draw.hpp"
#include "compat/player_search/club_value.hpp"
#include "compat/player_search/observations.hpp"
#include "compat/player_search/traits.hpp"
#include "compat/player_search/roster.hpp"
#include "compat/player_search/combined.hpp"
#include "compat/player_search/selection.hpp"
#include "compat/player_search/files.hpp"
#include "compat/player_search/load_file.hpp"
#include "compat/player_search/save_game.hpp"
#include "compat/player_search/schedule.hpp"
#include "compat/player_search/trim.hpp"
#include "compat/player_search/recommendation.hpp"
#include "compat/player_search/watch_match.hpp"
#include "compat/player_search/opposition.hpp"
#include "compat/player_search/trait_text.hpp"
#include "compat/player_search/opponent_players.hpp"
#include "compat/player_search/start_text.hpp"
#include "compat/player_search/progress_text.hpp"
#include "compat/player_search/player_text.hpp"
#include "support/isolated_coverage.hpp"
#include "transfer_manager_permissions.hpp"
#include <random>

namespace cm::aot {
bool player_search_reference(State&, std::uint32_t, bool);
void player_search_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape player_search_shape(Word);
}
namespace cm::checks::player_search {
namespace owner = cm::aot::player_search;
using namespace cm::checks::isolated;
using guest::Cpu;
std::mt19937 random(0x102eb700);
Suite<player_search_reference> suite("Player search");
#include "input.hpp"
#include "candidates.hpp"
#include "history.hpp"
#include "assignment.hpp"
#include "records.hpp"
#include "archive.hpp"
#include "destinations.hpp"
#include "results.hpp"
#include "draw.hpp"
#include "club_value.hpp"
#include "observations.hpp"
#include "traits.hpp"
#include "roster.hpp"
#include "combined.hpp"
#include "selection.hpp"
#include "files.hpp"
#include "reader.hpp"
#include "save_game.hpp"
#include "scheduling.hpp"
#include "gathering.hpp"
#include "recommendations.hpp"
#include "watching.hpp"
#include "daily.hpp"
#include "text_traits.hpp"
#include "opponent_text.hpp"
#include "news_text.hpp"
#include "progress_text.hpp"
#include "player_text.hpp"
void report() {
    for (const auto& [entry, metrics] : suite.totals) {
        const bool calls = !player_search_shape(entry).calls.empty();
        require(metrics.result_control && metrics.variants && metrics.call_control == calls &&
                metrics.interrupted == metrics.continuations.size() && metrics.changed && metrics.faults,
                "Checks missing " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << metrics.returned << " sites " << metrics.sites.size()
                  << " calls " << metrics.continuations.size() << " stops " << metrics.interrupted << " faults "
                  << metrics.faults << " live " << metrics.changed << '\n';
    }
    const auto coverage = check_coverage("Player search", suite.totals, player_search_shape, [](Word pc) {
        // The signed, wrapped tenfold product divided by 65535 lies in
        // [-32768, 32768]. It cannot need a second scaled correction.
        if (pc >= 0x102ec678 && pc < 0x102ec9e4) return false;
        // The merge walks precisely slots 0 through 9. A -1 selector
        // would load the default slot, but no iteration supplies it.
        if (pc == 0x102edd0c) return false;
        // First list limit = 20 + 2 * signed byte + signed halfword / 3.
        // It lies in [-11158,11196] and cannot require a wide sample.
        if (pc >= 0x102ef0fc && pc < 0x102ef1d0) return false;
        // The publicity draw uses 37 - signed halfword / 300, which
        // lies in [-72,146]. Its wide arm is unreachable.
        if (pc >= 0x102f6870 && pc < 0x102f6944) return false;
        // A potential rating of five was handled at 0x102fc9c8.
        // The repeated comparison cannot select another phrase.
        if (pc >= 0x102fca64 && pc < 0x102fcae8) return false;
        // None of the three text fragment counts can be negative.
        return pc != 0x102ffa20 && pc != 0x102ffaa8 && pc != 0x102ffb00;
    }, [](Word pc) {
        // Match history repeats the low byte test of the same argument
        // with no intervening register write after the earlier exit.
        // At most one choice precedes the first capped addition in
        // each list. The formatter counts are always 0, 1 or 2.
        // With strengths but no concerns, the preceding arm returns.
        return pc != 0x102f5284 && pc != 0x102ff6e8 && pc != 0x102ff948 &&
               pc != 0x102ffa28 && pc != 0x102ffab0 && pc != 0x102ffb08 && pc != 0x102ffbb4;
    }, [](Word pc) {
        // Removal runs only with count > 50 + the first draw. Even
        // with negative attributes the target cannot fall below -11107.
        // The report caps the highlight count at two, then checks
        // index < count before repeating the index < 2 test.
        return pc != 0x102ef25c && pc != 0x102f4a30;
    });
    require(coverage == CoverageTotals{73, 22318, 21956, 1654, 3256, 1837}, "Search coverage drift");
    for (Word entry : owner::entries) require(suite.totals.contains(entry), "Untested search entry");
}
} // namespace cm::checks::player_search

int main() try {
    using namespace cm::checks::player_search;
    candidates::check();
    history::check();
    assignment::check();
    records::check();
    archive::check();
    destinations::check();
    results::check();
    draw::check();
    club_value::check();
    observations::check();
    traits::check();
    roster::check();
    combined::check();
    selection::check();
    files::check();
    reader::check();
    save_game::check();
    scheduling::check();
    gathering::check();
    recommendations::check();
    watching::check();
    daily::check();
    text_traits::check();
    opponent_text::check();
    news_text::check();
    progress_text::check();
    player_text::check();
    report();
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
