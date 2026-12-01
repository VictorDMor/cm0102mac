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
PresentationLayout presentation_layout(PresentationRect logical, PresentationRect available, double backing) {
    if (!valid(logical) || !valid(available) || !std::isfinite(backing) || backing <= 0)
        throw std::invalid_argument("Invalid presentation geometry");
    // Snap the usable area inward to backing pixels: placement is aligned to device pixels, the size never changes by it.
    const auto right = std::floor((available.x + available.width) * backing) / backing;
    const auto bottom = std::floor((available.y + available.height) * backing) / backing;
    available.x = std::ceil(available.x * backing) / backing;
    available.y = std::ceil(available.y * backing) / backing;
    available.width = right - available.x; available.height = bottom - available.y;
    if (!valid(available)) throw std::invalid_argument("No usable presentation pixels");
    const bool fits = logical.width <= available.width && logical.height <= available.height;
    const auto scale = fits ? 1. : std::min(available.width / logical.width, available.height / logical.height);
    const auto width = logical.width * scale, height = logical.height * scale;
    auto x = logical.x, y = logical.y;
    if (!fits) {
        x = available.x + (available.width - width) / 2;
        y = available.y + (available.height - height) / 2;
    }
    x = std::clamp(std::round(x * backing) / backing, available.x, right - width);
    y = std::clamp(std::round(y * backing) / backing, available.y, bottom - height);
    return {logical, {x, y, width, height}, scale};
}
}
