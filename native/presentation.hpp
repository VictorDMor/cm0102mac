#pragma once

namespace cm::aot {
struct GuiCanvas {
    int width = 800, height = 600;
    bool operator==(const GuiCanvas&) const = default;
    bool original() const { return width == 800 && height == 600; }
};
// Bounds also keep both the 16-bit game stride and the 32-bit window PixMap
// within QuickDraw's 14-bit row-byte field.
inline constexpr GuiCanvas bounded_gui_canvas(int width, int height) {
    return {width < 800 ? 800 : width > 3200 ? 3200 : width,
            height < 600 ? 600 : height > 1800 ? 1800 : height};
}
struct PresentationPoint { double x = 0, y = 0; };
// All rectangles use a downward Y axis and half-open right/bottom edges.
struct PresentationRect {
    double x = 0, y = 0, width = 0, height = 0;
    bool contains(PresentationPoint point) const;
};
struct PresentationLayout {
    PresentationRect logical, host;
    // 1 unless the usable area is smaller than the logical one, which is then shown reduced to fit it.
    double scale = 1;
    PresentationPoint to_host(PresentationPoint point) const;
    PresentationPoint to_logical(PresentationPoint point) const;
    PresentationRect to_host(PresentationRect rectangle) const;
};
// The game's logical rectangle in AppKit points. There is no user-chosen scale: the canvas follows the window in points
// (adaptive mode) or is the classic 800x600, and the display's backing scale only snaps the placement to device pixels.
// The logical rectangle keeps its place unless the usable area is too small for it; then it is reduced, centered, to fit.
PresentationLayout presentation_layout(PresentationRect logical, PresentationRect available, double backing);
}
