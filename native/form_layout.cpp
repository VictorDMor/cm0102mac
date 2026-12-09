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
ReadingLayout reading_layout(ScreenRect available, ReadingMetrics metrics) {
    const std::array<FormTrack,7> tracks{{
        {metrics.minimum_list_height,1,metrics.maximum_list_height},{metrics.gap},
        {metrics.toolbar_height},{metrics.gap},{metrics.headline_height},{metrics.gap},
        {metrics.minimum_body_height,2}}};
    const auto boxes=form_tracks(available,tracks,false);
    return {boxes[0],boxes[2],boxes[4],boxes[6]};
}
}
