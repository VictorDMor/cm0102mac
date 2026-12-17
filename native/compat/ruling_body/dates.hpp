#pragma once
#include "call.hpp"
#include "engine/discipline/suspension.hpp"
namespace cm::aot::ruling_body {
struct DatedRecord {
    Word address;
    std::uint16_t year;
};

// Compare the unsigned years first. The game reads the signed day
// fields only for a tie and leaves the shift carry for its caller.
inline bool pending_date(Call& call, DatedRecord current, DatedRecord target, bool reverse = false) {
    auto& c = call.cpu;
    c.compare_logical(0, reverse ? target.year : current.year, reverse ? current.year : target.year);
    calendar::Date today{0, current.year}, start{0, target.year};
    if (today.year == start.year) {
        const auto current_day = [&] {
            today.day = c.i16(current.address);
            c.set(0, Word(today.day));
        };
        const auto target_day = [&] {
            start.day = c.i16(target.address);
            c.set(4, Word(start.day));
        };
        if (reverse) {
            target_day();
            current_day();
        } else {
            current_day();
            target_day();
        }
        const auto bits = Word(today.day ^ start.day);
        call.carry(bits, 1);
        c.set(3, Word(std::int32_t(bits) >> 1));
    }
    const bool waiting = engine::discipline::pending(today, start);
    c.set(0, waiting);
    call.record(c.r(0));
    return waiting;
}
} // namespace cm::aot::ruling_body
