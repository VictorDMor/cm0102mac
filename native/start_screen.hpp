#pragma once
// The start screen (Preparar Jogo) with New Screens on (Victor's plan, 2026-12-10): a hero column with the two
// primary choices (Iniciar Novo Jogo, Retomar Jogo Gravado) and, when a save exists, a Continue card that loads the
// newest save in one click; beside it the other choices in two columns under three section labels (Play, Manage,
// Extras), the competition editor's button among them. The disabled Atrás/Seguinte footer is hidden.
//
// The original builder (0x10334550) still builds every choice; layout_startup (startup_layout.cpp) places them from
// `geometry`, and start_screen_after_build adds the labels and the card. Continue drives the original flow: its click
// reaches the original handler as a click on Retomar Jogo Gravado (`remap_click`), the Load dialog opens with the save's
// name in its buffer (`continue_load`), and at its first event boundary the platform presses its Load button
// (`continue_boundary`). Replays, checks and recorded sessions never see the card (host additions are suspended).
#include "aot_runtime.hpp"
#include "screen_layout.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include "guest_abi.hpp"

namespace cm::aot::start_screen {
// The original choices by their action (control +8), in the builder's order.
enum Choice : unsigned { new_game = 1, quick_start = 2, resume = 3, erase = 4, network = 5, options = 6, hall_of_fame = 7,
                         credits = 8, web_sites = 9 };
// The right column's buttons, in reading order: Play (quick start, network), Manage (delete, the editor, options),
// Extras (hall of fame, credits, web sites). `editor_slot` is the host's competition editor button.
inline constexpr std::array<unsigned, 8> secondary{quick_start, network, erase, 0, options, hall_of_fame, credits, web_sites};
inline constexpr unsigned editor_slot = 3;

struct Geometry {
    ScreenRect area{};                       // the whole composition, centred in the content area
    ScreenRect continue_card{}, new_game{}, resume{};   // the hero column; continue_card is empty without a save
    std::array<ScreenRect, 3> labels{};      // Play, Manage, Extras
    std::array<ScreenRect, 8> buttons{};     // by `secondary`
};
Geometry geometry(GuiCanvas, bool continue_card);
// Where a choice goes (by its action); empty for an unknown one.
ScreenRect choice_box(const Geometry&, unsigned action);
// A choice by its cell in the builder's 2-column grid (control +0x20, +0x24): the action it has when enabled. The
// builder gives a disabled choice action 0, so the layout places choices by cell. 0 for an unknown cell.
unsigned choice_at(int column, int row);

// The newest save in the game's save folder (the folder the start screen's Load dialog lists). Calls a guest routine:
// the caller holds a GuiGuestScope.
struct Newest {
    std::string name;                        // MacRoman, the name the Load dialog loads
    std::filesystem::path path;
};
std::optional<Newest> newest_save(State&);

// After the start screen's builder and layout (screen_manager_monitor): the section labels and the Continue card.
void start_screen_after_build(State&, std::uint32_t builder);
// A click on the start screen (handler 0x10334940): the control the original handler should receive instead (Retomar
// for the Continue card), or nothing.
std::optional<std::int16_t> remap_click(State&, std::uint32_t handler, std::int16_t control);
// The Load dialog opening (file_screens_browser.cpp): with a Continue pending, the save's name goes to its buffer.
void continue_load(guest::Cpu&, std::uint32_t name_buffer, std::uint32_t mode);
// The layout pass of a start screen (inside its GuiGuestScope): looks for the newest save; whether the Continue card
// will be shown. Nothing while host additions are suspended (replays, recorded sessions).
bool prepare_continue(State&);
// At an original event boundary (the platform's event poll), with the screen's handler: true once, when the Load dialog
// that Continue opened is waiting, so its Load button is pressed now. A Continue that reaches another screen is dropped.
bool continue_boundary(std::uint32_t handler);
}
