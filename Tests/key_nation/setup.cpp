#include "fixture.hpp"
#include "compat/key_nation/setup.hpp"
namespace cm::checks::nations {
namespace {
constexpr Word countries = fixture + 0x2300, continents = countries + 4, definitions = countries + 8;
constexpr Word clear = 0x10778300, civil = 0x107156f0, returned = fixture + 0x2751;
constexpr Word cell(int slot) {
    return fixture + 0x3000 + (slot + 0x7b70);
}
void populate(guest::Cpu& c) {
    // Distinct indices for every database cell reveal swapped TOC loads.
    for (int slot = -0x7b70; slot <= -0x6800; slot += 4) {
        if (slot == -0x7b44) continue;
        c.put32(toc + slot, cell(slot));
        c.put32(cell(slot), Word(slot + 0x7b70) / 4);
    }
    c.put32(toc - 0x7b98, countries);
    c.put32(toc - 0x7520, continents);
    c.put32(toc - 0x7bbc, definitions);
    c.put32(countries, 0x91000000);
    c.put32(continents, 0x92000000);
    c.put32(definitions, 0x93330000);
    for (unsigned i = 0; i < 34; ++i) {
        c.put32(toc - 0x643c - 4 * i, 0x78000000 + 8 * i);
        c.put32(row(i) + 0x14, 0x12345678);
    }
}
Word reply(State& s, Word t, unsigned n) {
    guest::Cpu c(s);
    if (n == 1) {
        require(t == clear && c.r(3) == table && !c.r(4) && c.r(5) == 0xa18, "Initialize 34 calendars");
        for (unsigned i = 0; i < 34; ++i) c.put32(row(i) + 0x14, 0);
        return table;
    }
    require(t == civil && n <= 101 && c.r(3) == c.sp() + 0x350 - 8 * (n - 2), "Date scratch slot");
    require(c.r(4) > 0 && c.r(4) <= 31 && c.r(5) < 12 && c.r(6) <= 65535 &&
                (c.r(7) == UINT32_MAX || c.r(7) == 5 || c.r(7) == 6),
            "Civil date parameters");
    c.put16(c.r(3), -int(n));
    c.put16(c.r(3) + 2, c.r(6));
    c.put8(c.r(3) + 4, n);
    // A changeover consumes the returned pointer. Both season boundaries
    // instead copy from the scratch argument, even if it differs.
    c.put16(returned, 0x4000 + n);
    return returned;
}
void success(State& s) {
    guest::Cpu c(s);
    for (Word year : {0u, 1u, 1999u, 2000u, 2001u, 2004u, 65535u}) {
        c.put16(today + 2, year);
        auto out = suite.compare(s, owner::setup, {.reply = reply, .mutation = true, .repeat_unobserved = true});
        guest::Cpu v(*out);
        require(v.r(3) == 1, "Calendar setup");
        for (unsigned i = 0; i < 34; ++i) {
            const unsigned first = i < 2 ? 2 + 2 * i : 3 * i;
            require(v.u32(row(i) + 8) == 0x78000000 + 8 * i && v.i16(row(i) + 0x2c) == -int(first) &&
                        v.i16(row(i) + 0x3c) == -int(first + 1) &&
                        v.u16(row(i) + 0x16) == (i < 2 ? 0 : 0x4000 + first + 2),
                    "Calendar fields");
        }
        require(v.u16(row(11) + 0x2e) == std::uint16_t(year + 1) && v.u16(row(11) + 0x3e) == std::uint16_t(year + 1) &&
                    v.u16(row(22) + 0x2e) == std::uint16_t(year + 1) && v.u16(row(22) + 0x3e) == year,
                "Season crossing");
        require(v.u32(row(14) + 0x24) && !v.u32(row(15) + 0x24) && v.u32(row(16) + 0x24), "Secondary definitions");
    }
    auto changed =
        suite.compare(s, owner::setup, {.reply = reply, .on_write = replace_at(row(0) + 0x2c, today, 0x000107df)});
    require(changed->memory.read<2>(row(0) + 0x2e) == 65535 && changed->memory.read<2>(row(0) + 0x3e) == 2015,
            "Live year");
    auto shifted =
        suite.compare(s, owner::setup, {.reply = reply, .change = replace_at(cell(-0x7a10), countries, 0x4000)});
    require(shifted->memory.read<4>(row(14)) == 0x4000 + 0x128 * c.u32(cell(-0x7a10)), "Updated database base");
    for (unsigned n = 1; n <= 101; ++n) suite.compare(s, owner::setup, {.reply = reply, .stop_at = n});
}
void faults(State& s) {
    guest::Cpu c(s);
    for (int slot :
         {-0x7a70, -0x7a30, -0x6b98, -0x68f8, -0x7970, -0x7508, -0x6b84, -0x7b68, -0x691c, -0x6988, -0x68dc, -0x6af0}) {
        c.put32(toc + slot, invalid);
        suite.compare(s, owner::setup, {.reply = reply, .fault = true});
        c.put32(toc + slot, cell(slot));
    }
    for (unsigned i : {0u, 1u, 2u, 3u, 4u, 5u, 7u, 8u, 11u, 14u, 15u, 16u, 17u, 22u, 33u}) {
        c.put32(toc - 0x7b44, fixture + 0x6000 - 0x30 - i * 76);
        suite.compare(s, owner::setup,
                      {.reply =
                           [](State& s, Word t, unsigned n) {
                               if (n == 1) return guest::Cpu(s).r(3);
                               return reply(s, t, n);
                           },
                       .fault = true});
    }
}
} // namespace
void check_setup() {
    auto s = input(0x10190180);
    guest::Cpu c(*s);
    populate(c);
    c.put32(countries, 0);
    for (unsigned stop = 0; stop <= 4; ++stop) {
        auto failure = suite.compare(
            *s, owner::setup,
            {.reply = [](State& s, Word t, unsigned) { return alert(s, t, 0x36, 0x360, 0x358); }, .stop_at = stop});
        if (!stop)
            require(!failure->r<4>(12) && !failure->memory.read<1>(running) &&
                        failure->memory.read<4>(table + 0x14) == 0x12345678,
                    "Missing nations");
    }
    c.put32(countries, 0x91000000);
    success(*s);
    faults(*s);
}
} // namespace cm::checks::nations
