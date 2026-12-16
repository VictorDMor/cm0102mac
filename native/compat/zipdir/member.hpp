#pragma once
#include "call.hpp"
#include "engine/archive/runs.hpp"

namespace cm::aot::zipdir {

inline bool valid_format(guest::Cpu& c, Word directory) {
    const auto version = c.u8(directory);
    c.set(0, version);
    c.compare_logical(0, version, rules::plain);
    if (version != rules::plain) c.compare_logical(0, version, rules::compressed);
    return rules::supported(version);
}

struct Directory {
    Word base;
    static constexpr Word kind = 1, members = 4, first = rules::signature_size;
    static constexpr Word length = 4, name = 8;
    constexpr Word entry(Word n) const { return base + first + n * rules::entry_size; }
};

// A member owns a stream, a logical position, the directory and two
// separate buffers. Directory offsets and sizes are serialized as words.
struct Member {
    Word base;
    static constexpr Word mode = 4, position = 8, index = 12, used = 16, count = 20, value = 24;
    static constexpr Word directory = 28, format = directory, kind = directory + Directory::kind,
                          members = directory + Directory::members;
    static constexpr Word in = directory + rules::directory_size, out = in + rules::buffer_size;
    static constexpr Word cursor = out + rules::buffer_size, buffered = cursor + 4, available = buffered + 4;
    static constexpr Word bytes = available + 4;
    constexpr Word entry(Word n) const { return Directory{base + directory}.entry(n); }
};
static_assert(Member::bytes == 0xa21f0 && Member::in == 0x40764 && Member::out == 0x714a4);
} // namespace cm::aot::zipdir
