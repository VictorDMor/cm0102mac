#pragma once
#include "font_cpp_detail.hpp"
#include <set>
#include <utility>

namespace cm::checks::fonts {
using Settings = std::set<std::pair<unsigned, unsigned>>;

// FONT.CPP stores the selected style and point size next to padding and
// the cache pointer. Loading a full word and masking it takes the wrong
// end of both big-endian fields.
inline Settings settings(const aot::Memory& memory, std::uint32_t record) {
    using namespace aot::font_cpp;
    Settings used;
    used.emplace(memory.read<2>(record + font_record::style), memory.read<1>(record + font_record::size));
    const auto list = std::uint32_t(memory.read<4>(record + font_record::cache));
    const auto count = memory.read<4>(record + font_record::cache_count);
    for (std::uint32_t i = 0; i < count && i < font_record::cache_limit; ++i) {
        const auto glyph = std::uint32_t(memory.read<4>(list + 4 * i));
        used.emplace(memory.read<2>(glyph + glyph_cache::flags), memory.read<1>(glyph + glyph_cache::size));
    }
    return used;
}
} // namespace cm::checks::fonts
