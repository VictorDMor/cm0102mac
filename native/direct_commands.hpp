#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cm::aot {
struct State;
// recover_players (Command-H) and extend_contracts (Command-E) are the squad screen's God Mode drop-down items run
// from the keyboard: Recover Players followed by Remove Unhappiness, and Extend All Contracts by 1 Year.
enum class DirectCommand : std::uint32_t { continue_game, save_game, load_game, open_game_options, back_or_cancel, best_xi,
                                           recover_players, extend_contracts, count };
constexpr auto direct_command_count = std::size_t(DirectCommand::count);
constexpr std::array<std::string_view, direct_command_count> direct_command_names{
    "continue_game", "save_game", "load_game", "open_game_options", "back_or_cancel", "best_xi",
    "recover_players", "extend_contracts"};
struct CommandContext {
    std::uint32_t root = 0, screen = 0, handler = 0;
    std::uint64_t identity = 0;
    std::array<std::int16_t, direct_command_count> actions{};
    std::array<std::int16_t, direct_command_count> controls = [] {
        std::array<std::int16_t, direct_command_count> values{};
        values.fill(-1);
        return values;
    }();
    std::string best_xi_title; // Localized squad menu label in the game's single-byte encoding.
    // The same for the two God Mode shortcuts; empty when the squad has no such drop-down item.
    std::string recover_players_title, extend_contracts_title;
    // The squad's God Mode button (left, top, right, bottom in canvas coordinates), where the shortcuts' message
    // is drawn beside it; unset when the button is not on the screen.
    std::optional<std::array<std::int32_t, 4>> god_mode_rect;
    bool ready = false;
    bool operator==(const CommandContext&) const = default;
};
// Read only the original active UI descriptor and control table, at its normal
// event boundary. No titles, coordinates, career data, or simulation fields.
CommandContext original_command_context(const State& state, std::uint16_t event_mask);
// The cheap part: readiness and which screen is active. The context for a
// screen hashes its whole control table (hundreds of controls).
struct CommandScreen {
    std::uint32_t root = 0, screen = 0, handler = 0;
    std::int16_t count = 0;
    bool operator==(const CommandScreen&) const = default;
};
std::optional<CommandScreen> original_command_screen(const State& state, std::uint16_t event_mask);
CommandContext original_command_context(const State& state, const CommandScreen& screen);
// The squad builder (append_best_xi_control) records the God Mode button's grid so the context can say where it is.
// Cleared at the start of each build; a screen that has none leaves it unset.
void note_squad_god_mode_grid(std::uint32_t screen, std::int32_t grid);
// Which shortcut activated the control the squad handler is dispatching: none for a click on the drop-down item.
// Consumed by the call (a later activation never inherits it).
enum class SquadShortcut { none, recover_players, extend_contracts };
SquadShortcut take_squad_shortcut(std::uint32_t screen, std::int16_t control_index);
// A newly accepted host command replaces the previously delivered key input.
// Call only after context/menu validation, before dispatching its original action.
void clear_previous_command_key(State& state);
// Activate the original preselected control input (107193cc), consumed and
// cleared by the original picker before its screen handler receives the index.
// Only currently enabled named controls are accepted; no pointer position.
bool deliver_original_command(State& state, const CommandContext& expected, DirectCommand command);
struct OriginalControl { std::int16_t index, action; std::uint32_t flags; };
// The live control table of the screen in `context`, in table order.
std::vector<OriginalControl> original_controls(const State& state, const CommandContext& context);
// A control's rectangle in its window (left, top, right, bottom), or none.
std::optional<std::array<std::int32_t, 4>> original_control_rect(const State& state, const CommandContext& context, std::int16_t index);
// Activate any enabled control of the current screen by table index, through
// the same original preselected input as a direct command.
// `popup_item`: the control must be an item of a closed pop-up (chosen as
// from its pop-up); otherwise such items are refused.
bool deliver_original_control(State& state, const CommandContext& expected, std::int16_t index, bool popup_item = false);
}
