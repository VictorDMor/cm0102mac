#pragma once
#include "fixture.hpp"

namespace cm::checks::training {
inline constexpr Word create_manager = 0x103cfe50, destroy_manager = 0x103d0000, read_manager = 0x103d0090,
                      write_manager = 0x103d0560;
inline constexpr Word make_schedules = 0x10773320, delete_schedules = 0x10773420, delete_manager = 0x107735a0,
                      deallocate = 0x10775170;
inline constexpr Word lookup_name = 0x1077fee0, localize = 0x10727890, popup = 0x10769b60, odd = fixture + 0x502,
                      even = fixture + 0x580;
inline constexpr Word constructor = fixture + 0x600, destructor = fixture + 0x608;
inline auto startup(int length, Word source) {
    auto s = input(create_manager);
    guest::Cpu c(*s);
    c.set(4, source);
    c.put32(toc - 0x4c70, odd);
    c.put32(toc - 0x4c74, even);
    c.put32(toc - 0x621c, constructor);
    c.put32(toc - 0x6220, destructor);
    c.put8(odd, length);
    c.put8(even, length);
    for (int i = 1; i <= length; ++i) {
        c.put8(odd + i, 33 + 2 * i);
        c.put8(even + i, 34 + 2 * i);
    }
    for (Word i = 0; i < 3; ++i) c.put32(task + 0x632c + i * 4, 0xffffffff);
    c.put16(task + 0x67b8, 874);
    return s;
}
struct Startup {
    unsigned misses, bytes;
    Word loaded;
    Word operator()(State& st, Word target, unsigned n) const {
        guest::Cpu c(st);
        if (target == make_schedules) {
            require(c.r(3) == task && c.r(4) == constructor && c.r(5) == destructor && c.r(6) == 152 && c.r(7) == 167,
                    "schedule constructor");
        } else if (target == lookup_name) {
            require(!c.r(3) && !c.r(4) && c.r(5) == c.sp() + 0xa4 && c.r(6) == c.sp() + 0x5c, "file request");
            if (bytes <= 15) {
                require(c.u8(c.r(5)) == 2 * bytes, "file length");
                for (Word i = 0; i < 2 * bytes; ++i) require(c.u8(c.r(5) + i + 1) == 35 + i, "file name order");
            }
            c.put32(c.sp() + 0x14, toc);
            c.set(2, 0x58585858);
            c.put32(c.r(6), 0x77778888);
            return n < 2 + 4 * misses ? 0x1234ffffu : 0x12340000u;
        } else if (target == localize) {
            require(c.r(2) == toc, "import TOC");
            c.put8(c.r(3), 0);
        } else if (target == popup) {
            require(c.r(5) == 1, "retry dialog");
        } else {
            require(c.r(3) == task, "manager pointer");
            if (target == read_manager) {
                require(c.r(4) == out, "manager load stream");
                c.put16(task + 0x67b8, 0x5678);
                return loaded;
            }
        }
        return reply(st, target, n);
    }
};
} // namespace cm::checks::training
