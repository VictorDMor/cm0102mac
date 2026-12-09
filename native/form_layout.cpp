#include "form_layout.hpp"
#include "ui_kit.hpp"
#include <array>
#include <vector>

namespace cm::aot {
std::vector<ScreenRect> form_tracks(ScreenRect available, std::span<const FormTrack> tracks, bool horizontal) {
    std::vector<ScreenRect> result(tracks.size());
    ui::solve(available, tracks, horizontal, result);
    return result;
}
}
