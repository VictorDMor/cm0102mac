#pragma once
#include "create_staff.hpp"

namespace cm::aot::setup_start {
struct NewWorldClubs : NewWorldStaff {
    using NewWorldStaff::NewWorldStaff;
    bool anotherClub() {
        const auto count = c.u32(load(3, -0x7b50));
        c.compare(0, std::int32_t(c.r(7)), std::int32_t(count));
        return std::int32_t(c.r(7)) < std::int32_t(count);
    }
    void clubRows(Word clubs) {
        const auto rows = heap<0x10775130>(0x10344080, clubs * 8);
        const auto cell = load(4, -0x7984);
        const bool ready = present(rows);
        c.put32(cell, rows);
        if (!ready) allocationFailure({0x1a53, 0x6ec, 0x19c, 0x103440a8});
        const auto first = load(3, -0x7984);
        c.set({{7, 0}, {5, 0}, {6, Word(-1)}, {8, c.u32(first)}, {4, 0}});
        while (anotherClub()) {
            c.put32(c.r(8), Word(-1));
            keep(7, c.r(7) + 1);
            c.put8(c.r(8) + 4, 0);
            c.put8(c.r(8) + 5, 0);
            keep(8, c.r(8) + 8);
        }
    }
    // Fill only missing club pointers. For a person listed twice, the
    // first team encountered keeps the link.
    void attachTeams() {
        c.set(3, at(0x38));
        owned<try_modern_time_runtime>(0x1077f900, 0x10344134);
        const auto timestamp = load(5, -0x74b8);
        keep(7, 0);
        const auto next = load(4, -0x74b4);
        c.put32(timestamp, c.r(3));
        keep(5, 0);
        c.put32(next, 0);
        while (anotherClub()) {
            const auto clubs = keep(3, c.u32(c.r(23)));
            keep(4, Word(-1));
            keep(8, 0);
            c.put32(clubs + c.r(5) + 0x14, Word(-1));
            keep(4, 0);
            while (c.r(8) < 50) {
                c.compare(0, c.r(8), 50);
                const auto base = keep(6, c.u32(c.r(23)));
                const auto list = keep(3, base + c.r(4));
                const auto player = keep(3, c.u32(list + 0x98 + c.r(5)));
                if (present(player) && !present(c.u32(player + 0x24))) c.put32(player + 0x24, base + c.r(5));
                keep(4, c.r(4) + 4);
                keep(8, c.r(8) + 1);
            }
            c.compare(0, 50, 50);
            keep(5, c.r(5) + 0x248);
            keep(7, c.r(7) + 1);
        }
        load(3, -0x7b80);
        owned<try_modern_database>(0x100b8cf0, 0x103441cc);
        if (flag(c.u8(load(3, -0x6338)))) owned<try_modern_database>(0x100b2b50, 0x103441e0);
        else if (!flag(c.u8(load(3, -0x6318)))) owned<try_modern_database>(0x100b2b50, 0x103441f8);
    }
};
} // namespace cm::aot::setup_start
