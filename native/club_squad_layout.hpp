#pragma once
#include "ui_kit.hpp"

// The club builder owns the players and the available commands. These are
// logical pixels only, shared by the controls and the table's backdrop.
namespace cm::aot::ui::squad {
inline constexpr unsigned position_filters = 5, max_filters = 8, max_menus = 4, max_fields = 8, detail_fields = 13;

struct Spec {
    std::array<unsigned, max_menus> menus{}; // view, lineup, optional debugging, team actions
    std::array<int, max_menus> menu_text{};
    int title_text{}, shortcut_text{};
    std::array<int, max_filters> filter_text{};
    unsigned filters{}, players{}, fields{};
    bool lineup{};
    std::array<int, detail_fields> detail_text{}, detail_weight{};
};
struct Plan {
    ScreenRect title{}, count{}, switch_view{}, lineup{}, header{}, list{};
    std::array<ScreenRect, max_menus> menus{};
    std::array<ScreenRect, max_filters> filters{};
    std::array<ScreenRect, detail_fields> fields{};
    unsigned rows{};
    bool fits{};
};
Plan arrange(GuiCanvas, const Spec&);
} // namespace cm::aot::ui::squad
