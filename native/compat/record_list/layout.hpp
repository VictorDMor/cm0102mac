#pragma once
#include <cstdint>

namespace cm::aot::record_list {
using Word = std::uint32_t;

// Addresses are guest offsets. The two bytes after each short are
// padding and survive even when the record is completely reset.
struct List {
    Word address;
    static constexpr Word count = 0, head = 4, tail = 8, cursor = 12, bytes = 16;
    constexpr Word size_field() const { return address + count; }
    constexpr Word first() const { return address + head; }
    constexpr Word last() const { return address + tail; }
    constexpr Word current() const { return address + cursor; }
};

struct Node {
    Word address;
    static constexpr Word data = 0, length = 4, next = 8, previous = 12, bytes = 16;
    constexpr Word payload() const { return address + data; }
    constexpr Word size_field() const { return address + length; }
    constexpr Word successor() const { return address + next; }
    constexpr Word predecessor() const { return address + previous; }
    constexpr explicit operator bool() const { return address != 0; }
};
} // namespace cm::aot::record_list
