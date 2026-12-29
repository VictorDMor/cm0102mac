#pragma once
#include <array>
#include <cstdint>

namespace cm::engine::localization {
// A row lists the spelling columns in the order selected by grammatical
// codes 0..5. Code 100 sometimes requests a name-specific form. Other
// values include negative signed bytes and take the row's fallback.
struct Inflection {
    std::array<unsigned, 6> ordinary;
    unsigned fallback;
    constexpr unsigned operator()(int code) const {
        return code >= 0 && code < 6 ? ordinary[unsigned(code)] : fallback;
    }
};

inline constexpr Inflection frenchArticle{{0, 1, 2, 3, 4, 4}, 5};
inline constexpr Inflection frenchEnding{{0, 0, 0, 1, 0, 0}, 2};
inline constexpr Inflection germanArticle{{0, 1, 2, 3, 4, 5}, 5};
inline constexpr Inflection germanOblique{{0, 1, 3, 2, 4, 5}, 5};
inline constexpr Inflection germanCommon{{0, 0, 0, 0, 1, 2}, 2};
inline constexpr Inflection germanEnding{{0, 0, 1, 0, 1, 2}, 2};
inline constexpr Inflection portugueseArticle{{1, 2, 3, 4, 0, 5}, 5};
inline constexpr Inflection spanishArticle{{0, 1, 2, 3, 4, 0}, 5};
inline constexpr Inflection spanishEnding{{0, 0, 0, 1, 1, 0}, 2};

constexpr bool endsInS(std::uint8_t last) { return last == 's' || last == 'S'; }
} // namespace cm::engine::localization
