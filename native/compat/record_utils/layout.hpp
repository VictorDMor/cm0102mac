#pragma once
#include "guest_abi.hpp"

namespace cm::aot::record_utils {
// The same stored dates occur in generated summaries and in the records
// restored from a news item. The year is published first. Neither path
// overwrites the three bytes following the date.
struct DateField {
    std::uint32_t at;
    void copy(guest::Cpu& c, std::uint32_t value, auto publish) const {
        c.set(0, c.u16(value + 2));
        publish();
        c.put16(at + 2, c.r(0));
        c.set(0, std::uint32_t(c.i16(value)));
        c.put16(at, c.r(0));
        c.set(0, c.u8(value + 4));
        c.put8(at + 4, c.r(0));
    }
};

struct MatchRecord {
    std::uint32_t at;
    static constexpr unsigned date = 0, competition = 8, number = 0xc, round = 0xe, venue = 0x10, club = 0x14,
                              opponent = 0x18, scored = 0x1c, conceded = 0x1d, stadium = 0x20;
};
struct PersonRecord {
    std::uint32_t at;
    static constexpr unsigned first = 0, last = 4, common = 8, id = 0xc, born = 0x10;
};
struct DatedTotal {
    std::uint32_t at;
    static constexpr unsigned total = 0, from = 4, until = 0xc;
};
} // namespace cm::aot::record_utils
