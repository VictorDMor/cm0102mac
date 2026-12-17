#pragma once
#include "compat/record_list/layout.hpp"
#include "engine/ruling_body/bookings.hpp"

// The loaded book and the discipline manager remain authoritative.
// Addresses are read again after a callback that can move the rows.
namespace cm::aot::ruling_body {
using Word = std::uint32_t;
namespace rules = cm::engine::ruling_body;
namespace slot {
inline constexpr int clubs = -0x7be8, venues = -0x7548, competitions = -0x7bbc;
inline constexpr int people = -0x7be0, manager = -0x7aa4, today = -0x7b80, running = -0x7bac, message = -0x7ba8,
                     text = -0x436c, table = -0x5ef8;
} // namespace slot
struct Book {
    Word address;
    constexpr Word type() const { return address + 4; }
    constexpr Word index() const { return address + 5; }
    constexpr Word severity() const { return address + 6; }
    constexpr Word reports() const { return address + 8; }
    constexpr Word rows() const { return address + 0xc; }
    constexpr Word capacity() const { return address + 0x10; }
    constexpr Word count() const { return address + 0x14; }
    constexpr Word club_scope() const { return address + 0x18; }
    constexpr Word nation_scope() const { return address + 0x1c; }
};
struct Booking {
    Word address;
    static constexpr Word bytes = 16;
    constexpr Word person() const { return address; }
    constexpr Word cards() const { return address + 4; }
    constexpr Word ban() const { return address + 6; }
};
struct Report {
    Word address;
    static constexpr Word bytes = 0x78;
    constexpr Word person() const { return address + 0x20; }
    constexpr Word flags() const { return address + 0x14; }
    constexpr Word due() const { return address + 0x18; }
    constexpr Word notice() const { return address + 0x74; }
    constexpr Word competition_id() const { return address + 0x24; }
    constexpr Word venue_id() const { return address + 0x28; }
    constexpr Word home_id() const { return address + 0x30; }
    constexpr Word away_id() const { return address + 0x34; }
    constexpr Word competition() const { return address + 0x38; }
    constexpr Word venue() const { return address + 0x3c; }
    constexpr Word home() const { return address + 0x40; }
    constexpr Word away() const { return address + 0x44; }
};
struct Ban {
    Word address;
    static constexpr Word bytes = 0x18;
    constexpr Word matches() const { return address; }
    constexpr Word served() const { return address + 1; }
    constexpr Word start() const { return address + 4; }
    constexpr Word days() const { return address + 2; }
    constexpr Word flags() const { return address + 0x14; }
    constexpr Word year() const { return address + 6; }
};
struct IndexEntry {
    Word address;
    constexpr Word body() const { return address + 8; }
    constexpr Word row() const { return address + 12; }
};
struct Discipline {
    static constexpr Word bans = 4;
};
struct Person {
    static constexpr Word bytes = 0x70, club = 0x24;
};
} // namespace cm::aot::ruling_body
