#pragma once
#include "call.hpp"
#include "engine/match/attendance_places.hpp"

namespace cm::aot::match_attendance::geography {
// The city points into the current nation table. Display abbreviations vary
// with language and can collide (Argentina and Algeria both use ARG).
inline std::string_view country(const guest::Cpu& c, Word nation) {
    if (!nation) return {};
    const auto table = c.toc(-0x7b98), count = c.toc(-0x7b04), england = c.toc(-0x7a10);
    if (!table || !count || !england || c.u32(count) != 213) return {};
    const auto first = c.u32(table);
    constexpr Word stride = 0x128;
    if (!first || nation < first || (nation - first) % stride) return {};
    Word id = (nation - first) / stride;
    if (id >= 213) return {};

    // 2002/03 moves Taiwan from 183 to 43 (Chinese Taipei), shifting
    // Colombia through Tahiti by one. England's index identifies the layout.
    const auto marker = c.u32(england);
    if (marker != 60 && marker != 61) return {};
    if (marker == 61 && id >= 43 && id <= 183) {
        if (id == 43) return {};
        --id;
    }
    // The US also trades slots with the former USSR and US Virgin Islands
    // in 2000/01. Require a matching US tag for either ordering.
    if (id == 196 || id == 198) {
        const auto tag = c.u32(nation + 0xa4);
        return tag == 0x55534100 || tag == 0x45554100 ? "US" : ""; // USA, EUA
    }
    // ISO country codes, with separate British associations. Empty slots
    // have no reviewed localities. The index here is the 2001/02 nation ID.
    static constexpr std::string_view countries[] = {
        "", "AL", "DZ", "", "AD", "", "", "", "AR", "AM", // 0
        "", "AU", "AT", "AZ", "", "", "", "", "", "BE", // 10
        "BZ", "", "", "", "BO", "BA", "", "BR", "", "", // 20
        "BG", "BF", "", "", "", "CM", "CA", "", "", "", // 30
        "", "CL", "CN", "CO", "", "", "CR", "HR", "CU", "CY", // 40
        "CZ", "", "DK", "", "", "", "", "EC", "", "SV", // 50
        "ENG", "", "", "EE", "", "MK", "FO", "FJ", "", "FR", // 60
        "", "", "GE", "DE", "GH", "GR", "", "", "GT", "", // 70
        "", "", "HT", "NL", "HN", "HK", "HU", "IS", "IN", "ID", // 80
        "", "", "IE", "IL", "IT", "CI", "", "JP", "", "KZ", // 90
        "", "", "KG", "", "LV", "", "", "", "", "LI", // 100
        "LT", "LU", "", "", "", "MY", "", "ML", "MT", "", // 110
        "MU", "MX", "MD", "", "", "MA", "", "", "NIR", "", // 120
        "NP", "", "", "NZ", "NI", "", "NG", "", "NO", "", // 130
        "", "PS", "", "", "PY", "", "PE", "", "PL", "PT", // 140
        "PR", "", "", "RO", "RU", "", "", "SM", "", "SA", // 150
        "SCT", "", "", "", "SG", "SK", "SI", "", "", "ZA", // 160
        "KR", "ES", "", "", "", "", "SD", "", "", "SE", // 170
        "CH", "", "", "", "", "", "TH", "", "", "", // 180
        "TT", "TN", "TR", "", "", "AE", "US", "", "", "", // 190
        "UA", "", "", "", "VE", "VN", "", "WLS", "", "", // 200
        "", "", "", // 210
    };
    static_assert(std::size(countries) == 213);
    return countries[id];
}

// The name is a 26-byte, NUL-terminated Western European field. Fold only
// recognized letters and separators. Keep state suffixes in the lookup key.
constexpr char letter(unsigned byte) {
    if (byte >= 'A' && byte <= 'Z') return char(byte + 'a' - 'A');
    if ((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9')) return char(byte);
    if (byte >= 0xc0 && byte <= 0xff) {
        constexpr std::string_view latin = "aaaaaa?ceeeeiiii?nooooo?ouuuuy??";
        return latin[byte & 31];
    }
    return '?';
}

inline engine::match::CityCoordinates position(const guest::Cpu& c, Word city, engine::match::CityCoordinates raw) {
    const auto code = country(c, c.u32(city + 24));
    if (code.empty()) return raw;
    char key[26];
    unsigned size = 0;
    for (unsigned i = 0; i < sizeof(key); ++i) {
        const auto byte = c.u8(city + 28 + i);
        if (!byte) return rules::places::resolve(code, {key, size}, raw);
        if (byte == ' ' || byte == '-' || byte == '\'' || byte == '(' || byte == ')') continue;
        const auto ch = letter(byte);
        if (ch == '?') return raw;
        key[size++] = ch;
    }
    return raw;
}
} // namespace cm::aot::match_attendance::geography
