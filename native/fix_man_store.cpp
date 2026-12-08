// FIX_MAN.CPP block 1a: the fixture store's core (tools/fix_man_audit.py). The lists of a season object by day, slot and
// competition kind, the chain walk to another year's object, the clubs' last fixture dates and two small queries.
// Native-first; frames only where a call, an assertion or a reader of the stack contract needs the original's (fix_man.hpp).
#include "fix_man.hpp"
#include "fix_man_adapter.hpp"
#include "fix_man_detail.hpp"
#include <optional>

namespace cm::aot::fix_man {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;

constexpr std::uint32_t fixture_bytes = fixture::size;  // what a list keeps of a fixture
constexpr std::uint32_t season_bytes = season::size;

// What differs between the four chain walks: the return addresses of their three calls and their assertion.
struct ChainSite {
    std::uint32_t after_retarget, after_allocate, after_construct;
    std::uint32_t assertion_at, name, extension, line;
};
constexpr ChainSite list_site{0x1048a4b8, 0x1048a4c4, 0x1048a4dc, 0x1048a500, 0x40, 0x38, 0x680};    // season_list
constexpr ChainSite remove_site{0x1048a1e4, 0x1048a1f0, 0x1048a208, 0x1048a22c, 0x40, 0x38, 0x5ee};  // remove_fixture
constexpr ChainSite add_site{0x104896f0, 0x104896fc, 0x10489714, 0x10489738, 0x48, 0x38, 0x3ff};     // add_fixture
constexpr ChainSite find_site{0x1048ade8, 0x1048adf4, 0x1048ae0c, 0x1048ae30, 0x40, 0x38, 0x7ce};    // find_fixture

// The season object after `object` in the chain, once it holds `year` (a register word: masked for the comparison, whole
// in the calls): the next object re-targeted to the year when it holds another one, created (allocated and constructed
// with `object` as its predecessor) when there is none. Nothing when it cannot be created: the assertion has run.
// `set_registers` puts the callers' registers where the original holds them (the file imports behind the re-targeting and the
// construction see them: the replay's import digest hashes r13-r31); its argument is the allocation result, which the
// original keeps in one of them from the allocation on, and nothing before it.
template <class SetRegisters>
std::optional<std::uint32_t> season_after(Cpu& c, const Frame& frame, std::uint32_t object, std::uint32_t year, const ChainSite& site,
                                          SetRegisters&& set_registers) {
    const auto next = c.u32(object + season::next);
    if (next == 0 || (year & 0xffff) != c.u16(next + season::year)) {
        set_registers(std::nullopt);
        if (next != 0) {
            c.link(site.after_retarget);
            season_retarget(c, next, year);
        } else {
            c.set(3, season_bytes);
            c.call(routine::allocate, site.after_allocate);
            const auto created = c.r(3);
            set_registers(created);
            if (created != 0) {
                c.link(site.after_construct);
                season_construct(c, created, year, object, 0);
            }
            c.put32(object + season::next, created);
            if (c.u32(object + season::next) == 0) {
                assertion(c, frame, site.assertion_at, site.name, site.extension, site.line, {});
                return std::nullopt;
            }
        }
    }
    return c.u32(object + season::next);
}

// The list a fixture belongs to in the season object of its year: its competition's kind (COMP.CPP 0x10451800, a signed
// byte, which reads the fixture as its second argument: the original's r4 still holds it there), its day and slot.
// `after_kind` is the address after the original's call of the kind.
std::uint32_t fixture_list(Cpu& c, std::uint32_t object, std::uint32_t match, std::uint32_t after_kind) {
    c.set({{3, c.u32(match + fixture::record)}, {4, match}});
    c.call(routine::competition_kind, after_kind);
    return day_list(c, object, c.u16(match + fixture::day), c.u8(match + fixture::day_slot), std::int8_t(c.r(3)));
}

// One club's date entry (a halfword: the year of its last fixture in the low 15 bits, the top bit set when that year is
// not 2001) takes the fixture's year when it is later; an entry without a year takes it whatever it is.
void note_year(Cpu& c, std::uint32_t entry, std::uint32_t year) {
    if ((c.u16(entry) & 0x7fff) == 0) {
        c.put8(entry, year == 0x7d1 ? c.u8(entry) & 0x7f : c.u8(entry) | 0x80);
        c.put16(entry, (year & 0x7fff) | (c.u16(entry) & 0x8000));
        return;
    }
    if ((c.u8(entry) & 0x80) && year == 0x7d1) c.put8(entry, c.u8(entry) & 0x7f);
    const auto current = c.u16(entry);
    if (year > (current & 0x7fffu)) c.put16(entry, (year & 0x7fff) | (current & 0x8000));
}
// The address of a club's date entry: its index times two in the array the cell holds.
std::uint32_t date_entry(Cpu& c, std::uint32_t index) { return c.u32(c.toc(toc::club_dates)) + index * 2; }
}

std::uint32_t season_list(Cpu& c, std::uint32_t object, std::uint32_t year, std::uint32_t day, std::uint32_t slot, std::uint32_t kind) {
    // Its prologue image (r24-r31, LR, back chain) is read later by GAME.CPP 0x10127698 and MAIN.CPP 0x107795a0.
    Frame frame(c, 0x1048a430, 0x80, {.first_gpr = 24});
    if ((year & 0xffff) == c.u16(object + season::year)) return day_list(c, object, day & 0xffff, slot & 0xff, std::int8_t(kind));
    const auto next = season_after(c, frame, object, year, list_site, [&](std::optional<std::uint32_t> made) {
        if (made) c.set(24, *made);
        c.set({{25, year}, {26, day}, {27, slot}, {28, kind}, {29, buffer(c)}, {30, pool(c)}, {31, object}});
    });
    if (!next) return 0;
    c.link(0x1048a560);
    return season_list(c, *next, year, day, slot, kind);
}

std::uint32_t list_at_date(Cpu& c, std::uint32_t date, std::uint32_t slot, std::uint32_t kind) {
    Frame frame(c, 0x1048d420, 0x40, {});
    const auto object = c.u32(c.toc(toc::manager));
    const auto day = c.u16(date);
    const auto year = c.u16(date + 2);
    c.link(0x1048d44c);
    return season_list(c, object, year, day, slot, kind);
}

bool remove_fixture(Cpu& c, std::uint32_t object, std::uint32_t match) {
    Frame frame(c, 0x1048a140, 0x80, {.first_gpr = 27});
    const auto year = c.u16(match + fixture::year);
    if (year == c.u16(object + season::year)) {
        const auto entries = fixture_list(c, object, match, 0x1048a178);
        c.set({{3, entries}, {4, match}});
        c.call(list::remove, 0x1048a1a4);
        return std::int8_t(c.r(3)) != 0;
    }
    const auto next = season_after(c, frame, object, year, remove_site, [&](std::optional<std::uint32_t> made) {
        if (made) c.set(27, *made);
        c.set({{28, object}, {29, match}, {30, buffer(c)}, {31, pool(c)}});
    });
    if (!next) return false;
    c.link(0x1048a280);
    return remove_fixture(c, *next, match);
}

void add_fixture(Cpu& c, std::uint32_t object, std::uint32_t match) {
    // Its prologue image (r26-r31) is read later by 0x10489900 at its sp+256.
    Frame frame(c, 0x10489600, 0xa0, {.first_gpr = 26});
    const auto year = c.u16(match + fixture::year);
    if (year == c.u16(object + season::year)) {
        const auto entries = fixture_list(c, object, match, 0x1048963c);
        c.set({{3, entries}, {4, match}, {5, fixture_bytes}});
        c.call(list::append, 0x1048966c);
        if (c.r(3) == 0)
            assertion(c, frame, 0x10489688, 0x68, 0x40, 0x3eb,
                      {{27, match}, {28, pool(c)}, {29, object}, {30, flag(c)}, {31, buffer(c)}});
        return;
    }
    const auto next = season_after(c, frame, object, year, add_site, [&](std::optional<std::uint32_t> made) {
        if (made) c.set(26, *made);
        c.set({{27, match}, {28, pool(c)}, {29, object}, {30, flag(c)}, {31, buffer(c)}});
    });
    if (!next) return;
    c.link(0x10489784);
    add_fixture(c, *next, match);
}

std::uint32_t find_fixture(Cpu& c, std::uint32_t object, std::uint32_t match) {
    Frame frame(c, 0x1048ad10, 0x80, {.first_gpr = 27});  // before the test, as the original's prologue
    if (match == 0) return 0;
    const auto year = c.u16(match + fixture::year);
    if (year == c.u16(object + season::year)) {
        const auto entries = fixture_list(c, object, match, 0x1048ad54);
        c.put32(entries + list::cursor, c.u32(entries + list::head));
        for (;;) {
            c.set(3, entries);
            c.call(list::next, 0x1048adb0);
            const auto item = c.r(3);
            if (item == 0) return 0;
            c.set({{3, item}, {4, match}, {5, fixture_bytes}});
            c.call(routine::compare, 0x1048ad94);
            if (c.r(3) == 0) return item;
        }
    }
    const auto next = season_after(c, frame, object, year, find_site, [&](std::optional<std::uint32_t> made) {
        if (made) c.set(27, *made);
        c.set({{28, object}, {29, buffer(c)}, {30, pool(c)}, {31, match}});
    });
    if (!next) return 0;
    c.link(0x1048ae84);
    return find_fixture(c, *next, match);
}

std::uint32_t day_kind(Cpu& c, std::uint32_t competition, std::int16_t weekday) {
    const auto record = competition != 0 ? c.u32(competition + competition_object::record) : 0;
    if (record != 0) {
        const auto nation = c.u32(record + competition_record::nation);
        for (const auto cell : weekend_nation::cells)
            if (nation == c.u32(c.toc(cell))) return weekday == 6 ? 1 : 2;
    }
    return weekday == 6 || weekday == 5 ? 1 : 2;
}

std::uint32_t national_team_byte(Cpu& c, std::uint32_t competition) {
    constexpr std::uint32_t none = 0xffffffff;
    const auto record = c.u32(competition + competition_object::national_record);
    if (record == 0) return none;
    // The row of the other nation of the pair: the competition's nation is one of the two, the row is the other's.
    const auto nation = c.u32(record + competition_record::nation);
    const auto first = c.u32(c.toc(national_team::nation_a));
    const auto second = c.u32(c.toc(national_team::nation_b));
    std::uint32_t wanted;
    if (nation == first) wanted = c.u32(c.toc(national_team::nations)) + second * national_team::nation_size;
    else if (nation == second) wanted = c.u32(c.toc(national_team::nations)) + first * national_team::nation_size;
    else return none;
    const auto table = c.toc(national_team::rows);
    for (std::uint32_t n = 0; n < national_team::row_count; ++n) {
        const auto row = table + n * national_team::row_size;
        const auto owner = c.u32(row + national_team::row_nation);
        if (owner != 0 && c.u8(owner + national_team::nation_active) != 0 && owner == wanted)
            return c.u8(row + national_team::row_byte);
    }
    return none;
}

std::uint32_t club_last_fixture_class(Cpu& c, std::uint32_t club_index_address) {
    return 0x7d1 + (c.u8(date_entry(c, c.u32(club_index_address))) >> 7);
}

std::uint32_t club_last_fixture_year(Cpu& c, std::uint32_t club_index_address) {
    const auto year = c.u16(date_entry(c, c.u32(club_index_address))) & 0x7fff;
    return year != 0 ? year : c.u16(c.toc(toc::today) + 2);
}

void note_fixture_year(Cpu& c, std::uint32_t match) {
    Frame frame(c, 0x1048e590, 0x70, {.first_gpr = 30});  // on every path, as the original's prologue
    if (c.u32(c.toc(toc::club_dates)) == 0) {
        assertion(c, frame, 0x1048e5d0, 0x40, 0x38, 0x1031, {{30, buffer(c)}, {31, pool(c)}});
        return;
    }
    note_year(c, date_entry(c, c.u32(match + fixture::home_id)), c.u16(match + fixture::year));
    note_year(c, date_entry(c, c.u32(match + fixture::away_id)), c.u16(match + fixture::year));
}
}
