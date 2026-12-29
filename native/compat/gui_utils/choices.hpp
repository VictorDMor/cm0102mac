#pragma once
#include "call.hpp"
#include "compat/runtime/source_alert.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "engine/gui_utils/layout.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::gui_utils {
namespace layout = cm::engine::gui_utils;

struct Choice {
    static constexpr Word bytes = 0xd4;
    Word at;
    Word font(Cpu& c, Word fallback) const {
        const auto value = c.i16(at);
        c.compare(0, value, -1);
        return value == -1 ? fallback : Word(value);
    }
    Word inkSlot() const { return at + 2; }
    Word actionSlot() const { return at + 0xcc; }
    Word ink(Cpu& c) const { return c.u16(inkSlot()); }
    Word label() const { return at + 4; }
    Word action(Cpu& c) const { return c.u32(actionSlot()); }
    Word id(Cpu& c) const { return c.u32(at + 0xd0); }
    void copyTo(Cpu& c, Word dest) const {
        c.put16(dest, c.u16(at));
        c.put16(dest + 2, c.u16(at + 2));
        // The 200-byte caption is transferred two words at a time.
        for (Word pos = 4; pos < 0xcc; pos += 8) {
            const Word first = c.u32(at + pos), second = c.u32(at + pos + 4);
            c.put32(dest + pos, first);
            c.put32(dest + pos + 4, second);
        }
        c.put32(dest + 0xcc, action(c));
        c.put32(dest + 0xd0, id(c));
    }
};

struct Choices : Call {
    using Call::Call;
    template<Word Entry> void storage(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    Word allocate(Word count, bool grid, Word destructor) {
        const unsigned flag = grid ? 25 : 13, saved = grid ? 16 : 23;
        cpu.set(flag, 0);
        cpu.set(3, 16 + count * Choice::bytes);
        storage<0x107735f0>(grid ? 0x1074a714 : 0x1074ac3c);
        cpu.set(saved, cpu.r(3));
        record(cpu.r(3));
        if (cpu.r(3)) {
            cpu.set(flag, 1);
            cpu.set({{4, cpu.toc(-0x7a58)}, {5, grid ? cpu.toc(-0x7a5c) : destructor},
                     {6, Choice::bytes}, {7, count}});
            storage<0x10773150>(grid ? 0x1074a734 : 0x1074ac5c);
            cpu.set(saved, cpu.r(3));
        }
        return cpu.r(3);
    }
    void release(Word array, Word destructor, Word back) {
        cpu.set({{3, array}, {4, destructor}});
        storage<0x107734a0>(back);
    }
    void cell(Word display, Word back) {
        const Word index = Word(cpu.i16(display + 0x2c58));
        cpu.set(3, cpu.u32(display + 0x2c0 * index + 0x24));
        owned<try_modern_display>(0x10719740, back);
    }

    // Exchange the entire choice, then move its selection bit with it.
    Word alphabetize(Word array, Word count, Word mask) {
        cpu.set({{26, 0}, {28, count - 1}, {24, 0}});
        for (Word i = 0; i < count - 1; ++i) {
            const Word first = array + i * Choice::bytes;
            cpu.set(25, first);
            for (Word j = i + 1; j < count; ++j) {
                const Word second = array + j * Choice::bytes;
                cpu.set({{23, j * Choice::bytes}, {27, j}, {29, second}, {3, first + 4}, {4, second + 4}});
                string<0x1077dc90>(0x1074a7e0);
                cpu.compare(0, std::int32_t(cpu.r(3)), 0);
                if (std::int32_t(cpu.r(3)) <= 0) continue;
                cpu.set({{3, first}, {4, second}, {5, Choice::bytes}});
                owned<try_modern_utils>(0x10745e00, 0x1074a7f8);
                cpu.set(5, mask & layout::choiceBit(i));
                mask = layout::exchangeSelection(mask, i, j);
                cpu.set(21, mask);
            }
            cpu.set({{23, count * Choice::bytes}, {27, count}, {24, (i + 1) * Choice::bytes}, {26, i + 1}});
        }
        cpu.compare(0, std::int32_t(count - 1), std::int32_t(count - 1));
        return mask;
    }
};

inline void choiceGrid(State& s, SemanticDependencyDispatch* port) {
    Choices call(s, 0x1074a650, port);
    auto& c = call.cpu;
    call.save<13>();
    const Word left = c.r(3), right = c.r(5), columnArg = c.r(7), font = c.r(9), count = c.r(10);
    const Word display = c.toc(-0x7bb0), source = c.toc(-0x3e28), message = c.toc(-0x7ba8), theme = c.toc(-0x7bdc);
    c.set({{13, theme}, {14, display}, {15, columnArg}, {17, left}, {18, right}, {19, font},
           {20, count}, {25, source}, {26, message}});
    call.record(count);
    call.push(0xe0);
    const Word choices = c.u32(call.local(0x118)), sort = c.u8(call.local(0x123));
    Word mask = c.u32(call.local(0x11c));
    c.set({{24, choices}, {21, mask}, {23, sort}});
    c.put32(call.local(0xfc), c.r(4));
    c.put32(call.local(0x104), c.r(6));
    c.put8(call.local(0x10f), c.r(8));
    if (std::int32_t(count) > 0) c.compare_logical(0, choices, 0);
    if (std::int32_t(count) <= 0 || !choices) {
        compat::source_alert(call, source, message, {193, 0x70, 0x68, 0x1074a6c0}, {0, 14, 27});
        c.set(4, c.toc(-0x7bac));
        c.put8(c.r(4), 0);
        return call.finish<13>(0xe0, 0);
    }
    const Word array = call.allocate(count, true, 0);
    for (Word i = 0; i < count; ++i)
        Choice{choices + i * Choice::bytes}.copyTo(c, array + i * Choice::bytes);
    call.record(Word(std::int8_t(sort)));
    if (sort) {
        // The first comparison sees the cursors of the last caption copy.
        const Word last = (count - 1) * Choice::bytes;
        c.set({{5, choices + last + 200}, {6, array + last + 200}, {7, last + Choice::bytes},
               {8, choices + last}, {9, array + last}, {10, count}});
        mask = call.alphabetize(array, count, mask);
    }

    call.arguments({0, 1, 0, ~Word{}});
    c.set({{4, left}, {5, c.u32(call.local(0xfc))}, {6, right}, {7, c.u32(call.local(0x104))},
           {8, columnArg}, {9, 0}, {10, c.u8(call.local(0x10f))}, {28, display + 0x2c58}});
    const Word table = call.table(display, 0x1074a8b0);
    const Word columns = std::uint8_t(columnArg);
    c.set({{31, table}, {29, columns}});
    layout::GridRow edges;
    // With a zero low byte the divw quotient is multiplied by zero.
    // No short row can start and the column cursor never wraps.
    Word column = 0, row = 0;
    for (Word i = 0; i < count; ++i) {
        if (!column && count - i < columns) {
            edges = layout::GridRow::centered(left, right, columns, count - i);
            c.set(22, edges.width);
        }
        const bool selected = mask & layout::choiceBit(i);
        const Choice item{array + i * Choice::bytes};
        Word color = item.ink(c);
        if (!color) color = c.u16(c.toc(selected ? -0x7bd0 : -0x7bc8));
        const Word type = item.font(c, font), edge = c.u16(theme);
        c.set({{15, color}, {27, edges.left}, {26, edges.right}, {25, column}, {24, row}, {23, i},
               {30, i * Choice::bytes}, {4, 2}, {5, edges.left}, {6, 0}, {7, edges.right},
               {8, 0}, {9, column}, {10, row}});
        call.arguments({selected ? 0x822u : 0x22u, edge, edge, 12, type, color, item.label(), 0,
                        item.action(c), item.id(c), table});
        call.cell(display, 0x1074aa1c);
        edges.advance();
        if (++column == columns) {
            column = 0;
            ++row;
        }
        c.set({{27, edges.left}, {26, edges.right}, {25, column}, {24, row},
               {23, i + 1}, {30, (i + 1) * Choice::bytes}});
    }
    c.compare(0, std::int32_t(count), std::int32_t(count));
    call.release(array, c.toc(-0x7a5c), 0x1074aa6c);
    call.finish<13>(0xe0, 1);
}

// Draw the backing strip, then the actual tab table. Both calls can
// change the screen and the caller's top or bottom cursor.
inline Word tabRow(Choices& call, Word display, Word cursor, Word columns, bool bottom) {
    auto& c = call.cpu;
    c.set(13, display + 0x2c58);
    const auto panel = [&](Word width, Word style, Word back) {
        const Word position = c.u32(cursor);
        c.set({{4, 100}, {5, bottom ? position - 35 : position}, {6, 790},
               {7, bottom ? position : position + 35}, {8, width}, {9, 0}, {10, 1}});
        call.arguments({0, style, 0, ~Word{}});
        return call.table(display, back);
    };
    panel(1, 2, bottom ? 0x1074ae70 : 0x1074adb4);
    const Word table = panel(std::uint8_t(columns), 1, bottom ? 0x1074aec0 : 0x1074ae00);
    c.put32(cursor, bottom ? c.u32(cursor) - 45 : c.u32(cursor) + 45);
    return table;
}

inline void tabs(State& s, SemanticDependencyDispatch* port) {
    Choices call(s, 0x1074aa90, port);
    auto& c = call.cpu;
    call.save<13>();
    const Word choices = c.r(3), count = c.r(4), current = c.r(5), top = c.r(6), bottom = c.r(7), roundUp = c.r(8);
    const Word display = c.toc(-0x7bb0), active = c.toc(-0x7bd0), normal = c.toc(-0x7bc8), muted = c.toc(-0x7bd8);
    const Word source = c.toc(-0x3e28), message = c.toc(-0x7ba8), running = c.toc(-0x7bac), destructor = c.toc(-0x7a5c);
    c.set({{14, destructor}, {15, running}, {16, roundUp}, {18, active}, {20, normal}, {21, muted},
           {24, source}, {25, message}, {26, choices}, {27, display}, {28, count}, {29, current}, {30, top}, {31, bottom}});
    call.push(0x130);
    const Word initialized = c.r(2) - 0x3584, shade = c.r(2) - 0x3582;
    const auto ready = c.i8(initialized);
    call.record(Word(ready));
    if (!ready) {
        c.set({{3, 32}, {4, 0}, {5, 96}, {6, 0}});
        call.owned<try_modern_graph_carbon>(0x1076bb20, 0x1074aaf8);
        c.put16(shade, c.r(3));
        c.put8(initialized, 1);
    }
    const auto fail = [&](compat::AlertSite site) {
        compat::source_alert(call, source, message, site, {0, 14, 27});
        c.put8(running, 0);
        call.finish<13>(0x130, 0);
    };
    c.compare_logical(0, choices, 0);
    if (!choices) return fail({350, 0xc0, 0x78, 0x1074ab24});
    c.compare(0, std::int32_t(count), 12);
    if (std::int32_t(count) > 12) return fail({358, 0xa0, 0x70, 0x1074ab84});
    c.compare_logical(0, top, 0);
    if (top) c.compare_logical(0, bottom, 0);
    if (!top || !bottom) return fail({366, 0x80, 0x68, 0x1074abec});
    const Word array = call.allocate(count, false, destructor);
    // If no ID matches, the original compares each action with the
    // incoming r22. Keep that behavior even for an absent selection.
    Word selectedAction = c.r(22);
    for (Word i = 0; std::int32_t(i) < std::int32_t(count); ++i) {
        const Choice item{choices + i * Choice::bytes};
        if (item.id(c) == current) {
            selectedAction = item.action(c);
            c.set(22, selectedAction);
            break;
        }
    }
    for (Word i = 0; std::int32_t(i) < std::int32_t(count); ++i)
        Choice{choices + i * Choice::bytes}.copyTo(c, array + i * Choice::bytes);
    const Word split = layout::firstTabRow(count, std::uint8_t(roundUp) != 0);
    c.set({{24, split}, {25, 0}, {26, 0}});
    Word table = 0, column = 0;
    for (Word i = 0; std::int32_t(i) < std::int32_t(count); ++i) {
        if (!i || i == split) {
            table = tabRow(call, display, i ? bottom : top, i ? count - split : split, i != 0);
            column = 0;
            c.set(17, table);
        }
        const Choice item{array + i * Choice::bytes};
        const Word id = item.id(c);
        const bool selected = id == current;
        Word ink = item.ink(c);
        if (!ink) ink = c.u16(selected ? active : item.action(c) == selectedAction ? normal : muted);
        const Word font = item.font(c, 1), action = item.action(c);
        // GUIO draws an extra marker for bit 0x4000. Both forms still
        // carry the same action and ID to the control constructor.
        const bool showMarker = action && action != selectedAction;
        const Word edge = c.u16(shade);
        c.set({{13, showMarker ? 0u : 12u}, {16, showMarker ? 12u : 0u}, {15, ink}, {19, column},
               {4, showMarker ? 0x4002u : 2u}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, column}, {10, 0}});
        call.arguments({selected ? 0x830u : 0x30u, edge, edge, 12, font, ink, item.label(), 0, action, id, table});
        call.cell(display, showMarker ? 0x1074afe4 : 0x1074b05c);
        ++column;
        c.set({{19, column}, {25, i + 1}, {26, (i + 1) * Choice::bytes}});
    }
    c.compare(0, std::int32_t(count) < 0 ? 0 : std::int32_t(count), std::int32_t(count));
    if (std::int32_t(count) <= 0) c.set({{6, 3}, {7, 0}, {8, 0}});
    call.release(array, destructor, 0x1074b07c);
    call.finish<13>(0x130, 1);
}
} // namespace cm::aot::gui_utils
