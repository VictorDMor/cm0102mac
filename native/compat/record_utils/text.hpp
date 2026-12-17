#pragma once
#include "call.hpp"
#include "engine/records/duration.hpp"
#include "localization_format_adapter.hpp"

namespace cm::aot::record_utils {
namespace text {
using namespace engine::records;

inline void format(Call& call, Word offset, Word back) {
    auto& c = call.cpu;
    c.set(3, c.r(4));
    c.set(4, c.r(31) + offset);
    call.owned<try_modern_localization_format>(0x10727890, back);
}

inline void render(Call& call, int days, Duration duration) {
    auto& c = call.cpu;
    // The formatter consumes a variable argument list. Preserve even
    // unused argument registers and the condition at each call site.
    const auto phrase = [&](int compared, Word offset, Word back) {
        c.compare(0, days, compared);
        format(call, offset, back);
    };
    // All three intervals are positive. The old signed shift clears
    // carry and leaves the quotient in r0, before the month increment.
    const auto estimate = [&](int compared, Word offset, Word back, Word factor) {
        c.s.wr<1>(guest::reg::xer_ca, 0);
        c.set(0, Word(duration.number - (duration.phrase == Phrase::about_months)));
        c.set({{5, Word(duration.number)}, {6, factor}});
        phrase(compared, offset, back);
    };
    switch (duration.phrase) {
    case Phrase::empty:
        c.compare(0, days, 1);
        c.set(0, 0);
        c.put8(c.r(4), 0);
        return;
    case Phrase::day:
        return phrase(1, 0x124, 0x1030eaa4);
    case Phrase::days:
        return phrase(1, 0x12a, 0x1030eab4);
    case Phrase::weeks:
    case Phrase::month:
    case Phrase::months:
        c.s.wr<1>(guest::reg::xer_ca, 0);
        c.set(0, Word(duration.number - (duration.phrase != Phrase::weeks)));
        c.set(5, Word(duration.number));
        c.compare(0, duration.number, 1);
        if (duration.phrase == Phrase::weeks) return format(call, 0x144, 0x1030eb0c);
        if (duration.phrase == Phrase::month) return format(call, 0x158, 0x1030eb48);
        return format(call, 0x160, 0x1030eb58);
    case Phrase::one_day:
        return phrase(1, 0x6d, 0x1030e930);
    case Phrase::few_days:
        return phrase(6, 0x75, 0x1030e948);
    case Phrase::about_week:
        return phrase(9, 0x80, 0x1030e960);
    case Phrase::about_ten_days:
        return phrase(14, 0x8d, 0x1030e978);
    case Phrase::about_weeks:
        return estimate(28, 0x9c, 0x1030e9ac, 0x92490000);
    case Phrase::about_month:
        return phrase(40, 0xb6, 0x1030e9c4);
    case Phrase::about_months:
        return estimate(365, 0xc4, 0x1030e9fc, 0x88890000);
    case Phrase::about_year:
        return phrase(450, 0xdf, 0x1030ea14);
    case Phrase::eighteen_months:
        return phrase(630, 0xec, 0x1030ea2c);
    case Phrase::two_years:
        return phrase(910, 0xfc, 0x1030ea44);
    case Phrase::about_years:
        return estimate(910, 0x10a, 0x1030ea70, 0xb38d0000);
    }
}
} // namespace text
inline void duration_text(State& s, SemanticDependencyDispatch* services) {
    using namespace engine::records;
    Call call(s, 0x1030e880, services);
    auto& c = call.cpu;
    const int days = std::int32_t(c.r(3)), capacity = std::int32_t(c.r(5));
    call.save<32>();
    call.spill(31);
    c.compare(0, capacity, 12);
    c.set(31, c.toc(texts));
    call.spill(30);
    c.set(5, Word(days));
    c.set(30, c.toc(message));
    call.push(0x70);
    if (capacity < 12) return call.missing(0x288, 0x1030e8c0);
    const auto approximate = std::int8_t(c.r(6));
    c.set(0, Word(approximate));
    call.record(c.r(0));
    text::render(call, days, describe(days, approximate ? Wording::approximate : Wording::numeric));
    call.restore<30>(0x70, 1);
}
inline void venue_text(State& s, SemanticDependencyDispatch* services) {
    using namespace engine::records;
    Call call(s, 0x1030db50, services);
    auto& c = call.cpu;
    const auto destination = c.r(4);
    const auto capacity = std::int32_t(c.r(5));
    call.guarded_frame(destination);
    if (destination) c.compare(0, capacity, 5);
    if (!destination || capacity < 5) return call.reject({0x12c, 0x68, 0x40, 0x1030db9c});
    const auto code = std::int8_t(c.r(3));
    const auto venue = Venue(code);
    c.set({{0, Word(code)}, {3, 0}});
    c.compare(0, code, 2);
    c.put8(destination, 0);
    if (code != 2) c.compare(0, code, code < 2 ? 1 : 4);
    if (!known(venue)) return call.reject({0x14d, 0x48, 0x38, 0x1030dc6c});
    c.set(5, c.r(31) + 0x3b);
    switch (venue) {
    case Venue::home:
        text::format(call, 0x24, 0x1030dc1c);
        break;
    case Venue::away:
        text::format(call, 0x3c, 0x1030dc34);
        break;
    case Venue::neutral:
        text::format(call, 0x53, 0x1030dc4c);
        break;
    }
    call.restore<29>(0xa0, 1);
}
} // namespace cm::aot::record_utils
