#pragma once
#include "schedules.hpp"

namespace cm::engine::training::edit {

// The extra object participates in construction and destruction, but it
// is never part of the manager's ten personal schedules.
inline constexpr unsigned constructed_slots = personal_schedules + 1;

template <class Draft> constexpr void open(Draft& draft) {
    draft.load_players();
    for (unsigned i = 0; i < personal_schedules; ++i) draft.load_plan(i);
    draft.load_coaches();
    draft.reset_selection();
}

// The edit flags describe unsaved work to the screen. Applying the draft
// still writes every schedule, every occupied row and the whole coach grid.
template <class Draft> constexpr void apply(Draft& draft) {
    for (unsigned i = 0; i < personal_schedules; ++i) draft.save_plan(i);
    for (unsigned i = 0; i < places; ++i)
        if (const auto player = draft.player(i)) draft.assign(i, player);
    draft.save_coaches();
}

// Even an empty place can be the first match. A later duplicate is left alone.
template <class Rows, class Player> constexpr bool reassign(Rows& rows, Player player, std::uint8_t group) {
    for (unsigned i = 0; i < places; ++i) {
        if (rows.player(i) != player) continue;
        rows.assign(i, group);
        return true;
    }
    return false;
}

enum class FileAction { load, save };

template <FileAction Action, class Draft> constexpr bool transfer(Draft& draft) {
    if (!draft.transfer()) return false;
    if constexpr (Action == FileAction::load) draft.mark_selection_changed();
    draft.remember_file();
    return true;
}

} // namespace cm::engine::training::edit
