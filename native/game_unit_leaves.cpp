// GAME.CPP block `leaves`: small queries over bytes and halfwords, the two qsort comparators of the unit's tables and two thin
// callbacks (the watched-fixtures advance and a person search over a slot table). Callers' varargs calls spill r3-r10 and the
// sort reads r3 only, so each routine leaves the volatile registers it writes as the original does on every path; the
// checker compares r4-r10.
#include "database.hpp"
#include "game_unit_detail.hpp"

namespace cm::aot::game_unit {
namespace {
// The compiler's division of a word by 365: the high word of the product with 0xb38cf9b1, plus the dividend, shifted right
// by 8 (arithmetically), plus the sign bit of that; the remainder is the dividend less 365 times the quotient. For every word
// this is the truncating division. `sign` is the bit the correction adds, which the original leaves in a register.
struct Division {
    std::int32_t remainder;
    std::uint32_t sign;
};
Division divide_by_365(std::int32_t dividend) {
    const auto high = std::int32_t((std::int64_t(std::int32_t(0xb38cf9b1u)) * dividend) >> 32);
    const auto shifted = std::int32_t(std::uint32_t(high) + std::uint32_t(dividend)) >> 8;
    const auto sign = std::uint32_t(shifted) >> 31;
    const auto quotient = std::uint32_t(shifted) + sign;
    return {std::int32_t(std::uint32_t(dividend) - quotient * 365u), sign};
}
inline std::uint32_t word(std::int32_t value) { return std::uint32_t(value); }
}

std::int8_t add_clamped(Cpu& c, std::int8_t value, std::int8_t change, std::int8_t minimum, std::int8_t maximum) {
    const auto sum = std::int16_t(std::int32_t(value) + std::int32_t(change));
    // A sum below the minimum answers the minimum; otherwise the smaller of the sum and the maximum.
    std::int16_t clamped;
    if (std::int32_t(minimum) > std::int32_t(sum)) clamped = minimum;
    else clamped = std::int32_t(maximum) >= std::int32_t(sum) ? sum : std::int16_t(maximum);
    c.set(4, word(clamped));
    return std::int8_t(clamped);
}

std::int32_t compare_halfwords(Cpu& c, std::uint32_t first, std::uint32_t second) {
    const auto a = std::int32_t(c.i16(first));
    const auto b = std::int32_t(c.i16(second));
    c.set(4, word(b));
    return std::int32_t(word(a) - word(b));
}

std::int32_t compare_records_by_pair(Cpu& c, std::uint32_t first_slot, std::uint32_t second_slot) {
    const auto a = c.u32(first_slot);
    c.set(5, a);
    const auto b = c.u32(second_slot);
    c.set(4, b);
    const auto a_key = std::int32_t(c.i16(a + 4)), b_key = std::int32_t(c.i16(b + 4));
    if (a_key != b_key) return std::int32_t(word(a_key) - word(b_key));
    return std::int32_t(word(std::int32_t(c.i16(a + 6))) - word(std::int32_t(c.i16(b + 6))));
}

bool day_in_three_part_cycle(Cpu& c, std::int16_t day, std::uint32_t source) {
    const auto dividend = c.i32(source);
    c.set(8, word(dividend));
    // Three successive remainders, each of the previous plus 120 (0x78).
    const auto first = sext16(word(divide_by_365(dividend).remainder));
    c.set(7, word(first));
    const auto second = sext16(word(divide_by_365(first + 0x78).remainder));
    c.set(6, word(second));
    const auto third_division = divide_by_365(second + 0x78);
    const auto third = sext16(word(third_division.remainder));
    c.set(5, word(third));
    c.set(4, third_division.sign);
    const auto wanted = std::int32_t(day);
    if (wanted == first) return true;
    c.set(4, word(wanted));
    return wanted == second || wanted == third;
}

bool is_marker_value(Cpu&, std::int16_t value) {
    return value == 0 || value == 0x50 || value == 0xad || value == 0xfa;
}

std::uint32_t advance_watched_fixtures(Cpu& c) {
    const auto cell = c.toc(toc::fixture_queue);
    save_link(c);
    c.set(3, cell);
    const auto queue = c.u32(cell);
    if (queue == 0) return cell;
    // The callee runs on the original's frame: `stwu r1,-0x40(r1)` (the back chain is its first word).
    const auto caller_sp = c.sp();
    c.put32(caller_sp - watched_frame_size, caller_sp);
    c.set(1, caller_sp - watched_frame_size);
    c.set(3, queue);
    c.set(4, 0);
    c.call(callee::advance_watched, call_site::advance_watched);
    // The epilogue: the stack pointer back, the link register from the slot the prologue wrote.
    c.set(1, caller_sp);
    c.set_lr(c.u32(caller_sp + 8));
    return c.r(3);
}

std::uint32_t first_disliked_in_slots(Cpu& c, std::uint32_t table, std::uint32_t person) {
    if (c.u32(person + database::person::preferences) == 0) return 0;
    for (std::uint32_t index = 0; index < slot_table::count; ++index) {
        const auto occupant = c.u32(table + slot_table::first + 4 * index);
        if (occupant == person || occupant == 0) continue;
        // The query is database::dislikes_person(other = the occupant, person), 0x100d9580, called with r3 and r4 set.
        c.set(3, occupant);
        c.set(4, person);
        if (database::dislikes_person(c, occupant, person)) return occupant;
    }
    return 0;
}
}
