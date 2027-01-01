#pragma once
#include "group.hpp"
#include "compat/domestic_awards/registration.hpp"

namespace cm::aot::tournament_awards {
using domestic_awards::AwardSpec;
using domestic_awards::Prize;
using domestic_awards::Registration;
using domestic_awards::RegistrationFrame;

// The World Cup binds both prizes to one competition. The other
// groups select across competitions and pass the unbound ID (-1).
inline constexpr RegistrationFrame cupFrame{
    0x1044c870, 0x90, 27, 28, 30, 29, 0, 25, 26, 0x1044c8b0, 93, 0x15, 0x50,
    {{{31, -0x7bc0}, {25, -0x7ba8}, {26, -0x49f4}}}};
inline constexpr AwardSpec cupPrizes[]{
    {0x1044c920, 0x1044c968, Prize::annual, -0x6de0, -0x7bc0, 9000, 7000, 0, 1, 1},
    {0x1044c978, 0x1044c9b8, Prize::team, -0x6de4, -0x7bc0, 8500, 6750, 0, 0, 1},
};

inline constexpr RegistrationFrame europeanFrame{
    0x105e4e60, 0x90, 28, 29, 31, 30, 0, 26, 27, 0x105e4e9c, 96, 0x14, 0x50,
    {{{26, -0x7ba8}, {27, -0x42d4}}}};
inline constexpr AwardSpec europeanPrizes[]{
    {0x105e4f0c, 0x105e4f54, Prize::annual, -0x6eec, 0, 8000, 7000, 1, 0, 1},
    {0x105e4f64, 0x105e4fac, Prize::annual, -0x6ef0, 0, 8000, 7000, 1, 0, 1},
    {0x105e4fbc, 0x105e5004, Prize::annual, -0x6ef4, 0, 8000, 7000, 1, 0, 1},
    {0x105e5014, 0x105e5058, Prize::annual, -0x6ef8, 0, 8000, 7000, 1, 0, 1},
};

inline constexpr RegistrationFrame legacyFrame{
    0x106b2de0, 0xa0, 28, 29, 31, 30, 0, 26, 27, 0x106b2e1c, 98, 0x1d, 0x50,
    {{{26, -0x7ba8}, {27, -0x4190}}}};
inline constexpr AwardSpec legacyPrizes[]{
    {0x106b2eac, 0x106b2ef8, Prize::annual, -0x6ba0, 0, 9000, 8000, 1, 0, 1},
    {0x106b2f08, 0x106b2f50, Prize::annual, -0x6ba4, 0, 9000, 8000, 1, 0, 1},
    {0x106b2f60, 0x106b2fa8, Prize::annual, -0x6bb0, 0, 7000, 5250, 1, 0, 1},
    {0x106b2fb8, 0x106b3000, Prize::annual, -0x6ba8, 0, 9000, 8000, 1, 0, 1},
    {0x106b3010, 0x106b3054, Prize::annual, -0x6bac, 0, 7000, 6000, 1, 0, 1},
};

inline void registerWorldCup(State& s, Port* port) {
    Registration book(s, cupFrame, port);
    book.begin<25>(2);
    if (book.allocate(2)) book.append(cupPrizes, 0);
    book.end<25>();
}

inline void registerEurope(State& s, Port* port) {
    Registration book(s, europeanFrame, port);
    book.begin<26>(4);
    if (book.allocate(4)) book.append(europeanPrizes, 0);
    book.end<26>();
}

// The first international award receives a 17-byte selection descriptor
// by address. Its three padding bytes keep their previous stack contents.
inline void registerLegacy(State& s, Port* port) {
    Registration book(s, legacyFrame, port);
    book.begin<26>(5);
    if (book.allocate(5)) {
        auto& c = book.c;
        constexpr auto first = legacyPrizes[0];
        const auto criteria = c.sp() + 0x70;
        c.set({{4, Word(-1)}, {3, 5}, {0, 10}});
        c.put8(criteria, 5);
        c.set(3, Word(first.type));
        for (Word i = 4; i <= 12; i += 4) c.put32(criteria + i, Word(-1));
        c.put8(criteria + 16, 10);
        book.owned<try_modern_cpp_object_storage>(0x10773520, first.allocation);
        c.set(26, c.r(3));
        book.record(c.r(26));
        if (c.r(26)) {
            c.set({{0, criteria}, {5, 0}});
            c.put32(c.sp() + 0x38, criteria);
            c.set(0, first.flag);
            c.set(6, c.toc(first.title));
            c.set(4, c.r(31));
            c.put32(c.sp() + 0x3c, first.option);
            c.set({{7, first.localWeight}, {8, first.worldWeight}});
            c.put32(c.sp() + 0x40, c.r(29));
            c.set({{9, Word(-1)}, {10, first.mode}, {30, 1}});
            c.put32(c.sp() + 0x44, first.flag);
            c.set(6, c.u32(c.r(6)));
            book.owned<try_modern_year_award>(0x1044cad0, first.construction);
        }
        c.set(4, c.u32(book.group().awards()));
        c.set(3, Word(legacyPrizes[1].type));
        c.put32(c.r(4), c.r(26));
        book.append(std::span(legacyPrizes).subspan(1), 1);
    }
    book.end<26>();
}
} // namespace cm::aot::tournament_awards
