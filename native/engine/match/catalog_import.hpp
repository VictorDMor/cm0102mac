#pragma once
#include "catalog.hpp"
#include <algorithm>
#include <cstdint>
#include <optional>

namespace cm::engine::match::commentary {

enum class Field {
    index, type, attribute1, announce, attribute3, depth, attribute5, attribute6, attribute7,
    frequency, duration, playback, history
};
constexpr bool is_text(Field field) { return field == Field::playback || field == Field::history; }
constexpr bool valid_index(std::int32_t row) { return row >= 0 && row < catalog_size; }
constexpr int history_depth(std::int8_t value) { return std::clamp<int>(value, 0, 11); }

// Only leading spaces and CR are skipped. A comma belongs to a message,
// and even a final line without LF contributes its accumulated bytes.
template<class Input> constexpr void read_field(Input& input, Field field) {
    auto value = input.first(field);
    while (value == ' ' || value == '\r') value = input.skip();
    input.begin();
    while (value != '\n' && value != -1 && (is_text(field) || value != ',')) {
        input.append(value);
        value = input.more();
    }
    input.finish(value);
}

constexpr bool known_token(std::int32_t ch) {
    switch (ch) {
    case 'C': case 'c': case 'D': case 'd': case 'F': case 'f':
    case 'N': case 'n': case 'O': case 'o': case 'P': case 'p':
    case 'R': case 'r': case 'T': case 't': case 'Y': case 'y': return true;
    default: return false;
    }
}

// Starting a header validates the previous event, including all its live
// lines. EOF does not do that check. A report line is always optional.
template<class Parser> constexpr void parse_catalog(Parser& parser) {
    while (!parser.at_end()) {
        const auto marker = parser.marker();
        switch (marker) {
        case '=':
            if (parser.has_previous()) parser.check_previous();
            parser.header();
            break;
        case '>': parser.variant(); break;
        case 'G': case 'g': parser.text(LineText::playback); break;
        case 'R': case 'r': parser.text(LineText::history); break;
        case '\r': case -1: break;
        default: parser.discard_line(marker); break;
        }
    }
}

// Each frequency is the denominator of a relative weight. The scaled
// maximum wraps before division. Preserve a zero divisor for the caller's
// arithmetic fault, and divide wide enough to define INT_MIN / -1.
constexpr std::uint32_t scale_frequency(std::uint32_t maximum) { return maximum * 10; }
constexpr std::optional<std::uint32_t> relative_weight(std::int32_t scaled, std::int16_t frequency) {
    if (!frequency) return std::nullopt;
    return std::uint32_t(std::int64_t(scaled) / frequency);
}

template<class Rows> constexpr void finalize_catalog(Rows& rows) {
    for (int i = 0; i < catalog_size; ++i) {
        if (!rows.has_variants(i)) {
            rows.fallback(i);
            continue;
        }
        rows.scale();
        std::uint32_t total = 0;
        for (int variant = 0; variant < rows.count(variant, total); ++variant) {
            const auto limit = rows.limit(variant);
            const auto weight = relative_weight(limit, rows.frequency());
            if (!weight) return rows.zero_frequency();
            // A store can change the line pointer. Reload the narrowed weight.
            total += std::uint32_t(rows.publish(*weight));
        }
        rows.total(total);
    }
}
} // namespace cm::engine::match::commentary
