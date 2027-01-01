#pragma once
#include "options.hpp"

namespace cm::aot::menubar {
struct Sidebar : Options {
    using Options::Options;

    void build() {
        selectMode();
        background();
        if (mode(1)) home();
        else if (equal(c.r(0), 2)) {
            dateLine();
            continueButton();
            personal();
            categories();
            regions();
            extra();
            options();
        }
        else if (equal(c.r(0), 3)) match();
        timers();
    }
};
inline void buildSidebar(State& s, Port* port) {
    Sidebar f(s, 0x102a1070, port);
    auto& c = f.c;
    f.save<13>();
    f.load(29, -0x7bb0);
    c.set(15, c.r(3));
    f.load(23, -0x7bd4);
    c.set({{13, c.r(4)}, {14, f.directory() + 4}});
    f.load(24, -0x7bcc);
    f.load(31, -0x7420);
    c.set(21, f.directory() + 0x2c58);
    f.load(25, -0x7bc8);
    c.set(3, c.r(2) - 0x38e4);
    f.load(30, -0x740c);
    c.set(18, 0);
    f.load(26, -0x7bd0);
    f.load(27, -0x7bb8);
    f.load(28, -0x5150);
    f.push(400);
    c.set(17, c.u32(f.people() + f.selected()));
    f.build();
    f.finish<13>(400, c.r(3));
}
} // namespace cm::aot::menubar
