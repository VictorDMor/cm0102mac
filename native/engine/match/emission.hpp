#pragma once
#include <algorithm>
#include <cstdint>

namespace cm::engine::match::events {

constexpr std::int16_t first_code = 0x1f40, past_last_code = 0x21e5;
constexpr int queue_size = 12, history_capacity = 700;
constexpr bool valid_code(std::int16_t code) { return code >= first_code && code < past_last_code; }
constexpr bool valid_sides(std::int8_t actor, std::int8_t partner) {
    return actor >= 0 && actor <= 1 && partner >= -1 && partner <= 1;
}
constexpr std::int16_t catalog_index(std::int16_t code) {
    return std::int16_t((std::uint16_t(code) & 0x7fff) - first_code);
}
constexpr bool known_index(std::int16_t index) { return index >= 0 && index < past_last_code - first_code; }
constexpr int previous_packet(int position) {
    return std::int16_t(position - 1) < 0 ? queue_size - 1 : position - 1;
}
constexpr int next_packet(int position) {
    return std::int16_t(position + 1) < queue_size ? position + 1 : 0;
}

// Only the period boundaries supply new caps. Elsewhere the caller's
// signed byte survives. The clock itself has already been narrowed to a byte.
constexpr std::int32_t event_minute(std::int16_t stamp, std::uint8_t minute, std::int8_t incoming_cap) {
    int cap = incoming_cap;
    switch (stamp) {
    case 0: case 1: cap = std::int8_t(minute); break;
    case 495: cap = 44; break;
    case 990: cap = 89; break;
    case 1155: cap = 104; break;
    case 1320: cap = 119; break;
    }
    return std::min(cap, int(minute));
}
constexpr std::int32_t clock_minute(std::int16_t ticks) { return ticks / 11; }

// A zero total takes no draw. The caller still walks the live signed
// weights, which can change even after the first count was read.
template<class Weights> constexpr void pick_description(std::int32_t draw, Weights& source) {
    std::uint32_t cumulative = 0;
    for (std::uint32_t i = 0; std::int16_t(i) < source.count(); ++i) {
        cumulative += std::uint32_t(source.weight(i));
        if (draw < std::int32_t(cumulative)) {
            source.use(i);
            break;
        }
    }
}

// Include the current packet in the requested history depth. The oldest
// position is re-read as we walk, and is itself skipped unless it is current.
struct HistoryWindow { int first, depth; };
template<class History> constexpr HistoryWindow history_window(int current, History& history) {
    int pos = current, depth = 1;
    for (; depth < history.depth(); ++depth) {
        if (history.oldest() != std::int16_t(pos)) pos = previous_packet(pos);
    }
    if (history.oldest() == std::int16_t(pos) && std::int16_t(pos) != current) pos = next_packet(pos);
    return {pos, depth};
}

constexpr bool announces(std::int8_t mode, std::int8_t type) {
    return mode == 0 || (mode == 3 && type == 1) || type == 2;
}
constexpr bool ends_sequence(std::int16_t code) { return code == 0x21bf || code == 0x21c0; }
constexpr std::int16_t follow_up(std::int8_t category, bool same_minute) {
    if (category == -1) return 0x21bf;
    if (category == 1 || category == -2) return same_minute ? 0x21e3 : 0x21c0;
    return 0;
}
} // namespace cm::engine::match::events
