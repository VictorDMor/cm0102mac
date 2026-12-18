#pragma once
#include "frame.hpp"

namespace cm::aot::linked_text::rendering {
// On the wrapping path the game protects spaces before a question mark
// in the source itself. The mutation survives a retry and the next render.
inline void protect_spaces(const Frame& f) {
    auto& c = f.c;
    f.length(0x1074bd70);
    Word i = c.r(3) - 1;
    c.set({{6, i}, {4, '|'}});
    for (;;) {
        c.compare(0, std::int32_t(i), 0);
        if (std::int32_t(i) < 0) break;
        c.set(3, f.text());
        const auto current = c.i8(c.r(3) + i);
        c.set(0, Word(current));
        c.compare(0, current, '?');
        if (current == '?') {
            for (;;) {
                c.compare(0, std::int32_t(i), 0);
                if (!i) break;
                c.set(3, f.text());
                c.set(5, i - 1);
                const auto previous = c.i8(c.r(3) + i - 1);
                c.set(0, Word(previous));
                c.compare(0, previous, ' ');
                if (previous != ' ') break;
                c.put8(c.r(3) + i - 1, '|');
                c.set(6, --i);
            }
        }
        c.set(6, --i);
    }
}

struct Wrapper {
    const Frame& f;
    guest::Cpu& c;
    rules::Span area;
    rules::LineCursor cursor{};

    void publish_line() const {
        c.set({{26, 0}, {25, cursor.row}, {20, cursor.row * Frame::stride}});
    }
    void newline() {
        const auto line = f.line(cursor.row);
        c.set({{3, line}, {0, ' '}});
        c.put8(line + cursor.length, ' ');
        c.set({{0, 0}, {26, cursor.length + 1}, {27, rules::no_space}});
        c.put8(line + cursor.length + 1, 0);
        cursor.new_line();
        publish_line();
    }
    void overrun(Word line) {
        const auto space = cursor.space;
        const auto split = cursor.overflow();
        c.compare(0, std::int32_t(space), -1);
        if (space != rules::no_space) {
            c.set({{0, split.keep}, {3, 0}, {27, rules::no_space}, {4, split.retry}});
            c.put8(line + split.keep, 0);
            c.set(24, cursor.input);
        } else {
            c.set({{0, 0}, {24, cursor.input}});
            c.put8(line + split.keep, 0);
        }
        publish_line();
    }
    void character() {
        c.set(3, f.text());
        const auto ch = c.u8(c.r(3) + cursor.input);
        c.set({{3, ch}, {0, Word(std::int8_t(ch))}});
        c.compare(0, std::int8_t(ch), '\n');
        if (ch == '\n') return newline();

        const auto line = f.line(cursor.row);
        c.set({{21, line}, {0, 0}});
        c.put8(line + cursor.length, ch);
        c.set(26, ++cursor.length);
        c.set({{23, line + cursor.length}, {3, f.font}});
        c.put8(line + cursor.length, 0);
        c.set(4, line);
        f.measure(0x1074bea8);
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(area.width()));
        if (!area.fits(c.r(3))) return overrun(line);

        // Measurement can replace the source. Test the separator on
        // the current document, even though the line has its own copy.
        c.set(3, f.text());
        const auto measured = c.i8(c.r(3) + cursor.input);
        c.set(0, Word(measured));
        c.compare(0, measured, ' ');
        if (measured == ' ') {
            cursor.space = cursor.length - 1;
            c.set(27, cursor.space);
        }
    }

    Word run(Word available) {
        c.set(3, f.text());
        c.set({{25, 0}, {20, 0}, {26, 0}, {27, rules::no_space}});
        protect_spaces(f);
        c.set(24, 0);
        for (;;) {
            c.set(3, f.text());
            f.length(0x1074bf18);
            const auto end = std::int32_t(c.r(3));
            c.compare(0, std::int32_t(cursor.input), end);
            if (std::int32_t(cursor.input) >= end) break;
            c.compare(0, cursor.row, rules::max_rows);
            if (cursor.row != rules::max_rows) c.compare(0, cursor.length, rules::max_characters);
            if (cursor.full()) {
                f.alert({344, 0xc0, 0x78, 0x1074bdfc});
                break;
            }
            character();
            c.set(24, ++cursor.input);
        }
        c.set(0, cursor.length != 0);
        c.compare_logical(0, available, 0);
        c.set(27, cursor.count());
        return cursor.count();
    }
};

struct Paragraph {
    rules::Span area;
    Word count;
};

inline Paragraph wrap(const Frame& f, rules::Span area, Word available) {
    auto& c = f.c;
    c.set(29, 1);
    for (bool first = true;; first = false) {
        c.set(4, f.text());
        c.set({{3, f.font}, {27, 0}});
        f.measure(0x1074bd34);
        c.set({{4, area.width() - 1}, {22, area.width()}});
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(area.width()));
        if (area.fits(c.r(3))) {
            c.set(3, f.text());
            c.set(4, '\n');
            f.call.string<0x1077dd10>(0x1074bd50);
            if (!f.call.present(c.r(3))) {
                c.set(3, f.text());
                f.length(0x1074bf60);
                if (!f.call.present(c.r(3))) return {area, 0};
                c.set(4, f.text());
                c.set(3, f.lines);
                f.call.string<0x1077dbf0>(0x1074bf74);
                c.set(27, 1);
                return {area, 1};
            }
        }
        const auto count = Wrapper{f, c, area}.run(available);
        if (available) {
            c.compare(0, count, available);
            if (count > available) {
                c.set(0, first ? 1 : 2);
                c.compare(0, first ? 1 : 2, 1);
            }
        }
        if (!rules::Layout::retry(count, available, first)) return {area, count};
        area = area.beside_scrollbar();
        c.set({{29, 2}, {13, area.right}});
    }
}
} // namespace cm::aot::linked_text::rendering
