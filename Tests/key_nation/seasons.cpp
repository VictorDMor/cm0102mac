#include "fixture.hpp"
#include "compat/key_nation/season.hpp"
namespace cm::checks::nations {
namespace {
constexpr Word year = 0x10192610, club_name = 0x10192350, competition_name = 0x101924b0, range_gate = 0x100c7d00,
               club_index = 0x10191fd0, competition_index = 0x10192130, buffer = fixture + 0x2000;
void season() {
    auto s = input(year);
    guest::Cpu c(*s);
    constexpr Word slot = 33;
    const auto reply = [](State& s, Word t, unsigned) {
        require((t == range_gate || t == club_index) && guest::Cpu(s).r(3) == club, "Year argument");
        return t == range_gate ? 0u : 0x12000021u;
    };
    for (Word split_year : {0u, 1u, 0xffu})
        for (Word threshold : {0u, 59u, 60u, 61u, 366u, 65535u}) {
            c.put16(row(slot) + 0x16, threshold);
            c.put8(row(slot) + 0x18, split_year);
            for (int now : {int(threshold) - 1, int(threshold), int(threshold) + 1}) {
                c.put16(today, now);
                const auto expected =
                    (split_year || threshold < 60) && int(std::int16_t(now)) < int(threshold) ? 2000 : 2001;
                auto out = suite.compare(*s, owner::season_year,
                                         {.reply = reply, .mutation = true, .repeat_unobserved = true});
                require(out->r<4>(12) == Word(expected), "Season changeover");
            }
        }
    c.put16(today + 2, 0);
    c.put16(today, 0);
    c.put8(row(slot) + 0x18, 0);
    c.put16(row(slot) + 0x16, 59);
    auto underflow = suite.compare(*s, owner::season_year, {.reply = reply, .mutation = true});
    require(underflow->r<4>(12) == UINT32_MAX, "Unsigned season decrement stays wide");
    auto changed = suite.compare(*s, owner::season_year,
                                 {.reply = reply, .change = replace_at(row(slot) + 0x16, row(slot) + 0x16, 0)});
    require(!changed->r<4>(12), "Date gate reread");
    for (unsigned stop : {1u, 2u}) suite.compare(*s, owner::season_year, {.reply = reply, .stop_at = stop});
    suite.compare(*s, owner::season_year, {.reply = [](State&, Word, unsigned) { return 1u; }, .mutation = true});
    c.set(3, 0);
    suite.compare(*s, owner::season_year, {.mutation = true});
    c.put32(toc - 0x7b80, invalid);
    suite.compare(*s, owner::season_year, {.fault = true});
}
void label(Word entry, Rewrite fn) {
    const bool by_club = entry == club_name;
    const auto subject = by_club ? club : competition;
    auto s = input(entry);
    guest::Cpu c(*s);
    c.set({{3, 0}, {4, subject}, {5, buffer}, {6, 10}});
    constexpr Word index = 5;
    const auto answer = [=](State& s, Word t, unsigned) {
        guest::Cpu c(s);
        if (t == range_gate || t == club_index || t == competition_index) {
            require(c.r(3) == subject, "Calendar target");
            if (t == range_gate) return 0u;
            require(t == (by_club ? club_index : competition_index), "Calendar query");
            return index;
        }
        require(t == format && c.r(3) == buffer, "Year formatter");
        if (c.r(4) == pool + 0x22) {
            require(c.r(7) == c.r(5) + 1 && c.r(6) == c.r(7) % 10, "Season suffix");
            c.put16(buffer + 2, c.r(6));
        } else
            require(c.r(4) == pool + 0x28, "Single year format");
        c.put16(buffer, c.r(5));
        return 0x421u;
    };
    for (Word split_year : {0u, 1u})
        for (Word explicit_year : {0u, 0xbabc0000u, 1999u, 2000u, 65535u}) {
            c.set(3, explicit_year);
            c.put8(row(index) + 0x18, split_year);
            for (Word day : {95u, 96u, 97u}) {
                c.put16(row(index) + 0x16, day);
                auto result = suite.compare(*s, fn, {.reply = answer, .mutation = true, .repeat_unobserved = true});
                const auto expected = std::uint16_t(explicit_year) ? std::uint16_t(explicit_year)
                                                                   : (split_year && day > 96 ? 2000 : 2001);
                require(result->memory.read<2>(buffer) == Word(expected) && result->r<4>(12) == 1, "Printed season");
            }
        }
    c.set(3, 0);
    auto changed = suite.compare(*s, fn, {.reply = answer, .change = replace_at(row(index) + 0x16, today, 0x008007da)});
    require(changed->memory.read<2>(buffer) == 2009, "Changed year after day read");
    for (unsigned stop = 1; stop <= (by_club ? 3u : 2u); ++stop)
        suite.compare(*s, fn, {.reply = answer, .stop_at = stop});
    c.put8(row(index) + 0x18, 0);
    suite.compare(*s, fn, {.reply = answer, .stop_on = format});
    c.put8(row(index) + 0x18, 1);
    for (Word v : {0u, 1u}) {
        if (by_club && !v) continue;
        suite.compare(*s, fn,
                      {.reply =
                           [&](State& s, Word t, unsigned n) {
                               if (t == format) return answer(s, t, n);
                               return v;
                           },
                       .mutation = true});
    }
    c.set(4, 0);
    suite.compare(*s, fn, {.reply = answer, .mutation = true});
    c.set(4, subject);
    c.put32(toc - 0x7b44, invalid);
    suite.compare(*s, fn, {.reply = answer, .fault = true});
    for (auto size : {0u, 9u, UINT32_MAX}) {
        c.set(5, size ? buffer : 0);
        c.set(6, size ? size : 10);
        for (unsigned stop = 0; stop <= 4; ++stop)
            suite.compare(*s, fn,
                          {.reply = [=](State& s, Word t, unsigned) { return alert(s, t, by_club ? 0x300 : 0x345); },
                           .stop_at = stop});
    }
}
} // namespace
void check_seasons() {
    season();
    label(club_name, owner::club_label);
    label(competition_name, owner::competition_label);
}
} // namespace cm::checks::nations
