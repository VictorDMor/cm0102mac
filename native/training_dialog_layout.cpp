#include "form_layout.hpp"
#include "ui_kit_screen.hpp"
#include <array>

namespace cm::aot {
namespace {
// Both training dialogs use the same shell: grids 0..2 are the backdrop, the panel and the two-button footer, then the
// field grids on one pitch; any popup grids after them are placed by the original picker when they open. The pitch
// markings belong to the footer grid, each with an absolute rectangle that overrides its cell. The title is the only
// standalone control. The dialog spans the canvas (it has no career menu), on the kit's form without a toolbar.
struct TrainingShell {
    std::string_view name;
    ScreenRect title, pitch;
    unsigned field_grids;
    int cap, height;
};
bool bind_training(const GuestScreen& screen, const TrainingShell& shell) {
    const auto decline = [&](std::string_view reason, std::string_view slot) { ui::note_decline(shell.name, {reason, slot}); return false; };
    const auto footer = screen.grid(2);
    if (screen.rows(footer) != 1 || screen.columns(footer) != 2) return decline("missing", "footer");
    const std::array<ScreenRect, 1> kept{shell.title};
    if (const auto d = ui::bind_standalone(screen, kept)) { ui::note_decline(shell.name, d); return false; }
    return true;
}
void layout_training_dialog(State& s, const GuestScreen& screen, GuiCanvas canvas, const TrainingShell& shell,
                            ui::Stopwatch& stopwatch, auto&& weights) {
    auto& c = screen.c;
    const auto f = ui::form({.area = {24, 20, canvas.width - 24, canvas.height - 20}, .cap = shell.cap, .height = shell.height,
                             .toolbar = 0, .footer = {2, 0, 0}});
    if (const auto reason = ui::problem(f, canvas); !reason.empty()) return ui::note_decline(shell.name, {reason, "form"});

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    weights(commit);
    const unsigned controls = ui::control_count(screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto control = screen.control(i);
        const auto old = screen.rect(control + 0x10);
        const int owner = c.i16(control + 0x72);
        if (owner == -1 && old == shell.title) commit.move(control, f.title);
        else if (owner == 2 && !c.u32(control + 8) && old.left >= shell.pitch.left && old.right <= shell.pitch.right &&
                 old.top >= shell.pitch.top && old.bottom <= shell.pitch.bottom)
            commit.move(control, ui::map(old, shell.pitch, f.body));
    }
    commit.grid(screen.grid(0), {0, 0, canvas.width - 1, canvas.height - 1});
    commit.grid(screen.grid(1), f.panel);
    commit.button_row(2, f.row, controls);
    for (unsigned i = 0; i < shell.field_grids; ++i) commit.grid(screen.grid(3 + i), f.fields);
}
}

void layout_training_coaches(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    ui::Stopwatch stopwatch;
    const TrainingShell shell{"training coaches", {130, 150, 759, 195}, {140, 215, 749, 399}, 1, 1120, 400};
    const auto matrix = screen.grid(3);
    if (ui::grid_count(screen) != 4 || screen.columns(matrix) != 6 || screen.rows(matrix) != 6)
        return ui::note_decline(shell.name, {"missing", "matrix"});
    if (!bind_training(screen, shell)) return;
    layout_training_dialog(s, screen, canvas, shell, stopwatch, [&](const ui::Commit& commit) { commit.c.put8(matrix + 0xbb2, 14); });
}

void layout_training_schedule(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    ui::Stopwatch stopwatch;
    const TrainingShell shell{"training schedule", {170, 135, 719, 180}, {180, 200, 709, 414}, 3, 1000, 480};
    if (ui::grid_count(screen) < 6 || screen.columns(screen.grid(3)) != 4 || screen.columns(screen.grid(4)) != 5 ||
        screen.columns(screen.grid(5)) != 5) return ui::note_decline(shell.name, {"missing", "fields"});
    if (!bind_training(screen, shell)) return;
    // Align the editable name with the first intensity and give it the width of three intensity choices. All three grids
    // total 34 units.
    layout_training_dialog(s, screen, canvas, shell, stopwatch, [&](const ui::Commit& commit) {
        constexpr std::array<unsigned char, 4> weights{9, 1, 18, 6};
        for (unsigned i = 0; i < weights.size(); ++i) commit.c.put8(screen.grid(3) + 0xbb2 + i, weights[i]);
    });
}
}
