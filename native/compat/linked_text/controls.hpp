#pragma once
#include "frame.hpp"

namespace cm::aot::linked_text::rendering {
// A link starts partway through its first line and ends partway
// through its last. Intermediate rows take both edges from the table.
struct Hit {
    Word first_row, last_row;
    Word first_left, last_left, last_right;
};

// DISPLAY consumes GPRs and eleven caller words. In particular the row
// index and active table are read again for every control. A callback
// can change either before the next part of a multi-line link.
struct Controls {
    const Frame& f;
    guest::Cpu& c;
    void publish(Word index, Word back) const {
        c.put32(f.local(0x60), f.category);
        c.set(3, Word(c.i16(f.display + 0x2c58)));
        c.set(0, c.u32(f.row_cursor));
        c.set(3, c.r(3) * 0x2c0);
        c.set({{10, c.r(0) + index}, {0, c.r(3) + 0x24}});
        c.set(3, c.u32(f.display + c.r(0)));
        f.call.owned<try_modern_display>(0x10719740, back);
    }
    void row(Word index) const {
        c.set({{0, 1}, {3, f.right_edges()}});
        c.put32(f.local(0x38), 1);
        c.set({{11, 0}, {5, f.left_edges()}, {10, f.line(index)}});
        c.put32(f.local(0x3c), 0);
        c.set(4, 1);
        c.set(7, c.u32(f.right_edges() + index * 4));
        c.set(6, 0);
        c.put32(f.local(0x40), 0);
        c.set(8, 0);
        c.set(5, c.u32(f.left_edges() + index * 4));
        c.set(9, 0);
        c.put32(f.local(0x44), 1);
        c.set(0, c.u16(Frame::bytes + c.sp() + 0x32));
        c.put32(f.local(0x48), f.font);
        c.put32(f.local(0x4c), c.r(0));
        c.put32(f.local(0x50), c.r(10));
        c.put32(f.local(0x54), 0);
        c.put32(f.local(0x58), 0);
        c.put32(f.local(0x5c), 0);
        publish(index, 0x1074c084);
    }
    enum class Part { single, first, middle, last };
    void link(Link target, Part part, Word index, Hit hit) const {
        const bool full_right = part == Part::first || part == Part::middle;
        if (full_right) {
            c.set({{10, 1}, {part == Part::first ? 3u : 4u, part == Part::first ? f.right_edges() : f.left_edges()}});
            c.put32(f.local(0x38), 1);
            c.set(0, 0);
            if (part == Part::first) {
                c.set(7, c.u32(f.right_edges() + index * 4));
                c.set(5, hit.first_left);
            } else {
                c.set(3, f.right_edges());
                c.set(5, c.u32(f.left_edges() + index * 4));
            }
            c.put32(f.local(0x3c), 0);
            c.set(4, 2);
            if (part == Part::middle) c.set(7, c.u32(f.right_edges() + index * 4));
            c.set(6, 0);
            if (part == Part::first) c.set(8, 0);
        } else {
            c.set({{3, 1}, {0, 0}});
            c.put32(f.local(0x38), 1);
            const auto left = part == Part::single ? hit.first_left : hit.last_left;
            c.set({{5, left}, {7, hit.last_right}, {4, 2}});
            c.put32(f.local(0x3c), 0);
            c.set({{6, 0}, {8, 0}, {9, 0}});
        }
        c.put32(f.local(0x40), 0);
        if (part == Part::middle) c.set(8, 0);
        if (full_right) c.set(9, 0);
        c.put32(f.local(0x44), 1);
        c.put32(f.local(0x48), f.font);
        c.put32(f.local(0x4c), 0);
        c.put32(f.local(0x50), 0);
        c.put32(f.local(0x54), 0);
        c.set(0, c.u32(target.kind()));
        c.put32(f.local(0x58), c.r(0));
        c.set(0, c.u32(target.id()));
        c.put32(f.local(0x5c), c.r(0));
        static constexpr Word returns[]{0x1074c350, 0x1074c3d8, 0x1074c470, 0x1074c500};
        publish(index, returns[unsigned(part)]);
    }

    bool visible(Word index) const {
        c.compare(0, std::int32_t(index), 0);
        if (index) {
            c.set(0, f.layout.flags & 2);
            f.call.record(c.r(0));
        }
        return f.layout.visible(index);
    }
    void position(rules::Span area, Word index) const {
        const auto offset = index * 4;
        c.compare(0, f.layout.flags & 1, 0);
        if (!f.layout.center()) {
            c.set({{4, f.left_edges()}, {3, f.right_edges()}});
            c.put32(f.left_edges() + offset, area.left);
            c.put32(f.right_edges() + offset, area.right);
            return;
        }
        c.set({{3, f.font}, {4, f.line(index)}});
        f.measure(0x1074bfb8);
        const auto measured = c.r(3);
        const auto gap = area.width() - measured;
        c.set({{5, gap}, {6, f.left_edges()}, {4, f.right_edges()}});
        f.call.carry(gap + (gap >> 31), 1);
        c.set(0, area.centered(measured).left);
        c.put32(f.left_edges() + offset, c.r(0));
        c.set(5, c.u32(f.left_edges() + offset));
        c.set(0, measured + c.r(5) - 1);
        c.put32(f.right_edges() + offset, c.r(0));
    }
    void rows(rules::Span area, Word count) const {
        c.set({{24, Word(std::int16_t(f.layout.flags))}, {21, 0}, {23, 0}, {25, 0}, {20, f.layout.flags & 1}});
        for (Word i = 0;; ++i) {
            c.compare(0, i, count);
            if (i == count) break;
            position(area, i);
            if (visible(i)) row(i);
            c.set({{21, (i + 1) * Frame::stride}, {23, (i + 1) * 4}, {25, i + 1}});
        }
    }
};
} // namespace cm::aot::linked_text::rendering
