#pragma once
#include <cstdint>
#include <optional>

namespace cm::engine::match::events {

// Entry modes are compared as single values. Combining two modes does
// not enable both sets of replacements.
constexpr bool has_mode_rule(std::int8_t mode) {
    return mode == 1 || mode == 2 || mode == 8 || mode == 16 || mode == 32;
}
constexpr bool qualifies_stage(std::uint8_t stage) { return stage >= 2 && stage <= 4; }
constexpr bool qualifies_phase(std::uint8_t phase) { return phase >= 3 && phase <= 5; }

constexpr std::optional<std::int16_t> mode_replacement(std::int8_t mode, std::int16_t code) {
    if (mode == 1 || mode == 2 || mode == 8) {
        switch (code) {
        case 0x216f: return 0x2199;
        case 0x2150: return 0x2197;
        case 0x2112: return 0x2195;
        case 0x1fe6: if (mode != 1) return 0x2193; break;
        case 0x1fee: return 0x218d;
        }
    }
    switch (mode) {
    case 1:
        switch (code) {
        case 0x1f49: return 0x2182;
        case 0x205a: return 0x2190;
        case 0x205b: return 0x2191;
        case 0x2079: return 0x2192;
        }
        break;
    case 2:
        switch (code) {
        case 0x1f48: return 0x2181;
        case 0x1f41: return 0x2180;
        case 0x1f44: return 0x2187;
        case 0x1f86: return 0x2189;
        case 0x1fa2: return 0x218a;
        }
        break;
    case 8:
        switch (code) {
        case 0x205a: return 0x218e;
        case 0x205b: return 0x218f;
        case 0x1f4b: return 0x2183;
        case 0x1f41: return 0x2184;
        case 0x1f4a: return 0x2188;
        }
        break;
    case 16:
        if (code == 0x1f48) return 0x2185;
        break;
    case 32:
        switch (code) {
        case 0x216f: return 0x2199;
        case 0x1fee: return 0x218d;
        case 0x1f42: return 0x217c;
        case 0x1f4b: return 0x217d;
        case 0x1f48: return 0x2186;
        }
        break;
    }
    return std::nullopt;
}
constexpr std::optional<std::int16_t> stage_replacement(std::int16_t code) {
    switch (code) {
    case 0x2112: return 0x2196;
    case 0x1fa6: return 0x2194;
    case 0x1f8b: return 0x218b;
    case 0x1fbf: return 0x218c;
    case 0x211f: return 0x217f;
    }
    return std::nullopt;
}

// Each priority reads the live event independently. In particular a mode
// can spend its extra draw and still fall through to a stage replacement.
template<class Source> constexpr std::int16_t qualify(Source& event) {
    if (!event.selected()) return event.original();
    const auto stage = event.stage();
    const auto mode = event.mode(qualifies_stage(stage));
    if (has_mode_rule(mode) && (mode != 32 || event.selected_again())) {
        if (const auto code = mode_replacement(mode, event.for_mode())) return *code;
    }
    if (qualifies_stage(stage)) {
        if (const auto code = stage_replacement(event.for_stage())) return *code;
    }
    if (qualifies_phase(event.phase()) && event.for_phase() == 0x1f4b) return 0x217e;
    return event.original();
}

} // namespace cm::engine::match::events
