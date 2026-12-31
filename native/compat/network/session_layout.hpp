#pragma once
#include <cstdint>

namespace cm::aot::network {
using Word = std::uint32_t;
constexpr Word peers = 16, packetCapacity = 50000, fieldBytes = 50, gamePort = 0x1a0b;

// Socket handles are signed shorts. The two parallel word arrays track
// bytes still to read and the original length (negative during framing).
struct Session {
    Word base;
    Word socket(Word index) const { return base + 0x18 + index * 2; }
    Word remaining(Word index) const { return base + 0x38 + index * 4; }
    Word length(Word index) const { return base + 0x78 + index * 4; }
    Word data(Word index) const { return base + 0xb8 + packetCapacity * index; }
    Word active() const { return base + 0xc35b8; }
    Word hosting() const { return base + 0xc35b9; }
    Word joined() const { return base + 0xc35bc; }
    Word departed() const { return base + 0xc35c0; }
    Word count() const { return base + 0xc35c4; }
    Word name(Word index) const { return base + 0xc35c6 + fieldBytes * index; }
    Word address(Word index) const { return base + 0xc37ba + fieldBytes * index; }
};
} // namespace cm::aot::network
