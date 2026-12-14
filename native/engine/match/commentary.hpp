#pragma once
#include <cstdint>

namespace cm::engine::match::commentary {

constexpr unsigned sound_channels = 16;

// The original compares the unsigned endpoints separately. A wrapped
// interval is already over, even if the clock is at its starting tick.
constexpr bool outside_wait(std::uint32_t now, std::uint32_t start, std::uint32_t duration) {
    return now > start + duration || now < start;
}

// A pending sound keeps the channel open past its time limit. A completed
// sound is released immediately, even when the text is still on screen.
template<class Channels> constexpr bool ready(Channels& sound) {
    for (unsigned index = 0; index < sound_channels; ++index) {
        if (!sound.enabled(index)) continue;
        const bool elapsed = sound.elapsed(index);
        const auto handle = sound.handle(index, elapsed);
        if (handle == -2) return false;
        if (handle != -1) {
            if (sound.playing()) return false;
            sound.release();
        }
        if (!elapsed) return false;
    }
    return true;
}

enum class Scan { locate, remainder, end };

// The first call marks line zero at the first separator. Subsequent
// calls pass the saved number of separators, tag the same event as a
// continuation, then look ahead for another line. The text, its length
// and even the packet's line number can change across service calls.
template<class Text> constexpr bool last_line(Text& text, std::uint32_t line) {
    std::uint32_t position = 0;
    while (text.before_end(position, Scan::locate, line)) {
        if (text.separator(position)) {
            if (std::int8_t(line) == -1) {
                text.mark_first();
                break;
            }
            text.pass_separator(--line);
            if (std::int8_t(line) < 0) {
                text.mark_continuation(++position);
                break;
            }
        }
        ++position;
    }
    if (text.has_line()) {
        while (text.before_end(position, Scan::remainder, line)) {
            if (text.separator(position)) break;
            ++position;
        }
    }
    return !text.before_end(position, Scan::end, line);
}
} // namespace cm::engine::match::commentary
