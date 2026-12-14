#pragma once

#include "event_call.hpp"
#include "event_layout.hpp"
#include "engine/match/commentary.hpp"
#include "engine/match/emission.hpp"
#include "string_core_adapter.hpp"

namespace cm::aot::match_event::native::detail {

// Scanning the next commentary line calls the game's string service at
// three different points. Each call can see a new string or line table.
class CommentaryText : private EventLayout {
    using Scan = engine::match::commentary::Scan;
    EventCall& call;
    guest::Cpu& c;
    const std::uint32_t packet_address, row;

    void measure(std::uint32_t back) {
        constexpr std::uint32_t length = 0x1077dbd0;
        constexpr auto index = std::find(string_core_entries.begin(), string_core_entries.end(), length)
                               - string_core_entries.begin();
        static_assert(index < string_core_entries.size());
        // A declining string hook counts the call. Pass those selections
        // through the page once, including a suspended original body.
        if (c.s.string_original || c.s.string_entry_original[index] || c.s.string_original_resume == length ||
            c.s.string_observer) [[unlikely]]
            return call.external(length, back);
        call.owned<try_modern_string_core>(length, back);
    }

public:
    CommentaryText(EventCall& call, std::uint32_t at, std::int16_t code)
        : call(call), c(call.cpu), packet_address(at), row(offset(engine::match::events::catalog_index(code))) {
        c.set(3, std::uint16_t(code) & 0x7fff);
        c.set(26, c.u8(at + 16));
        c.set(29, row);
        c.set(30, row + 8);
    }

    bool before_end(std::uint32_t position, Scan phase, std::uint32_t current_line) {
        c.set(26, current_line);
        c.set(27, position);
        const auto variant = c.i16(packet_address + 2);
        c.set(0, std::uint32_t(variant));
        if (phase == Scan::end) {
            c.set(3, c.r(31) + row);
            c.set(3, c.u32(c.r(3) + 8));
            c.set(0, line(variant));
            c.set(3, c.r(3) + c.r(0));
            c.set(3, c.u32(c.r(3) + 0x104));
        } else {
            c.set(4, c.u32(c.r(31) + row + 8));
            c.set(3, line(variant));
            c.set(0, c.r(3) + 0x104);
            c.set(3, c.u32(c.r(4) + c.r(0)));
        }
        const auto back = phase == Scan::locate ? 0x102020a4u : phase == Scan::remainder ? 0x1020210cu : 0x10202138u;
        measure(back);
        const auto length = std::int16_t(c.r(3)), index = std::int16_t(position);
        c.set(3, std::uint32_t(length));
        c.set(0, std::uint32_t(index));
        c.compare(0, index, length);
        return index < length;
    }

    bool separator(std::uint32_t position) {
        const auto variant = c.i16(packet_address + 2);
        c.set(3, std::uint32_t(variant));
        c.set(0, std::uint32_t(std::int16_t(position)));
        c.set(4, c.u32(c.r(31) + row + 8));
        c.set(3, line(variant) + 0x104);
        c.set(3, c.u32(c.r(4) + c.r(3)));
        const auto ch = c.i8(c.r(3) + c.r(0));
        c.set(0, std::uint32_t(ch));
        c.compare(0, ch, '|');
        return ch == '|';
    }

    void mark_first() {
        c.set(0, 0);
        c.put8(packet_address + 16, 0);
    }

    void pass_separator(std::uint32_t remaining) {
        c.set(26, remaining);
        c.set(0, std::uint32_t(std::int8_t(remaining)));
        call.record(c.r(0));
    }

    void mark_continuation(std::uint32_t position) {
        c.set(3, c.u8(packet_address + 16));
        c.set(27, position);
        c.set(0, c.r(3) + 1);
        c.put8(packet_address + 16, c.r(0));
        c.set(0, std::uint32_t(c.i16(packet_address)) | 0x8000);
        c.put16(packet_address, c.r(0));
    }

    bool has_line() {
        const auto marker = c.i8(packet_address + 16);
        c.set(0, std::uint32_t(marker));
        c.compare(0, marker, -1);
        return marker != -1;
    }
};

class PlaybackQueue : private EventLayout {
    EventCall& call;
    guest::Cpu& c;
    const std::uint32_t queue;

    std::int16_t cursor() const { return c.i16(queue + 12); }

    void move_cursor() {
        const auto next = cursor() + 1;
        c.set(3, std::uint32_t(next));
        c.set(0, std::uint32_t(std::int16_t(next)));
        c.put16(queue + 12, c.r(3));
        c.compare(0, std::int16_t(next), engine::match::events::queue_size);
        if (std::int16_t(next) >= engine::match::events::queue_size) {
            c.set(0, 0);
            c.put16(queue + 12, 0);
        }
    }

    // Skipping an empty packet and consuming a valid one perform the
    // same stores, with different address temporaries on the two paths.
    void clear_marker(bool skip) {
        const auto position = cursor();
        c.set(0, std::uint32_t(position));
        c.set(4, 0xffffffff);
        if (skip) {
            c.set(3, offset(position));
            c.set(0, packet(position) + 16);
        } else {
            c.set(0, offset(position));
            c.set(3, queue + c.r(0));
        }
        c.put8(queue + packet(position) + 16, 0xff);
        const auto slot = cursor();
        c.set(0, skip ? std::uint32_t(slot) : offset(slot));
        c.set(3, skip ? packet(slot) : queue + offset(slot));
        const auto at = queue + packet(slot);
        c.set(0, c.u16(at) & 0x7fff);
        c.put16(at, c.r(0));
    }

    bool reached(std::int16_t position, unsigned field) {
        c.set(3, std::uint32_t(position));
        const auto stop = c.i16(queue + field);
        c.set(0, std::uint32_t(stop));
        c.compare(0, position, stop);
        return position == stop;
    }

    bool advance(bool skip) {
        move_cursor();
        clear_marker(skip);
        const auto position = cursor();
        if (reached(position, 8)) {
            c.put32(queue + 0x4028, 0xffffffff);
            c.set(0, 0);
            if (skip) c.set(3, 0);
            c.put8(queue + 5, 0);
            if (skip) return false;
        }
        // A consumed packet re-reads its position even at the write head.
        if (reached(skip ? position : cursor(), 10)) {
            c.set(0, 0);
            if (skip) c.set(3, 0);
            c.put8(queue + 5, 0);
            return false;
        }
        return true;
    }

public:
    explicit PlaybackQueue(EventCall& call) : call(call), c(call.cpu), queue(c.r(25)) {}
    std::uint32_t next(std::uint32_t output) {
        c.set(0, std::uint32_t(c.i8(queue + 5)));
        call.record(c.r(0));
        if (!c.r(0)) return 0;
        c.compare_logical(0, output, 0);
        if (output) {
            const auto position = cursor();
            c.set(3, display(position) - 0x120);
            c.set(0, queue + display(position));
            c.put32(output, c.r(0));
        }

        const auto initial = cursor();
        c.set(0, std::uint32_t(initial));
        c.set(3, offset(initial));
        c.set(28, queue + packet(initial));
        for (;;) {
            const auto code = c.i16(c.r(28));
            c.set(3, std::uint32_t(code));
            c.set(0, c.r(3));
            call.record(c.r(0));
            if (code) {
                CommentaryText text(call, c.r(28), code);
                if (engine::match::commentary::last_line(text, c.r(26))) advance(false);
                return c.r(28);
            }
            if (!advance(true)) return 0;
            c.set(3, offset(std::int16_t(c.r(3))));
            c.set(28, queue + 0x30 + c.r(3));
        }
    }
};
} // namespace cm::aot::match_event::native::detail

namespace cm::aot::match_event::native {
inline void next_commentary(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x10201ef0, dependencies);
    auto& c = call.cpu;
    call.save<25>();
    c.set(31, c.toc(-0x5298));
    c.set(25, c.r(3));
    call.push(0x60);
    call.finish<25>(0x60, detail::PlaybackQueue(call).next(c.r(4)));
}
} // namespace cm::aot::match_event::native
