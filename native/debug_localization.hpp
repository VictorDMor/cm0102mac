#pragma once
#include <cstdint>
#include <string_view>

namespace cm::aot {
struct State;
enum class DebugText { best_xi, add_goal, goal, on, off, recover_squad, extend_contract, cancel_sale, remove_sale_clause, debugging, recover_players, play_for_free, underdogs, underdogs_max, options, repeat_goal, red_cards, injuries, options_sidebar, extend_all_contracts, match_results, draw, lineup, best_u23, b_team, force_purchase,
    toggle_options, forced_clubs, add, remove, force_results, win, loss, yes, no, back, previous, next, all_draws, call_up, maximize_attributes, club_rule_pair_hint, force_staff_signing, recover_player, remove_unhappiness,
    group_squad, group_player, group_contracts, group_match, group_results, all_on, all_off, page,
    // After `page`: handled before the table lookups, so they never index the group words above.
    force_free_signing, move_player, move_to, picker_add_title, picker_nation, picker_continent, picker_search, picker_club,
    picker_reputation, picker_control, picker_human, picker_cpu, picker_current, picker_national, picker_select,
    picker_no_clubs, picker_no_match, picker_search_hint, picker_choose, picker_refused,
    // The squad shortcuts' transient messages (Command-H, Command-E).
    toast_players_recovered, toast_contracts_extended };
// Original language IDs and single-byte game text encoding; unknown IDs use English.
std::string_view debug_text(unsigned language, DebugText text);
std::string_view debug_text(const State&, DebugText text);
}
