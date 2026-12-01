#include "presentation.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace cm::aot;
namespace {
void require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
bool close(double a, double b) { return std::abs(a - b) < 1e-8; }
void point(PresentationPoint p, double x, double y) {
    require(close(p.x, x) && close(p.y, y), "Presentation point differs from expected geometry");
}
bool inside(const PresentationLayout& layout, PresentationPoint host) { return layout.logical.contains(layout.to_logical(host)); }
}
int main() {
    try {
        // The canvas keeps the original window's logical place (here 500,284); the view is the primary window's content.
        const PresentationRect classic{500, 284, 800, 600};
        for (double backing : {1., 2.}) {
            // An adaptive canvas as large as the view (a 1512x890 MacBook window) is drawn 1:1 and fills it.
            const PresentationRect view{0, 92, 1512, 890};
            const auto adaptive = presentation_fit({500, 284, 1512, 890}, view, backing, false);
            require(adaptive.scale == 1 && adaptive.host.x == 0 && adaptive.host.y == 92 && adaptive.host.width == 1512 &&
                    adaptive.host.height == 890, "A canvas as large as the view is not drawn 1:1 over it");
            point(adaptive.to_logical({0, 92}), 500, 284);
            // Between a window growing and the game's rebuild, the old smaller canvas stays 1:1, centred, letterboxed.
            const auto pending = presentation_fit(classic, view, backing, false);
            require(pending.scale == 1 && pending.host.x == 356 && pending.host.y == 92 + 145, "A smaller adaptive canvas was scaled");
            // A legacy screen's 800x600 canvas is scaled up to fit, aspect kept: 890/600 is the limit, non-integer.
            const auto legacy = presentation_fit(classic, view, backing, true);
            require(close(legacy.scale, 890. / 600) && close(legacy.host.height, 890) && legacy.host.y == 92 &&
                    close(legacy.host.width, 800 * 890. / 600), "Legacy canvas not scaled up to fit the view");
            require(close(legacy.host.x * backing, std::round(legacy.host.x * backing)), "Letterboxed placement not on a device pixel");
            // Letterbox points (left and right bars here) map outside the canvas; the drawn rectangle's edges inside.
            require(!inside(legacy, {1, 500}) && !inside(legacy, {1511, 500}) && !inside(legacy, {legacy.host.x - .5, 500}),
                    "A letterbox point maps into the canvas");
            require(inside(legacy, {legacy.host.x, legacy.host.y}) &&
                    inside(legacy, {legacy.host.x + legacy.host.width - 1e-3, legacy.host.y + legacy.host.height - 1e-3}),
                    "The drawn canvas edge maps outside the canvas");
            point(legacy.to_logical({legacy.host.x + legacy.host.width / 2, legacy.host.y + legacy.host.height / 2}), 900, 584);
            // A window shrunk below an adaptive canvas (rebuild pending) shows it reduced to fit, even without enlarge.
            const auto reduced = presentation_fit({500, 284, 1600, 1000}, {0, 0, 800, 600}, backing, false);
            require(reduced.scale == .5 && reduced.host.x == 0 && reduced.host.y == 50, "A larger canvas was not reduced to fit");
            // Fullscreen on a 1800x1130 display: the adaptive canvas is the whole screen, 1:1.
            const auto canvas = view_canvas(1800, 1130);
            require(canvas == GuiCanvas{1800, 1130}, "Full-screen view did not give a full-screen canvas");
            const auto fullscreen = presentation_fit({0, 0, double(canvas.width), double(canvas.height)}, {0, 0, 1800, 1130}, backing, false);
            require(fullscreen.scale == 1 && fullscreen.host.width == 1800 && fullscreen.host.height == 1130, "Full-screen canvas not 1:1");
            const auto legacy_full = presentation_fit(classic, {0, 0, 1800, 1130}, backing, true);
            require(close(legacy_full.scale, 1130. / 600) && close(legacy_full.host.y, 0), "Legacy screen not letterboxed in full screen");
            for (const auto& layout : {adaptive, pending, legacy, reduced, fullscreen, legacy_full})
                for (PresentationPoint p : {PresentationPoint{500, 284}, {1299, 883}, {900.25, 401.75}, {-10, -20}}) {
                    const auto roundtrip = layout.to_logical(layout.to_host(p));
                    point(roundtrip, p.x, p.y);
                    const auto back = layout.to_host(layout.to_logical(p));
                    point(back, p.x, p.y);
                }
        }
        // The canvas never exceeds the view (a Retina half point does not round up) and stays within its bounds.
        require(view_canvas(1512.5, 890.9999999) == GuiCanvas{1512, 891} && view_canvas(1512.4, 889.5) == GuiCanvas{1512, 889},
                "View canvas rounding exceeds the view");
        require(view_canvas(640, 480) == GuiCanvas{800, 600} && view_canvas(5000, 3000) == GuiCanvas{3200, 1800} &&
                view_canvas(NAN, -1) == GuiCanvas{800, 600}, "View canvas left its bounds");
        bool rejected = false;
        try { (void)presentation_fit({0, 0, 800, 600}, {0, 0, 0, 0}, 2, true); }
        catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "Empty view accepted");
        std::cout << "Fit transform: 1:1, enlarge, reduce, letterbox, full screen, pixel snapping and roundtrips passed\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
