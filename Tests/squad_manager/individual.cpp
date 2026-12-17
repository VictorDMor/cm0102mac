#include "fixture.hpp"
#include "compat/squad_manager/individual.hpp"

namespace cm::checks::squads {
namespace {
constexpr Word root = 0x104ad840, clear = 0x10778300, list = 0x100d06f0, sort = 0x10768300;
constexpr Word read = 0x104add10, write = 0x104ade40, absolute = 0x10775540, managed = 0x1014c2e0;
constexpr Word people = fixture + 0x2800, outstanding = cells + 0x10, calls = cells + 0x14,
               comparator = fixture + 0x4800;
constexpr Word number = 0x40;
constexpr std::uint64_t full = (UINT64_C(1) << 50) - 1;
Word slot(Word i) {
    return people + i * 0x60;
}
auto selection(std::uint64_t in_use, std::initializer_list<Word> strengths = {}) {
    auto s = input(root);
    guest::Cpu c(*s);
    c.set({{4, club}, {5, person}});
    c.put32(toc - 0x7be4, cells);
    c.put32(toc - 0x7980, comparator);
    c.put32(cells, 100);
    c.put32(person, 99);
    c.put32(person + 0x14, player);
    for (auto field : strengths) c.put8(player + field, 15);
    for (Word i = 0; i < 50; ++i) {
        auto p = slot(i);
        c.put32(p, i);
        c.put32(p + 0x14, player);
        // Each fixture player has an independent contract byte.
        if ((in_use >> i) & 1) c.put8(p + number, (i & 1) ? Word(-1) - i : i + 1);
    }
    return s;
}

struct Offer {
    bool human = false, decline_later = false, roster = false, overrun = false;
    Word operator()(State& s, Word t, unsigned) const {
        guest::Cpu c(s);
        const auto sp = c.sp();
        switch (t) {
        case clear: {
            const bool choices = c.r(5) == 5;
            require(c.r(3) == sp + (choices ? 0x38 : 0x40) && c.r(4) == (choices ? Word(-1) : 0) &&
                        c.r(5) == (choices ? 5u : 50u),
                    "Number map bounds");
            for (Word i = 0; i < c.r(5); ++i) c.put8(c.r(3) + i, choices && overrun ? i : c.r(4));
            if (choices && roster) c.set(24, 0);
            return c.r(3);
        }
        case list:
            require(c.r(3) == club && c.r(4) == sp + 0x74 && !c.r(5), "Candidate list");
            for (Word i = 0; i < 50; ++i) c.put32(c.r(4) + 4 * i, slot(i));
            return 50;
        case sort:
            require(c.r(3) == sp + 0x74 && c.r(4) == 50 && c.r(5) == 4 && c.r(6) == comparator, "Number order");
            if (roster) c.put32(c.r(3) + 4 * 3, 0);
            return 0;
        case read:
            require(c.r(3) == controller && c.r(5) == club, "Number lookup club");
            return c.r(4) ? c.u8(c.r(4) + number) : 0;
        case absolute:
            return std::int32_t(c.r(3)) < 0 ? 0u - c.r(3) : c.r(3);
        case managed:
            require(c.r(3) == club && !c.r(4) && c.r(5) == 1 && !c.r(6) && !c.r(7), "Human club query");
            return 0x25800u + human;
        case write:
            require(c.r(3) == controller && c.r(5) == club, "Number update club");
            c.put32(calls, c.u32(calls) + 1);
            c.put32(outstanding, c.r(6));
            if (!(decline_later && (c.lr() == 0x104adc08 || c.lr() == 0x104adc24))) c.put8(c.r(4) + number, c.r(6));
            return 0;
        default:
            throw std::runtime_error("Unexpected number dependency");
        }
    }
};
void choices() {
    const auto offer = [](std::uint64_t used, std::initializer_list<Word> ratings, int expected, bool reject = false) {
        auto s = selection(used, ratings);
        for (bool human : {false, true}) {
            auto out = suite.compare(*s, owner::assign_remaining,
                                     {.reply = Offer{human, reject}, .mutation = true, .repeat_unobserved = true});
            guest::Cpu c(*out);
            require(c.u32(outstanding) == Word(human ? expected : -expected) &&
                        c.u8(person + number) == std::uint8_t(c.u32(outstanding)),
                    "Signed number selection");
            require(c.u32(calls) == (reject ? 2u : unsigned(expected != 0)), "Unexpected number retries");
        }
    };
    offer(0, {15, 17, 23}, 1);
    offer(0, {17, 23, 24}, 2);
    offer(0, {16, 24}, 3);
    offer(0, {17}, 4);
    offer(8, {16}, 5);
    offer(24, {17}, 6);
    offer(0, {19}, 6);
    offer(32, {18}, 7);
    offer(96, {20}, 8);
    offer(0, {21}, 8);
    offer(0x380, {21}, 11);
    offer(0x780, {21}, 12);
    offer(0, {}, 12);
    offer(0xfff, {}, 13);
    offer(0, {}, 11, true);
    offer(full ^ 4, {}, 3);
    offer(full, {}, 0);
}
void controls() {
    auto s = selection(0, {15});
    guest::Cpu c(*s);
    c.set(5, 0);
    suite.compare(*s, owner::assign_remaining, {.mutation = true});
    c.set(5, person);
    c.put32(person, 100);
    suite.compare(*s, owner::assign_remaining, {.reply = Offer{}, .mutation = true});
    c.put32(person, 99);
    c.put8(person + number, 12);
    suite.compare(*s, owner::assign_remaining, {.reply = Offer{}, .mutation = true});
    c.put8(person + number, 0);
    for (const auto service : {clear, list, sort, read, absolute, managed, write})
        suite.compare(*s, owner::assign_remaining, {.reply = Offer{}, .stop_on = service});
    c.put32(person + 0x14, invalid);
    suite.compare(*s, owner::assign_remaining, {.reply = Offer{}, .fault = true});
    c.put32(person + 0x14, player);
    c.put32(toc - 0x7be4, invalid);
    suite.compare(*s, owner::assign_remaining, {.reply = Offer{}, .fault = true});
}
void callbacks() {
    auto s = selection(0);
    guest::Cpu c(*s);
    c.put32(slot(1) + 0x14, 0);
    c.put32(slot(2), 100);
    c.put32(slot(0) + 0x14, player + 100);
    c.put8(player + 100 + 17, 15);
    auto out = suite.compare(*s, owner::assign_remaining,
                             {.reply = Offer{true, false, true}, .mutation = true, .repeat_unobserved = true});
    guest::Cpu after(*out);
    require(after.u8(slot(0) + number) == 4 && !after.u8(slot(1) + number) && !after.u8(slot(2) + number) &&
                !after.u8(slot(3) + number) && after.u8(slot(4) + number) == 5,
            "Retain preceding defender preferences");
    suite.compare(*s, owner::assign_remaining,
                  {.reply = Offer{}, .change = [](State& s, Effects& e, Word at, unsigned) {
                       if (!e.mutated && at == slot(0) + 0x14) {
                           e.mutated = true;
                           guest::Cpu(s).set(4, 0);
                       }
                   }});
    auto modified = selection(31);
    suite.compare(*modified, owner::assign_remaining, {.reply = Offer{false, false, false, true}, .mutation = true});
}
} // namespace
void check_individual() {
    choices();
    controls();
    callbacks();
    suite.report(root, 305, {clear, list, sort, read, write, absolute, managed});
}
} // namespace cm::checks::squads
