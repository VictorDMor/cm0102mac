#pragma once
// The saved-game browser (Load, Save and Delete of a saved career): a list of the
// saves, most recently saved first, and a panel with the selected save's summary.
// It replaces the classic dialog's grids when New Screens is on; the dialog's
// state, its name buffer, confirmations and file actions stay the original's.
#include "file_screens.hpp"
#include "screen_layout.hpp"
#include "ui_kit.hpp"
#include <string>

namespace cm::aot::file_screens {
using guest::Frame;
// The action code of a row cell: the handler copies the row's save name into the
// dialog's name buffer, as the classic row's click does.
inline constexpr std::int32_t saved_game_pick_action = 30301;

// Where the browser's parts go on a canvas, in logical pixels (Victor's plan, 2026-12-10). One dialog, centred in the
// content area and at most 1400 wide: the name field (Save) and a status line under it (Save: new or which save it
// replaces; Delete: what goes), then the list with its header row and the selected save's details beside it, both from
// the header's top to the content's bottom, and Cancel and the primary button as the kit's button row, right-aligned to
// the dialog in the footer band. Narrow canvases (the classic 800x600 among them) stack the details under a list of three
// or four saves, two table rows a save.
// The bit of a fill colour the presenter draws translucent (native_drawing_view.mm); 15-bit colours leave it clear.
inline constexpr std::uint32_t translucent_fill = 0x8000;
struct SavedGameGeometry {
    bool compact = false;
    int lines_per_save = 1;         // table rows one save takes in the list
    ScreenRect dialog{}, label{}, field{}, status{}, header{}, list{}, panel{}, buttons{};
    int row_height = 0, visible_rows = 0;     // list table rows, a whole number of saves
    int detail_row_height = 0, detail_rows = 0, detail_label = 0;
};
inline SavedGameGeometry saved_game_geometry(GuiCanvas canvas, int line_height, bool name_field, bool status_line) {
    SavedGameGeometry g;
    const ScreenLayout shell{canvas};
    const auto content = shell.content();
    const auto footer = shell.footer();
    constexpr int cap = 1400, gap = 16, field_height = 32, status_height = 22, label_width = 90;
    g.compact = content.width() < 900;
    g.lines_per_save = g.compact ? 2 : 1;
    const int width = std::min(cap, content.width());
    g.dialog = {content.left + (content.width() - width) / 2, content.top, 0, content.bottom};
    g.dialog.right = g.dialog.left + width;
    const auto& d = g.dialog;
    g.row_height = g.compact ? std::max(24, line_height + 4) : std::max(30, line_height + 10);
    const int list_right = g.compact ? d.right : d.left + std::max(520, d.width() * 60 / 100);
    int top = d.top;
    if (name_field) {
        g.label = {d.left, top, d.left + label_width, top + field_height};
        g.field = {g.label.right + 8, top, list_right, top + field_height};
        top = g.field.bottom + 4;
    }
    if (status_line) {
        g.status = {name_field ? g.field.left : d.left, top, list_right, top + status_height};
        top = g.status.bottom;
    }
    if (name_field || status_line) top += g.compact ? 6 : 12;
    g.header = {d.left, top, list_right, top + g.row_height};
    if (g.compact) {
        const int saves = name_field ? 3 : 4;
        g.list = {d.left, g.header.bottom, d.right, g.header.bottom + saves * 2 * g.row_height + 4};
        g.panel = {d.left, g.list.bottom + 6, d.right, d.bottom};
        g.detail_row_height = std::max(20, line_height + 2);
    } else {
        g.list = {d.left, g.header.bottom, list_right, d.bottom};
        g.panel = {list_right + gap, g.header.top, d.right, d.bottom};
        g.detail_row_height = std::max(30, line_height + 10);
    }
    g.detail_label = g.compact ? 120 : 150;
    g.buttons = ui::buttons({d.left, footer.top, d.right, footer.bottom}, {2, 0, 0}).trailing;
    const int rows = std::max(1, (g.list.height() - 4) / g.row_height);
    g.visible_rows = std::max(g.lines_per_save, std::min(30, rows) / g.lines_per_save * g.lines_per_save);
    g.detail_rows = std::max(1, (g.panel.bottom - g.panel.top - 16) / g.detail_row_height);
    return g;
}
// The name the Save dialog proposes (New Screens): the managed club's name (or "Unemployed", in the game's language),
// a hyphen and the game date as YYYYMMDD, at most 30 characters, without the characters a Mac file name refuses.
// Empty when the game has no human manager to name it after.
std::string default_save_name(Cpu&);
// The file name of an original path ("Folder:Career.sav" -> "Career"), at most 30 characters; empty when it has none.
std::string career_file_name(std::string_view path, std::string_view extension);
// Save opened with the browser (call after the dialog's values are stored): the name buffer takes the career's own save
// name (its last load or save, career_save_path) or, for a career never saved, default_save_name, in place of the
// original's fixed word. Nothing else changes; Load, Delete and New Screens Off keep the original's.
// Reads guest memory only (no guest call), so the opener's registers and stack stay the original's.
void propose_save_name(Cpu&, std::uint32_t name_buffer, std::uint32_t mode, std::uint32_t extension);

// Whether the dialog being built is the saved-career chooser this browser replaces:
// New Screens on, a running platform, and the gate of the classic chooser's layout.
bool saved_game_browser(Cpu&);

// What the classic builder holds when it reaches its first grid.
struct SavedGameBrowserInput {
    std::uint32_t screens, label, pool, folder, extension, filter, name_buffer;
};
// Builds the browser in place of the classic grids and records the host-side
// state the pick handler reads (the names the rows stand for).
void build_saved_game_browser(Cpu&, const Frame&, const SavedGameBrowserInput&);
// The name a row cell stands for, copied into `scratch` (31 bytes at least);
// zero when `control` is not one of the browser's current row cells.
std::uint32_t saved_game_pick_name(Cpu&, std::uint32_t control, std::uint32_t scratch);
}
