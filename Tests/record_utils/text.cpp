#include "fixture.hpp"
#include "compat/record_utils/text.hpp"
#include <limits>

namespace cm::checks::record_utils {
namespace {
constexpr Word venue = 0x1030db50, duration = 0x1030e880;
constexpr Word format_record = 0x10727890;
struct Expected {
    Word offset, argument;
    bool cleared = false;
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        require(n == 1 && target == format_record && c.r(3) == record && c.r(4) == pool + offset &&
                    c.r(5) == argument && c.u8(record) == (cleared ? 0 : 0xd4),
                "Record text format or argument");
        c.put32(record, 0x72656300);
        return 0;
    }
};
void venue_cases() {
    fails(*input(venue, 1, 0, 15), owner::venue_text, {0x12c, 0x68, 0x40});
    for (Word capacity : {0u, 4u, ~0u, 0x80000000u})
        fails(*input(venue, 2, record, capacity), owner::venue_text, {0x12c, 0x68, 0x40});
    for (Word code : {0u, 4u, 0x80u, 0xffu}) {
        auto s = input(venue, code, record, 5);
        guest::Cpu(*s).put8(record, 0xd4);
        auto out = check_calls(suite, *s, owner::venue_text, Alert{0x14d, 0x48, 0x38});
        require(!guest::Cpu(*out).u8(record) && !guest::Cpu(*out).u8(running), "Invalid venue clears text");
    }
    for (auto [code, offset] : {std::pair{1, 0x24}, std::pair{2, 0x3c}, std::pair{3, 0x53}}) {
        auto s = input(venue, 0x81230000 + code, record, 5);
        guest::Cpu(*s).put8(record, 0xd4);
        const auto out = check_calls(suite, *s, owner::venue_text, Expected{Word(offset), pool + 0x3b, true});
        require(guest::Cpu(*out).r(3) == 1, "Venue label result");
    }
    suite.compare(*input(venue, 2, invalid, 5), owner::venue_text, {.fault = true});
}
void duration_cases() {
    for (Word capacity : {11u, 0u, 0x80000000u, ~0u})
        fails(*input(duration, 1, record, capacity), owner::duration_text, {0x288});
    const auto sample = [](int days, Word mode, Word offset, Word number) {
        auto s = input(duration, Word(days), record, 12);
        guest::Cpu c(*s);
        c.put8(record, 0xd4);
        c.set(6, mode);
        auto result = check_calls(suite, *s, owner::duration_text, Expected{offset, number});
        guest::Cpu out(*result);
        require(out.r(3) == 1 && out.u8(record) == (days < 1 ? 0 : 0x72), "Duration string");
    };
    for (Word mode : {0u, 0x100u, 0xffu, 0x7fff0080u}) {
        const bool approximate = std::uint8_t(mode) != 0;
        sample(std::numeric_limits<int>::min(), mode, 0, 0);
        sample(0, mode, 0, 0);
        sample(1, mode, approximate ? 0x6d : 0x124, 1);
    }
    sample(2, 0, 0x12a, 2);
    sample(13, 0, 0x12a, 13);
    sample(14, 0, 0x144, 2);
    sample(42, 0x100, 0x144, 6);
    sample(43, 0, 0x158, 1);
    sample(44, 0, 0x158, 1);
    sample(45, 0, 0x160, 2);
    sample(60, 0, 0x160, 2);
    sample(2147483647, 0, 0x160, 71582788);
    sample(2, 1, 0x75, 2);
    sample(5, 1, 0x75, 5);
    sample(6, 1, 0x80, 6);
    sample(8, 1, 0x80, 8);
    sample(9, 1, 0x8d, 9);
    sample(13, 1, 0x8d, 13);
    sample(14, 1, 0x9c, 2);
    sample(27, 1, 0x9c, 3);
    sample(28, 1, 0xb6, 28);
    sample(39, 1, 0xb6, 39);
    sample(40, 1, 0xc4, 2);
    sample(60, 1, 0xc4, 3);
    sample(364, 1, 0xc4, 13);
    sample(365, 1, 0xdf, 365);
    sample(449, 1, 0xdf, 449);
    sample(450, 1, 0xec, 450);
    sample(629, 1, 0xec, 629);
    sample(630, 1, 0xfc, 630);
    sample(909, 1, 0xfc, 909);
    sample(910, 1, 0x10a, 2);
    sample(2147483647, 1, 0x10a, 5883516);
    suite.compare(*input(duration, 0, invalid, 12), owner::duration_text, {.fault = true});
}
} // namespace
void check_text() {
    venue_cases();
    duration_cases();
    for (bool label : {true, false}) {
        auto s = input(label ? venue : duration, 0, record, 1);
        guest::Cpu(*s).put8(running + 0x1b, 1);
        auto out = suite.compare(*s, label ? owner::venue_text : owner::duration_text,
                                 {.reply = label ? Alert{0x12c, 0x68, 0x40} : Alert{0x288},
                                  .change = change_byte(toc - 0x5030, toc - 0x7bac + 3, 0x1b)});
        require(guest::Cpu(*out).u8(running) == 1 && !guest::Cpu(*out).u8(running + 0x1b), "Updated stop flag address");

        // A dialog can redirect the global after venue has already
        // saved it. Only duration should clear the replacement.
        auto redirect = [label](State& state, Word entry, unsigned n) {
            if (entry == dialog) guest::Cpu(state).put32(toc - 0x7bac, running + 0x1b);
            return (label ? Alert{0x12c, 0x68, 0x40} : Alert{0x288})(state, entry, n);
        };
        out = check_calls(suite, *s, label ? owner::venue_text : owner::duration_text, redirect, false);
        guest::Cpu c(*out);
        require(c.u32(toc - 0x7bac) == running + 0x1b && c.u8(running) == !label && c.u8(running + 0x1b) == label,
                "Stop flag lookup across the dialog");
    }
}
} // namespace cm::checks::record_utils
