#pragma once
// MANAGER_MANAGER.CPP transfer block: the cells and small helpers its routines share (copied from the
// rematch block's detail header, which is another block's).
#include "guest_abi.hpp"
#include "guest_fpu.hpp"
#include "guest_values.hpp"
#include "manager_manager_detail.hpp"
#include <bit>
#include <cstdint>
#include <initializer_list>

namespace cm::aot::manager_manager::transfer {
using guest::Cpu;
namespace cell {
constexpr std::int32_t object = -0x7b7c;                       // word: the module object of the callees
constexpr std::int32_t news_desk = -0x7bf0;                    // word: the news desk
constexpr std::int32_t today = -0x7b80, event_date = -0x7a9c;  // record: a date {day i16, year u16, byte}
constexpr std::int32_t pool = -0x536c;                         // doubles
constexpr std::int32_t holds = -0x7484;                        // word: the object 0x1070c3f0 asks
constexpr std::int32_t rivals = -0x7ba0;                       // word: the object 0x1018c340 asks
constexpr std::int32_t clubs = -0x7be8;                        // word: club table base
constexpr std::int32_t deal_cell = -0x7b78;                    // word: where 0x10082f20's result is left
constexpr std::int32_t tactics = -0x7b40;                      // word: the object 0x103f43b0 asks
constexpr std::int32_t employer = -0x7ab8;                     // word: the object 0x10103510 asks
}
namespace pool {
constexpr std::uint32_t magic = 0x38, scale = 0x60, price_scale = 0x160;
}
namespace club {  // 0x248 bytes
constexpr std::uint32_t id = 0, owner = 0x80, reputation = 0x1ec;
}
namespace row {  // the club's row in the table (0x4c bytes)
constexpr std::uint32_t size = 0x4c, rating = 6, second = 0x14, third = 0x16;
}

inline std::int8_t i8(std::uint32_t v) { return std::int8_t(v); }
inline std::uint32_t out(Cpu& c, std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> args) {
    unsigned n = 3;
    for (const auto value : args) c.set(n++, value);
    c.call(target, back);
    return c.r(3);
}
// The event date against today's, the way the original tests it: the halfword at +2 unsigned first, then, when
// they are equal, the one at +0 by the xor/shift sequence (a signed "greater").
inline bool event_after_today(const Cpu& c) {
    const auto other = c.toc(cell::event_date), today = c.toc(cell::today);
    const auto other_year = c.u16(other + 2), today_year = c.u16(today + 2);
    if (other_year > today_year) return true;
    if (other_year < today_year) return false;
    const auto a = std::uint32_t(std::int32_t(c.i16(other))), b = std::uint32_t(std::int32_t(c.i16(today)));
    const auto x = a ^ b;
    const auto r = std::uint32_t(std::int32_t(x) >> 1) - (x & a);
    return (r >> 31) != 0;
}
// An int-to-double through the bias constant (the magic word less the pool's), as the original makes it.
inline double to_double(guest::Fpu& fpu, const Cpu& c, std::uint32_t pool_at, std::int32_t x) {
    const auto bits = (std::uint64_t(0x43300000) << 32) | (std::uint32_t(x) ^ 0x80000000u);
    return fpu.fsub(std::bit_cast<double>(bits), c.f64(pool_at + pool::magic));
}
// (scale * (reputation - magic))^2 truncated to an integer: what the club's price is held against.
inline std::int32_t price_limit(Cpu& c, std::uint32_t pool_at, std::uint32_t club_record) {
    guest::Fpu fpu(c);
    auto f = to_double(fpu, c, pool_at, c.i16(club_record + club::reputation));
    f = fpu.fmul(c.f64(pool_at + pool::scale), f);
    f = fpu.fmul(f, f);
    return std::int32_t(fpu.fctiwz(0, f));
}
// A halfword of the row, less `amount` (wrapping, as the original's lha/subi/sth).
inline void cut(Cpu& c, std::uint32_t at, std::uint32_t amount) {
    c.put16(at, std::uint32_t(std::int32_t(c.i16(at))) - amount);
}
}
