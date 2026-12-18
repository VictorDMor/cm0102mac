#pragma once
#include "engine/linked_text/layout.hpp"
#include "compat/record_list/layout.hpp"

namespace cm::aot::linked_text {
using Word = std::uint32_t;
namespace rules = cm::engine::linked_text;
using rules::Destination;

struct Document {
    Word at;
    constexpr Word text() const { return at; }
    constexpr Word links() const { return at + 4; }
};

struct Link {
    Word at;
    constexpr explicit operator bool() const { return at != 0; }
    static constexpr Word bytes = rules::label_bytes + 8;
    constexpr Word kind() const { return at + rules::label_bytes; }
    constexpr Word id() const { return kind() + 4; }
};
} // namespace cm::aot::linked_text
