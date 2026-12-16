#pragma once
#include "font_cpp_detail.hpp"
#include "guest_register_frame.hpp"
#include <cstring>
#include <optional>

namespace cm::aot::font_cpp {

// Most recently used first. The list and every key remain in guest memory.
// No borrowed pointer survives a store, a draw hook or an allocation.
class GlyphList {
    using Word = std::uint32_t;
    Memory& memory;
    Word cell;

public:
    GlyphList(Memory& memory, Word font) : memory(memory), cell(font + font_record::cache) {}

    // Skip only a prefix of definite misses. The regular search reads the
    // match or the final record, which is reused when a full cache misses.
    // A key crossing an unmapped boundary needs the original short circuit
    // (character, then size, then flags), even if the pointers are mapped.
    Word first_candidate(Word style, Word size, Word character) const {
        static_assert(font_record::cache_count == font_record::cache + 4);
        static_assert(glyph_cache::size == glyph_cache::flags + 2 && glyph_cache::character == glyph_cache::flags + 3);
        const auto* fields = GuestRegisterFrame::readable_span(memory, cell, 8);
        if (!fields) return 0;
        const Word count = read_be<4>(fields + 4);
        if (count < 2 || count > font_record::cache_limit) return 0;
        const auto* list = GuestRegisterFrame::readable_span(memory, read_be<4>(fields), count * 4);
        if (!list) return 0;
        const Word key = ((style & 0x1f) << 16) | ((size & 0xff) << 8) | (character & 0xff);
        Word index = 0;
        for (; index + 1 < count; ++index) {
            const Word record = read_be<4>(list + index * 4);
            const auto* stored = GuestRegisterFrame::readable_span(memory, record + glyph_cache::flags, 4);
            if (!stored || (read_be<4>(stored) & 0x001fffff) == key) break;
        }
        return index;
    }

    // The original reloads the array pointer before every backwards copy.
    // Keep those loads if a store could change it, even by a single byte.
    std::optional<Word> shift_right(Word count) const {
        if (!count || count >= font_record::cache_limit) return {};
        const auto* pointer = GuestRegisterFrame::readable_span(memory, cell, 4);
        if (!pointer) return {};
        const Word base = read_be<4>(pointer);
        const auto bytes = count * 4;
        if (std::uint64_t(base) < std::uint64_t(cell) + 4 && std::uint64_t(cell) < std::uint64_t(base) + bytes + 4)
            return {};
        auto* list = GuestRegisterFrame::unobserved_scratch(memory, base, bytes + 4);
        if (!list) return {};
        std::memmove(list + 4, list, bytes);
        return base;
    }
};

} // namespace cm::aot::font_cpp
