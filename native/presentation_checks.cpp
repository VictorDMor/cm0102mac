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
}
int main() {
    try {
        const PresentationRect panel{500, 284, 800, 600}, desktop{0, 39, 1800, 1063};
        for (double backing : {1., 2.}) {
            // There is no user scale: a canvas that fits is shown at 1:1 in points, Retina or not.
            const auto original = presentation_layout(panel, desktop, backing);
            require(original.scale == 1 && original.host.width == 800 && original.host.height == 600,
                    "Retina doubled the scale or changed the source extent");
            point(original.to_host(PresentationPoint{500, 284}), 500, 284);
            point(original.to_logical({900, 584}), 900, 584);
            require(original.host.contains({500, 284}) && !original.host.contains({1300, 884}), "Half-open presentation edges changed");
            const auto overlay = original.to_host(PresentationRect{600, 384, 120, 80});
            require(overlay.x == 600 && overlay.y == 384 && overlay.width == 120 && overlay.height == 80,
                    "Overlay lost its relative position or size");
            // An adaptive canvas as large as the window in points (a 1512x982 MacBook window: 1512 x 890 usable under the
            // menu bar and title bar) is 1:1 too, and fills the usable area.
            const PresentationRect window{0, 0, 1512, 890}, usable{0, 39, 1512, 890};
            const auto adaptive = presentation_layout(window, usable, backing);
            require(adaptive.scale == 1 && adaptive.host.width == 1512 && adaptive.host.height == 890 && adaptive.host.y == 39,
                    "A canvas as large as the window is not shown 1:1");
            // A display smaller than the canvas reduces it to fit, centered, so it never becomes unreachable.
            const auto small = presentation_layout(panel, {-900, -700, 640, 480}, backing);
            require(small.scale == .8 && small.host.x == -900 && small.host.y == -700,
                    "Small negative-origin display left content unreachable");
            point(small.to_logical({-900, -700}), 500, 284);
            const auto wide = presentation_layout(panel, {-2000, 50, 1920, 1400}, backing);
            require(wide.scale == 1 && wide.host.x >= -2000 && wide.host.x + wide.host.width <= -80,
                    "A relocated panel exceeds its monitor");
            for (const auto& layout : {original, adaptive, small, wide})
                for (PresentationPoint p : {PresentationPoint{500, 284}, {1299, 883}, {900.25, 401.75}, {-10, -20}}) {
                    const auto roundtrip = layout.to_logical(layout.to_host(p));
                    point(roundtrip, p.x, p.y);
                }
        }
        bool rejected = false;
        try { (void)presentation_layout({0, 0, 800, 600}, {0, 0, 0, 0}, 2); }
        catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "Empty usable area accepted");
        std::cout << "Presentation at 1:1 in points, Retina independence, monitor recovery, overlays and roundtrips passed\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
