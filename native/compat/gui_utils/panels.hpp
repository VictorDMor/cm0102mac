#pragma once
#include "call.hpp"
#include "compat/linked_text/writer.hpp"

namespace cm::aot::gui_utils {
struct Panel {
    Word left, right, rows, font, color, table;
    // A short unbroken line is centered. Wrapped text starts in row zero.
    // Measurement uses the source string even if a document owns a copy.
    void render(Call& call, linked_text::Document document, Word textCell, bool temporary) const {
        auto& c = call.cpu;
        c.set({{3, font}, {4, c.u32(textCell)}});
        call.owned<try_modern_graph_carbon>(0x1076d1e0, temporary ? 0x1074a43c : 0x1074a598);
        const auto width = std::int32_t(right - left - 9);
        c.set(4, right - left);
        c.compare(0, std::int32_t(c.r(3)), width);
        bool center = false;
        if (std::int32_t(c.r(3)) <= width) {
            c.set({{3, c.u32(textCell)}, {4, 10}});
            call.string<0x1077dd10>(temporary ? 0x1074a458 : 0x1074a5b4);
            c.compare_logical(0, c.r(3), 0);
            center = c.r(3) == 0;
        }
        const Word cursor = call.local(0x48);
        c.put32(cursor, center ? Word(std::int32_t(rows - 1) / 2) : 0);
        call.arguments({center ? 0u : Word(std::uint8_t(rows))});
        c.set({{3, document.at}, {4, table}, {5, left + 5}, {6, right - 5}, {7, cursor},
               {8, font}, {9, color}, {10, Word(center)}});
        const Word back = temporary ? (center ? 0x1074a4a0 : 0x1074a4d8) : (center ? 0x1074a5fc : 0x1074a634);
        linked_text::invoke_member(call, 0x1074bcd0, back);
    }
};

inline void textPanel(State& s, SemanticDependencyDispatch* port) {
    Call call(s, 0x1074a350, port);
    auto& c = call.cpu;
    call.save<22>();
    const Word display = c.toc(-0x7bb0), left = c.r(3), top = c.r(4), right = c.r(5), bottom = c.r(6);
    const Word style = c.r(7), fill = c.r(8), rows = c.r(9), font = c.r(10);
    c.set({{22, top}, {23, bottom}, {24, style}, {25, fill}, {26, display}, {27, left}, {28, right},
           {29, rows}, {30, font}, {4, 0}});
    call.push(0x80);
    const Word color = c.u16(call.local(0xba)), source = call.local(0xbc);
    const linked_text::Document document{call.local(0x4c)};
    c.set({{31, color}, {3, document.at}});
    linked_text::invoke_member(call, 0x1074b6e0, 0x1074a394);
    call.arguments({0, style, fill, ~Word{}});
    c.set({{4, left}, {5, top}, {6, right}, {7, bottom}, {8, 1}, {9, 0}, {10, std::uint8_t(rows)}});
    const Word table = call.table(display, 0x1074a3dc);
    c.set({{26, table}, {4, c.u32(source)}});
    c.compare_logical(0, c.r(4), 0);
    const bool empty = c.r(4) == 0;
    if (!empty) {
        linked_text::Writer writer(call, document);
        writer.assign(c.r(4), 0x1074a408);
        // Variadic triples: a label, its destination kind and id. Only the
        // label is present in the terminating triple.
        Word link = call.local(0xc0);
        for (;;) {
            const Word label = c.u32(link);
            c.set({{25, link}, {4, label}});
            c.compare_logical(0, label, 0);
            if (!label) break;
            const linked_text::Destination target{c.u32(link + 4), c.u32(link + 8)};
            link += 12;
            c.set(25, link);
            writer.link(label, target, 0x1074a424);
        }
        Panel{left, right, rows, font, color, table}.render(call, document, source, true);
    }
    c.set({{3, document.at}, {4, ~Word{}}});
    linked_text::invoke_member(call, 0x1074b7c0, empty ? 0x1074a3f8 : 0x1074a4e4);
    call.finish<22>(0x80, 1);
}

inline void documentPanel(State& s, SemanticDependencyDispatch* port) {
    Call call(s, 0x1074a500, port);
    auto& c = call.cpu;
    call.save<25>();
    const Word left = c.r(3), top = c.r(4), right = c.r(5), bottom = c.r(6), rows = c.r(9), font = c.r(10);
    const Word display = c.toc(-0x7bb0);
    call.push(0x70);
    const Word color = c.u16(call.local(0xaa));
    const linked_text::Document document{c.u32(call.local(0xac))};
    call.arguments({0, c.r(7), c.r(8), ~Word{}});
    c.set({{26, left}, {27, right}, {28, rows}, {29, font}, {30, color}, {31, document.at},
           {4, left}, {5, top}, {6, right}, {7, bottom}, {8, 1}, {9, 0}, {10, std::uint8_t(rows)}});
    const Word table = call.table(display, 0x1074a578);
    c.set(25, table);
    c.compare_logical(0, document.at, 0);
    if (document.at) Panel{left, right, rows, font, color, table}.render(call, document, document.text(), false);
    call.finish<25>(0x70, 1);
}
} // namespace cm::aot::gui_utils
