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
    // The game's logical rectangle, and where it is drawn on the host (AppKit points, downward Y).
    PresentationRect logical, host;
    double scale = 1;
    PresentationPoint to_host(PresentationPoint point) const;
    PresentationPoint to_logical(PresentationPoint point) const;
    PresentationRect to_host(PresentationRect rectangle) const;
};
// The one transform between the primary window's view and the game canvas, used for drawing and for input alike.
// The canvas is centred in the view. It is shown 1:1 when it fits; with `enlarge` (the classic 800x600 canvas of a legacy
// screen) it is scaled up, aspect kept, to the largest size that fits; a canvas larger than the view is reduced to fit.
// The rest of the view is letterbox: its points map outside the canvas. Placement snaps to device pixels.
PresentationLayout presentation_fit(PresentationRect logical, PresentationRect view, double backing, bool enlarge);
// An adaptive canvas is the view's size in whole points (never larger than the view), within the canvas bounds.
GuiCanvas view_canvas(double width, double height);
}
