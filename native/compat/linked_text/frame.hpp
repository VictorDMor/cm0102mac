#pragma once
#include "call.hpp"
#include "display_adapter.hpp"
#include "graph_carbon_adapter.hpp"

namespace cm::aot::linked_text::rendering {
// The display and line workspace are borrowed once. Text and destination
// lists are owned by the document and can change across callbacks.
struct Frame {
    Call& call;
    guest::Cpu& c;
    Document document;
    Word display, lines, category, row_cursor, font;
    rules::Layout layout;
    static constexpr Word bytes = 0x4c0;

    Word text() const { return c.u32(document.text()); }
    Word local(Word offset) const { return c.sp() + offset; }
    static constexpr Word stride = rules::max_characters + 1;
    Word line(Word i) const { return lines + stride * i; }
    Word left_edges() const { return local(0x1a8); }
    Word right_edges() const { return local(0xe0); }
    Word prefix() const { return local(0x270); }
    void length(Word back) const { call.string<0x1077dbd0>(back); }
    void measure(Word back) const { call.owned<try_modern_graph_carbon>(0x1076d1e0, back); }

    // Unlike the document setters, rendering reloads the source and
    // message globals for each stage. A returning dialog stops the game
    // but still lets the caller finish the current group of rows.
    void alert(compat::AlertSite site) const {
        c.set(3, c.toc(slot::text));
        c.set({{6, local(site.name)}, {7, local(site.extension)}, {4, 0}, {5, 0}});
        call.owned<try_modern_assertion>(0x10739890, site.split_return);
        call.external(0x10768810, site.split_return + 4);
        c.set(4, c.toc(slot::text));
        c.set(5, c.r(3));
        c.set(3, c.toc(slot::message));
        c.set({{6, local(site.name)}, {4, c.r(4) + 0xe}, {7, local(site.extension)}, {8, site.line}});
        call.format(site.split_return + 0x24);
        c.set(3, c.toc(slot::text));
        c.set(5, 0);
        c.set(4, c.toc(slot::message));
        c.set(3, c.r(3) + 0x1b);
        call.external(0x10769b60, site.split_return + 0x38);
        c.set(3, c.toc(slot::running));
        c.set(0, 0);
        c.put8(c.r(3), 0);
    }
};
} // namespace cm::aot::linked_text::rendering
