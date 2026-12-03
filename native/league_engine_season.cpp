// The league engine's object and season roles: construct, destroy, new_season (+0x10), configure (+0x94),
// collect_clubs and preset_fixtures; and the profile lookups (league_engine_detail.hpp).
#include "league_engine_detail.hpp"
#include "league_base.hpp"
#include <algorithm>
#include <stdexcept>

namespace cm::aot::league_engine {
namespace {
// The base competition's +0x2c: how many stages the league has (comp_detail.hpp's word_2c, which 0x10450ee0 walks).
constexpr std::uint32_t stage_count = competition::word_2c;
constexpr std::uint32_t schedule_count = 0xa6;  // halfword: the rounds of league::schedule (stage_calendar writes it)

// A link of configure: the id in the slot's cell, or -1.
std::uint32_t linked(Cpu& c, std::uint32_t object, const Link& link) {
    if (link.slot == 0) return 0xffffffffu;
    if (link.nation_flag != 0) {
        const auto nation = c.u32(c.u32(object + competition::record) + comp::record::nation);
        if ((c.u8(nation + comp::descriptor::nation_loaded) & link.nation_flag) == 0) return 0xffffffffu;
    }
    return c.u32(c.toc(link.slot));
}

// The playoff stages of the last season, each deleted through its virtual destructor (+0x08 with 1). The array keeps
// the pointers (quirk of the original: new_season leaves them dangling until create_playoff_stages stores new ones).
void delete_stages(Cpu& c, std::uint32_t object, std::uint32_t back) {
    for (std::int32_t index = 0; index <= c.i32(object + competition::last_stage); ++index) {
        const auto stage = c.u32(c.u32(object + competition::stages) + std::uint32_t(index) * 4);
        if (stage) comp::virtual_call(c, 0x08, back, {stage, 1});
    }
}
}

const Rules& season_rules(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto resolved = competition_rules(c.s, p.competition, c.i16(object + competition::year));
    const Rules* rules = p.select ? p.select(resolved) : nullptr;
    return rules ? *rules : *p.original;
}

std::uint32_t pooled_name(Cpu& c, const Profile& p, std::string_view name) {
    for (const auto& entry : p.binding.names)
        if (entry.name == name) return c.toc(p.binding.pool_slot) + entry.offset;
    throw std::logic_error("league engine: a preset fixture names a club its binding's pool lacks");
}

std::uint32_t construct(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t year, std::uint32_t record) {
    const StackFrame frame(c, 0x120);
    const auto entry = p.binding.entry(Role::construct);
    const auto& lines = p.binding.lines.construct;
    call(c, callee::league_construct, entry + 0x30, {object});
    c.put32(object + competition::vtable, c.toc(p.binding.vtable_slot));
    c.put16(object + competition::year, year);
    c.put32(object + competition::record, record);
    c.put8(object + competition::ruling_body, 0x11);
    // Virtual +0x20 (0x104a6850): a league the save holds is read, not built. The roles' virtual calls on the league go
    // through the pointer glue as the original's (a check answers them there).
    c.set(5, c.toc(p.binding.vtable_slot));  // the original's r5 at the call: the vtable it stored
    if (comp::virtual_call(c, 0x20, entry + 0x6c, {object, 1}) != 0) return object;

    c.put8(object + competition::owner, 0xff);
    c.put32(object + competition::last_stage, 0xffffffffu);
    const auto stages = std::uint32_t(season_rules(c, p, object).stages.size());
    c.put32(object + stage_count, stages);
    c.put32(object + competition::stages,
            std::int32_t(stages) > 0 ? call(c, callee::allocate_block, entry + 0xb8, {stages * 4}) : 0);
    // The original's r4 at the next call: the object it reloads to store the array, or the -1 it stored at +0x30.
    c.set(4, std::int32_t(stages) > 0 ? object : 0xffffffffu);
    // Virtual +0x94: this profile's configure.
    if (comp::virtual_call(c, 0x94, entry + 0xdc, {object}) == 0) {
        report(c, p, frame, entry + 0xfc, 0xe0, 0x58, lines[0]);
        return object;
    }
    if (collect_clubs(c, p, object) == 0) {
        report(c, p, frame, entry + 0x164, 0xc0, 0x50, lines[1]);
        return object;
    }
    preset_fixtures(c, p, object);
    if (call(c, callee::set_up, entry + 0x1b8, {object}) == 0) {
        report(c, p, frame, entry + 0x1d4, 0xa0, 0x48, lines[2]);
        return object;
    }
    if (call(c, callee::sort_standings, entry + 0x224, {object, 0}) == 0) {
        report(c, p, frame, entry + 0x240, 0x80, 0x40, lines[3]);
        return object;
    }
    // The statistics object: the allocation's address is stored even when the constructor is skipped.
    const auto stats = call(c, callee::allocate_object, entry + 0x28c, {statistics_size});
    if (stats) call(c, callee::stats_construct, entry + 0x29c, {stats, object});
    c.put32(object + competition::stats, stats);
    if (c.u32(object + competition::stats) == 0) {
        report(c, p, frame, entry + 0x2c8, 0x60, 0x38, lines[4]);
        return object;
    }
    // Virtual +0x64 (0x104aa0c0).
    comp::virtual_call(c, 0x64, entry + 0x318, {object});
    return object;
}

std::uint32_t destroy(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t deleting) {
    if (!object) return 0;
    const StackFrame frame(c, 0x50);
    const auto entry = p.binding.entry(Role::destroy);
    c.put32(object + competition::vtable, c.toc(p.binding.vtable_slot));
    call(c, callee::free_standings, entry + 0x38, {object, 0});
    if (const auto schedule = c.u32(object + league::schedule)) {
        call(c, callee::free_block, entry + 0x48, {schedule});
        c.put32(object + league::schedule, 0);
    }
    delete_stages(c, object, entry + 0x80);
    // The stages array goes, its field stays (the object is going too).
    call(c, callee::free_block, entry + 0xa0, {c.u32(object + competition::stages)});
    if (const auto stats = c.u32(object + competition::stats)) call(c, callee::stats_destroy, entry + 0xb4, {stats, 1});
    call(c, callee::league_destroy, entry + 0xc0, {object, 0});
    if (std::int16_t(deleting) > 0) call(c, callee::free_object, entry + 0xd0, {object});
    return object;
}

void new_season(Cpu& c, const Profile& p, std::uint32_t object) {
    const StackFrame frame(c, 0xf0);
    const auto entry = p.binding.entry(Role::new_season);
    const auto& lines = p.binding.lines.new_season;
    c.put8(object + competition::byte_49, 0);
    call(c, callee::free_standings, entry + 0x30, {object, 0});
    if (const auto schedule = c.u32(object + league::schedule)) {
        call(c, callee::free_block, entry + 0x40, {schedule});
        c.put32(object + league::schedule, 0);
    }
    if (const auto stats = c.u32(object + competition::stats)) call(c, callee::stats_reset, entry + 0x5c, {stats, 1});
    delete_stages(c, object, entry + 0x8c);
    c.put32(object + competition::last_stage, 0xffffffffu);
    const auto year = c.u16(object + competition::year);
    c.put16(object + competition::year, year + 1u);
    c.set(4, comp::sext16(year));  // the original's r4 at the next call: the year before, `lha`
    if (comp::virtual_call(c, 0x94, entry + 0xc8, {object}) == 0) {
        report(c, p, frame, entry + 0xe8, 0xb8, 0x50, lines[0]);
        return;
    }
    if (collect_clubs(c, p, object) == 0) {
        report(c, p, frame, entry + 0x14c, 0x98, 0x48, lines[1]);
        return;
    }
    if (call(c, callee::set_up, entry + 0x194, {object}) == 0) {
        report(c, p, frame, entry + 0x1b0, 0x78, 0x40, lines[2]);
        return;
    }
    if (call(c, callee::sort_standings, entry + 0x1fc, {object, 0}) == 0) {
        report(c, p, frame, entry + 0x218, 0x58, 0x38, lines[3]);
        return;
    }
    comp::virtual_call(c, 0x64, entry + 0x268, {object});
    call(c, callee::touch_clubs, entry + 0x274, {object});
    call(c, callee::officials_season, entry + 0x284,
         {c.u32(c.toc(toc::officials)), c.u32(object + competition::record)});
}

std::uint32_t configure(Cpu& c, const Profile& p, std::uint32_t object) {
    const StackFrame frame(c, 0x50);
    const auto& table = season_rules(c, p, object).table;
    c.put16(object + competition::rounds, table.legs);
    c.put8(object + competition::type, table.type);
    c.put8(object + league::win_points, table.win_points);
    c.put8(object + league::draw_points, table.draw_points);
    c.put8(object + league::byte_c6, table.byte_c6);
    c.put16(object + league::half_a8, 0);
    c.put16(object + league::half_de, 0);
    for (std::uint32_t n = 0; n < table.tie_breaks.size(); ++n) c.put8(object + league::tie_breaks + n, table.tie_breaks[n]);
    c.put8(object + league::automatic_promotion, table.automatic_promotion);
    c.put8(object + league::playoff_clubs, table.playoff_clubs);
    c.put8(object + league::byte_c2, table.byte_c2);
    c.put8(object + league::relegation, table.relegation);
    c.put32(object + competition::parent, linked(c, object, p.binding.parent));
    c.put32(object + competition::next, linked(c, object, p.binding.next));
    c.put8(object + competition::bench, table.bench);
    c.put8(object + competition::substitutes, table.substitutions);
    c.put16(object + league::flags, c.u16(object + league::flags) | table.flags);
    if (p.binding.configure_link_registers)
        c.set({{8, c.u32(object + competition::next)}, {9, c.u32(object + competition::parent)}, {10, table.playoff_clubs}});
    // Virtual +0x44: the calendar of the table.
    c.put32(object + league::schedule,
            comp::virtual_call(c, 0x44, p.binding.entry(Role::configure) + p.binding.configure_calendar_back,
                               {object, 0xffffffffu, object + schedule_count, object + competition::code, 0}));
    return 1;
}

std::uint32_t collect_clubs(Cpu& c, const Profile& p, std::uint32_t object) {
    const StackFrame frame(c, 0x80);
    const auto entry = p.binding.entry(Role::collect_clubs);
    c.put16(object + competition::club_count, std::uint16_t(season_rules(c, p, object).clubs));
    const auto rows = std::uint32_t(std::int32_t(c.i16(object + competition::club_count))) * league::standing_row;
    const auto standings = call(c, callee::allocate_block, entry + 0x3c, {rows});
    c.put32(object + league::standings, standings);
    if (!standings) {
        report(c, p, frame, entry + 0x5c, 0x40, 0x38, p.binding.lines.collect_clubs);
        return 0;
    }
    // The clubs whose division is this league's, in the database's order, until the table is full. The loop index
    // is compared as a halfword and the count placed as a byte, as the original's `extsh` / `extsb`.
    const auto club_count = c.toc(toc::club_count), division = c.toc(p.binding.division_slot);
    auto club = c.u32(c.toc(toc::clubs));
    std::uint32_t placed = 0;
    for (std::uint32_t index = 0; std::int16_t(index) < c.i32(club_count); ++index, club += club::size) {
        const auto record = c.u32(club + club::division);
        if (!record || c.i32(record) != c.i32(division)) continue;
        call(c, callee::place_club, entry + 0xec, {object, placed++, club, 0, 0});
        if (std::int8_t(placed) == c.i16(object + competition::club_count)) break;
    }
    return std::int8_t(placed) == c.i16(object + competition::club_count) ? 1 : 0;
}

void preset_fixtures(Cpu& c, const Profile& p, std::uint32_t object) {
    const StackFrame frame(c, 0x80);
    const auto entry = p.binding.entry(Role::preset_fixtures);
    const auto& presets = season_rules(c, p, object).presets;
    // Rounds times matches per round (the clubs halved toward zero), 32-bit as `mullw`, read anew where the original does.
    const auto expected = [&] {
        return std::uint32_t(std::int32_t(c.i16(object + schedule_count))) *
               std::uint32_t(std::int32_t(c.i16(object + competition::club_count)) / 2);
    };
    const auto count = expected();
    const auto block = call(c, callee::allocate_array, entry + 0x48, {count * preset_row + 0x10});
    const auto array = block ? call(c, callee::construct_array, entry + 0x68,
                                    {block, c.toc(toc::preset_constructor), 0, preset_row, count})
                             : 0;
    c.put32(object + league::preset_fixtures, array);
    if (!c.u32(object + league::preset_fixtures)) {
        report(c, p, frame, entry + 0x90, 0x40, 0x38, p.binding.lines.preset_allocation);
        return;
    }
    // Each listed match, whatever the array holds (the original files a fixed list into the computed size).
    const auto per_date = presets.dates.empty() ? 0 : presets.pairings.size() / presets.dates.size();
    constexpr std::uint32_t shipped = 34 * 9;  // the original's call sites: one every 0x2c bytes
    std::uint32_t filed = 0;
    for (const auto& pairing : presets.pairings) {
        const auto& date = presets.dates[filed / per_date];
        call(c, callee::preset_fixture, entry + 0xfc + 0x2c * std::min(filed, shipped - 1),
             {c.u32(object + league::preset_fixtures) + filed * preset_row, object, date.day, date.month, date.year,
              pooled_name(c, p, pairing.home), pooled_name(c, p, pairing.away)});
        ++filed;
    }
    if (std::int32_t(filed) != std::int32_t(expected())) {
        const auto pool = c.toc(p.binding.pool_slot);
        call(c, callee::assert_text, entry + 0x3598,
             {pool + p.binding.text.preset_count, pool + p.binding.text.file, p.binding.lines.preset_count});
    }
    // A name the table does not have drops the whole list.
    for (std::uint32_t index = 0; std::int32_t(index) < std::int32_t(expected()); ++index) {
        const auto fixtures = c.u32(object + league::preset_fixtures);
        const auto row = fixtures + index * preset_row;
        if (c.i32(row + league_base::PresetFixture::home) != -1 && c.i32(row + league_base::PresetFixture::away) != -1)
            continue;
        if (fixtures) call(c, callee::release_array, entry + 0x35d4, {fixtures - 0x10});
        c.put32(object + league::preset_fixtures, 0);
        return;
    }
}
}
