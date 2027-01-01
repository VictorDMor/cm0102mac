#pragma once
#include "destinations.hpp"
#include "match_debugging.hpp"

namespace cm::aot::menubar {
struct Action : Destinations {
    using Destinations::Destinations;
    Word run() {
        c.set(0, id());
        c.compare(0, id(), -1);
        allocate_frame(0x1620);
        c.set(3, c.i16(directory() + index));
        const Word offset = keep(3, c.r(3) * 704);
        const Word screen = keep(3, c.u32(c.r(18) + offset));
        if (equal(command(directory(), id(), screen), 0x424)) return -11;
        c.set(30, invoke<0x102aa3d0>(0x102a5558, {0}));
        record(current());
        if (auto value = process()) return *value;
        if (flag(keep(0, c.u8(directory() + 0x2c5f)))) {
            if (auto result = answers()) return *result;
        }
        return navigate();
    }
};

inline void action(State& s, Port* port) {
    if (dispatch_debugging_sidebar(s)) return;
    Action f(s, 0x102a54b0, port);
    f.save<13>();
    f.load(29, -0x7bb0);
    f.c.set(15, f.c.r(3));
    f.load(22, -0x7a6c);
    f.c.set(18, f.directory() + 36);
    f.load(13, -0x63d0);
    f.load(23, -0x63c8);
    f.c.set(21, f.directory() + Controls::index);
    f.load(14, -0x7be0);
    f.load(16, -0x7a74);
    f.load(24, -0x7b80);
    f.load(25, -0x7ac8);
    f.load(26, -0x7a54);
    f.load(27, -0x7bb8);
    f.load(28, -0x5150);
    f.save_link();
    f.finish<13>(0x1620, f.run());
}
} // namespace cm::aot::menubar
