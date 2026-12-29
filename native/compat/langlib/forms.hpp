#pragma once
#include <cstdint>
#include <span>

namespace cm::aot::langlib {
// Private catalogue data contains only offsets and call sites. Read actual
// strings, case mappings and writable selection tables from the guest.
using Word = std::uint32_t;
struct Literal {
    Word offset, back;
};
struct Form {
    Literal marker, alias;
    int table;
    unsigned count;
    Literal choices[10];
};
enum class Forms {
    frenchPrefix, frenchSuffix, italianPrefix, italianSuffix,
    germanPrefix, germanSuffix, germanEnding, portuguesePrefix, portugueseSuffix,
    spanishPrefix, spanishSuffix, spanishEnding, count
};
extern const std::span<const Form> forms[unsigned(Forms::count)];
} // namespace cm::aot::langlib
