#pragma once
#include <cstdint>

namespace cm::engine::match::commentary {

// A commentary line may have alternative parts after a vertical bar.
// Measure only the first one, with no Unicode or locale conversion.
template<class Text> constexpr void first_part(Text& text) {
    for (std::uint32_t n = 0;; ++n) {
        const auto ch = text.read();
        if (!ch || ch == '|') return text.terminate(n);
        text.append(n, ch);
    }
}

enum class Mention { full, short_name, first_label, second_label };
constexpr Mention wording(std::int8_t language, std::int8_t mode, bool first) {
    if (mode == 0 && language != 4) return Mention::full;
    if (mode >= 0 && mode <= 2) return Mention::short_name;
    return first ? Mention::first_label : Mention::second_label;
}

// Preserve the one-in-five short path. A possible namesake on either
// side forces a new rendering of the original name, using the requested
// fallback format. An exact four-field identity never counts as another
// player, however the same name with a different index can.
template<class Names> constexpr void describe_player(Names& names, bool vary) {
    if (vary && names.choose_short()) return names.short_name();
    names.usual_name();
    for (unsigned side = 0; side < 2; ++side) {
        names.list(side);
        for (unsigned i = 0; i < 100; ++i) {
            if (names.has_member(i) && !names.same_identity() && names.same_text())
                return names.disambiguate();
        }
        names.end_list(side);
    }
}
} // namespace cm::engine::match::commentary
