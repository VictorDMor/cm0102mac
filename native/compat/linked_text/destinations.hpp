#pragma once
#include "controls.hpp"
#include <optional>

namespace cm::aot::linked_text::rendering {
struct Destinations {
    const Frame& f;
    guest::Cpu& c;
    const Controls& controls;

    // Both lengths and the source base are live. Advance one character
    // past the start of a match so overlapping labels are still found.
    std::optional<rules::Occurrence> find(Link link, Word& start) const {
        c.set(3, f.text());
        f.length(0x1074c0c4);
        const auto length = c.r(3);
        c.set({{21, length}, {3, link.at}});
        f.length(0x1074c0d0);
        const Word limit = start + c.r(3) - 1;
        c.set(0, limit);
        c.compare_logical(0, limit, length);
        if (limit > length) return {};
        c.set(0, f.text());
        c.set({{4, link.at}, {3, c.r(0) + start}});
        f.call.string<0x1077dda0>(0x1074c0f0);
        if (!f.call.present(c.r(3))) return {};
        c.set(0, f.text());
        const Word offset = c.r(3) - c.r(0);
        c.set({{25, offset}, {3, link.at}});
        f.length(0x1074c108);
        const rules::Occurrence match(offset, c.r(3));
        start = offset + 1;
        c.set({{24, match.last.offset}, {28, 0}, {29, 0}, {26, start},
               {22, match.first.row}, {21, match.last.row}, {23, 0}});
        return match;
    }

    // Publish the signed comparisons in order. A later measuring call
    // observes which comparison ended the search on the previous line.
    template <Word Column, Word Row>
    bool locate(rules::Endpoint& point, Word line, Word start, Word length) const {
        const auto index = point.offset;
        c.compare(0, std::int32_t(index), std::int32_t(start));
        if (std::int32_t(index) < std::int32_t(start)) return false;
        c.set(0, start + length);
        c.compare(0, std::int32_t(index), std::int32_t(start + length));
        if (!rules::contains(index, start, length)) return false;
        c.compare(0, std::int32_t(point.row), -1);
        if (!point.resolve(line, start, length)) return false;
        c.set({{Row, point.row}, {Column, point.offset}});
        return true;
    }

    // Convert inclusive character positions to pixel edges by measuring
    // the prefix before the first character and through the last one.
    std::optional<Hit> positions(rules::Occurrence match, Word count) const {
        auto& [first, last] = match;
        Word start = 0;
        for (Word line = 0;; ++line) {
            c.compare(0, line, count);
            if (line >= count) break;
            c.set(3, f.line(line));
            f.length(0x1074c134);
            const auto length = c.r(3);
            locate<25, 22>(first, line, start, length);
            if (locate<24, 21>(last, line, start, length)) break;
            start += length;
            c.set({{23, start}, {29, (line + 1) * Frame::stride}, {28, line + 1}});
        }
        c.compare(0, std::int32_t(first.row), -1);
        if (!first.found()) {
            f.alert({540, 0xa0, 0x70, 0x1074c1b4});
            return {};
        }
        c.set({{0, first.row * Frame::stride}, {3, f.prefix()}, {4, f.line(first.row)}});
        f.call.string<0x1077dbf0>(0x1074c20c);
        c.set({{0, 0}, {3, f.font}});
        c.put8(f.prefix() + first.offset, 0);
        c.set(4, f.prefix());
        f.measure(0x1074c220);
        c.set(23, first.row * 4);
        c.compare(0, std::int32_t(last.row), -1);
        c.set(0, c.u32(f.left_edges() + first.row * 4));
        const auto left = c.r(0) + c.r(3);
        c.set(25, left);
        if (!last.found()) {
            f.alert({553, 0x80, 0x68, 0x1074c24c});
            return {};
        }
        c.set({{0, last.row * Frame::stride}, {3, f.prefix()}, {4, f.line(last.row)}});
        f.call.string<0x1077dbf0>(0x1074c2a4);
        c.set({{0, last.offset + 1}, {3, 0}});
        c.put8(f.prefix() + last.offset + 1, 0);
        c.set({{3, f.font}, {4, f.prefix()}});
        f.measure(0x1074c2bc);
        c.set(0, last.row * 4);
        c.compare(0, first.row, last.row);
        const auto origin = c.u32(f.left_edges() + last.row * 4);
        const auto right = origin + c.r(3);
        c.set({{24, origin}, {28, right}});
        return Hit{first.row, last.row, left, origin, right};
    }

    void highlight(Link link, Hit hit) const {
        using Part = Controls::Part;
        const Word first = hit.first_row, last = hit.last_row;
        if (first == last) {
            if (controls.visible(first)) controls.link(link, Part::single, first, hit);
            return;
        }
        if (controls.visible(first)) controls.link(link, Part::first, first, hit);
        c.set({{25, first + 1}, {22, last - 1}, {23, (first + 1) * 4}});
        for (auto i = first + 1;; ++i) {
            c.compare(0, std::int32_t(i), std::int32_t(last - 1));
            if (std::int32_t(i) > std::int32_t(last - 1)) break;
            if (controls.visible(i)) controls.link(link, Part::middle, i, hit);
            c.set({{23, (i + 1) * 4}, {25, i + 1}});
        }
        if (controls.visible(last)) controls.link(link, Part::last, last, hit);
    }
    void run(Word count) const {
        c.set(3, c.u32(f.document.links()));
        if (!f.call.present(c.r(3))) return;
        const record_list::List links{c.r(3)};
        c.set(0, c.u32(links.first()));
        c.set({{14, f.prefix()}, {13, f.left_edges()}});
        c.put32(links.current(), c.r(0));
        while (const Link link{f.call.next(f.document, 20, 0x1074c50c)}) {
            Word start = 0;
            c.set(26, start);
            while (const auto match = find(link, start)) {
                const auto hit = positions(*match, count);
                if (!hit) break;
                highlight(link, *hit);
            }
        }
    }
};
} // namespace cm::aot::linked_text::rendering
