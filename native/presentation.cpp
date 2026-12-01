#include "presentation.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace cm::aot {
namespace {
bool valid(PresentationRect r) {
    return std::isfinite(r.x) && std::isfinite(r.y) && std::isfinite(r.width) &&
        std::isfinite(r.height) && r.width > 0 && r.height > 0;
}
}
bool PresentationRect::contains(PresentationPoint p) const {
    return p.x >= x && p.y >= y && p.x < x + width && p.y < y + height;
}
PresentationPoint PresentationLayout::to_host(PresentationPoint p) const {
    return {host.x + (p.x - logical.x) * scale, host.y + (p.y - logical.y) * scale};
}
PresentationPoint PresentationLayout::to_logical(PresentationPoint p) const {
    return {logical.x + (p.x - host.x) / scale, logical.y + (p.y - host.y) / scale};
}
PresentationRect PresentationLayout::to_host(PresentationRect r) const {
    const auto p = to_host(PresentationPoint{r.x, r.y});
    return {p.x, p.y, r.width * scale, r.height * scale};
}
PresentationLayout presentation_fit(PresentationRect logical, PresentationRect view, double backing, bool enlarge) {
    if (!valid(logical) || !valid(view) || !std::isfinite(backing) || backing <= 0)
        throw std::invalid_argument("Invalid presentation geometry");
    const auto fit = std::min(view.width / logical.width, view.height / logical.height);
    const auto scale = fit >= 1 && !enlarge ? 1. : fit;
    const auto width = logical.width * scale, height = logical.height * scale;
    // Centred, with the offset inside the view snapped to device pixels (the view itself sits on whole points).
    const auto x = view.x + std::round((view.width - width) / 2 * backing) / backing;
    const auto y = view.y + std::round((view.height - height) / 2 * backing) / backing;
    return {logical, {x, y, width, height}, scale};
}
GuiCanvas view_canvas(double width, double height) {
    // A content size a hair under a whole point (Retina rounding) still counts as that point.
    const auto whole = [](double v) { return std::isfinite(v) && v > 0 ? int(std::min(std::floor(v + 1e-6), 1e5)) : 0; };
    return bounded_gui_canvas(whole(width), whole(height));
}
}
