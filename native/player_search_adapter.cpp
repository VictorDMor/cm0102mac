#include "player_search_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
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

namespace cm::aot {
namespace player_search {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_PLAYER_SEARCH_ENTRY(address, function) function,
#include "compat/player_search/entries.inc"
#undef CM_PLAYER_SEARCH_ENTRY
});
} // namespace player_search
bool try_modern_player_search(State& s, std::uint32_t entry) {
    return compat::dispatch_family<player_search::entries, player_search::owners, player_search_diagnostics>(s, entry);
}
} // namespace cm::aot
