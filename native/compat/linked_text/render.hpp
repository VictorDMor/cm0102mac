#pragma once
#include "destinations.hpp"
#include "wrap.hpp"

namespace cm::aot::linked_text {
inline void render(State& s, SemanticDependencyDispatch* services) {
    using rendering::Frame;
    Call call(s, entry::render, services);
    auto& c = call.cpu;
    const Document document{c.r(3)};
    const rules::Span area{c.r(5), c.r(6)};
    call.save<13>();
    c.set(30, c.toc(slot::display));
    c.set(15, document.at);
    c.set(31, c.toc(slot::lines));
    c.set({{16, c.r(4)}, {14, area.left}, {13, area.right}, {17, c.r(7)}, {18, c.r(8)}, {19, c.r(10)}});
    call.push(Frame::bytes);
    const Frame f{call, c, document, c.r(30), c.r(31), c.r(16), c.r(17), c.r(18), {c.r(19)}};
    c.set(0, f.text());
    const Word available = c.u8(c.sp() + Frame::bytes + 0x3b);
    c.set(28, available);
    const bool populated = call.present(c.r(0));
    c.put16(c.sp() + Frame::bytes + 0x32, c.r(9));
    if (!populated) return call.finish<13>(Frame::bytes, 0);

    const auto [bounds, count] = rendering::wrap(f, area, available);
    c.compare(0, count, 0);
    if (count) {
        const rendering::Controls controls{f, c};
        controls.rows(bounds, count);
        rendering::Destinations{f, c, controls}.run(count);
        c.set(0, f.layout.flags & 2);
        call.record(c.r(0));
        const bool first_only = f.layout.first_only();
        if (first_only) c.compare(0, count, 1);
        const auto initial = c.u32(f.row_cursor);
        const auto last = f.layout.last_row(initial, count);
        c.set({{3, last + 1}, {0, last}});
        c.put32(f.row_cursor, last);
    }
    call.finish<13>(Frame::bytes, 1);
}
} // namespace cm::aot::linked_text
