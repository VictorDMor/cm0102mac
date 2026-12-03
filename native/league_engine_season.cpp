// The league engine's object and season roles: construct, destroy, new_season (+0x10), configure (+0x94),
// collect_clubs, preset_fixtures, load_extra (+0x28) and save_extra (+0x2c); and the profile lookups
// (league_engine_detail.hpp).
#include "league_engine_detail.hpp"
#include "english_competition_rules.hpp"
#include "league_base.hpp"
#include <algorithm>
#include <stdexcept>

namespace cm::aot::league_engine {
namespace {
// The base competition's +0x2c: how many stages the league has (comp_detail.hpp's word_2c, which 0x10450ee0 walks).
constexpr std::uint32_t stage_count = competition::word_2c;
constexpr std::uint32_t schedule_count = 0xa6;  // halfword: the rounds of league::schedule (stage_calendar writes it)
constexpr std::uint32_t tie_count = 0xec;       // signed byte of the tie-break leagues: the tie matches (load/save_extra)
constexpr std::uint32_t prize = 0x28;           // the season's prize pool (competition::word_28)
constexpr std::uint32_t ground_capacity = 0xe2, ground_seats = 0xe4;  // halfwords (Rules::ground_capacity)

// A link of configure: the id in the slot's cell, or -1.
std::uint32_t linked(Cpu& c, std::uint32_t object, const Link& link) {
    if (link.slot == 0) return 0xffffffffu;
    if (link.nation_flag != 0) {
        const auto nation = c.u32(c.u32(object + competition::record) + comp::record::nation);
        if ((c.u8(nation + comp::descriptor::nation_loaded) & link.nation_flag) == 0) return 0xffffffffu;
    }
    return c.u32(c.toc(link.slot));
}

// The playoff stages of the last season, each deleted through its virtual destructor (+0x08 with 1), at the role's
// glue site `site`. The array keeps the pointers (quirk of the original: new_season leaves them dangling until
// create_playoff_stages stores new ones).
void delete_stages(const Calls& k, std::uint32_t object, std::size_t site) {
    auto& c = k.c;
    for (std::int32_t index = 0; index <= c.i32(object + competition::last_stage); ++index) {
        const auto stage = c.u32(c.u32(object + competition::stages) + std::uint32_t(index) * 4);
        if (stage) k.virtual_call(0x08, site, {stage, 1});
    }
}
}

CompetitionRules season_rule_set(Cpu& c, const Profile& p, std::uint32_t object) {
    return competition_rules(c.s, p.competition, c.i16(object + competition::year));
}

const Rules& stored_rules(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto& rules = season_rules(c, p, object);
    if (const auto* stored = rules.stored;
        stored && c.u8(object + league::automatic_promotion) == stored->automatic &&
        c.u8(object + league::playoff_clubs) == stored->playoff_clubs)
        return *stored->rules;
    return rules;
}

const Rules& season_rules(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto resolved = season_rule_set(c, p, object);
    const Rules* rules = p.select ? p.select(resolved) : nullptr;
    return rules ? *rules : *p.original;
}

std::uint32_t pooled_name(Cpu& c, const Profile& p, std::string_view name) {
    for (const auto& entry : p.binding.names)
        if (entry.name == name) return c.toc(p.binding.pool_slot) + entry.offset;
    throw std::logic_error("league engine: a preset fixture names a club its binding's pool lacks");
}

std::uint32_t back(const Profile& p, Role role, std::uint32_t target, std::size_t nth) {
    const auto calls = p.binding.sites[std::size_t(role)].calls;
    const auto first = std::ranges::lower_bound(calls, target, {}, &Site::target);
    if (first == calls.end() || first->target != target)
        throw std::logic_error("league engine: a call the original's routine does not make");
    const auto last = std::ranges::upper_bound(first, calls.end(), target, {}, &Site::target);
    const auto at = first + std::ptrdiff_t(std::min<std::size_t>(nth, std::size_t(last - first) - 1));
    return p.binding.entry(role) + at->back;
}

std::uint32_t construct(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t year, std::uint32_t record) {
    const auto frame = role_frame(c, p, Role::construct);
    const Calls k{c, p, Role::construct};
    k(callee::league_construct, 0, {object});
    c.put32(object + competition::vtable, c.toc(p.binding.vtable_slot));
    c.put16(object + competition::year, year);
    c.put32(object + competition::record, record);
    c.put8(object + competition::ruling_body, p.binding.ruling_body);
    const auto ground = [&] {
        if (const auto& start = season_rules(c, p, object); start.ground_capacity || start.ground_seats) {
            c.put16(object + ground_capacity, start.ground_capacity);
            c.put16(object + ground_seats, start.ground_seats);
        }
    };
    if (!p.binding.ground_after_start) ground();
    // Virtual +0x20 (0x104a6850): a league the save holds is read, not built. The roles' virtual calls on the league go
    // through the pointer glue as the original's (a check answers them there). r5-r7 as the original leaves them there.
    for (unsigned n = 0; n < 3; ++n) {
        const auto value = p.binding.start_registers[n];
        if (value == start_vtable) c.set(5 + n, c.toc(p.binding.vtable_slot));
        else if (value != start_caller) c.set(5 + n, std::uint32_t(value));
    }
    if (k.virtual_call(0x20, 0, {object, 1}) != 0) return object;
    if (p.binding.ground_after_start) ground();

    c.put8(object + competition::owner, 0xff);
    c.put32(object + competition::last_stage, 0xffffffffu);
    const auto& rules = season_rules(c, p, object);
    if (rules.playoff_format != PlayoffFormat::tie_breaks) {
        // (PlayoffFormat::none: no stage, as a fixed-places league with none.)
        const auto stages = rules.stage_count >= 0 ? std::uint32_t(rules.stage_count) : std::uint32_t(rules.stages.size());
        c.put32(object + stage_count, stages);
        c.put32(object + competition::stages,
                std::int32_t(stages) > 0 ? k(callee::allocate_block, 0, {stages * 4}) : 0);
        // The original's r4 at the next call: the object it reloads to store the array, or the -1 it stored at +0x30.
        c.set(4, object);
    } else {
        // No stage until a tie needs one (daily_update); the tie count cleared, the tie check armed.
        c.put8(object + tie_count, 0);
        c.put8(object + competition::byte_49, 1);
        c.put32(object + stage_count, 0);
        c.put32(object + competition::stages, 0);
        // The original's r4 and r5 at the next call (its register allocation).
        if (p.binding.construct_registers == ConstructRegisters::one_zero) c.set({{4, 1}, {5, 0}});
        else c.set(4, 0);
    }
    // Virtual +0x94: this profile's configure.
    if (p.binding.configure_call_r5 != start_caller) c.set(5, std::uint32_t(p.binding.configure_call_r5));
    if (k.virtual_call(0x94, 1, {object}) == 0) {
        report(c, p, frame, Role::construct, 0);
        return object;
    }
    if (collect_clubs(c, p, object) == 0) {
        report(c, p, frame, Role::construct, 1);
        return object;
    }
    // A league with no preset fixtures has no routine for them (the English leagues).
    if (!season_rules(c, p, object).presets.dates.empty()) preset_fixtures(c, p, object);
    if (k(callee::set_up, 0, {object}) == 0) {
        report(c, p, frame, Role::construct, 2);
        return object;
    }
    if (k(callee::sort_standings, 0, {object, 0}) == 0) {
        report(c, p, frame, Role::construct, 3);
        return object;
    }
    // The statistics object: the allocation's address is stored even when the constructor is skipped.
    const auto stats = k(callee::allocate_object, 0, {statistics_size});
    if (stats) k(callee::stats_construct, 0, {stats, object});
    c.put32(object + competition::stats, stats);
    if (c.u32(object + competition::stats) == 0) {
        report(c, p, frame, Role::construct, 4);
        return object;
    }
    // Virtual +0x64 (0x104aa0c0).
    k.virtual_call(0x64, 2, {object});
    return object;
}

std::uint32_t destroy(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t deleting) {
    if (!object) return 0;
    const auto frame = role_frame(c, p, Role::destroy);
    const Calls k{c, p, Role::destroy};
    c.put32(object + competition::vtable, c.toc(p.binding.vtable_slot));
    k(callee::free_standings, 0, {object, 0});
    if (const auto schedule = c.u32(object + league::schedule)) {
        k(callee::free_block, 0, {schedule});
        c.put32(object + league::schedule, 0);
    }
    // A tie-break league leaves its stage (and its array) alone, as the original.
    if (season_rules(c, p, object).playoff_format == PlayoffFormat::fixed_places) {
        delete_stages(k, object, 0);
        // The stages array goes; its field stays (the object is going too), or, where the binding says so, the array goes only
        // when there is one and the field is cleared.
        if (!p.binding.stages_cleared) k(callee::free_block, 1, {c.u32(object + competition::stages)});
        else if (const auto stages = c.u32(object + competition::stages)) {
            k(callee::free_block, 1, {stages});
            c.put32(object + competition::stages, 0);
        }
    }
    if (const auto stats = c.u32(object + competition::stats)) k(callee::stats_destroy, 0, {stats, 1});
    k(callee::league_destroy, 0, {object, 0});
    if (std::int16_t(deleting) > 0) k(callee::free_object, 0, {object});
    return object;
}

void new_season(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::new_season);
    const Calls k{c, p, Role::new_season};
    // The role's glue sites in listing order: the pyramid's +0xb8, the stage destructor, configure, the lower
    // divisions' seasons, record_positions.
    std::size_t glue = 0;
    c.put8(object + competition::byte_49, 0);
    const auto& rules = season_rules(c, p, object);
    if (rules.pyramid) {
        begin_pyramid_season(c, p, object, k, glue);
        ++glue;
    }
    k(callee::free_standings, 0, {object, 0});
    if (const auto schedule = c.u32(object + league::schedule)) {
        k(callee::free_block, 0, {schedule});
        c.put32(object + league::schedule, 0);
    }
    if (const auto stats = c.u32(object + competition::stats)) k(callee::stats_reset, 0, {stats, 1});
    if (rules.playoff_format == PlayoffFormat::fixed_places) {
        delete_stages(k, object, glue++);
        c.put32(object + competition::last_stage, 0xffffffffu);
    } else if (rules.playoff_format == PlayoffFormat::tie_breaks) {
        // The tie-break stage's array goes (not the stage: a quirk of the original); the tie check is armed again.
        if (const auto stages = c.u32(object + competition::stages)) k(callee::free_block, 1, {stages});
        c.put32(object + competition::stages, 0);
        c.put32(object + stage_count, 0);
        c.put32(object + competition::last_stage, 0xffffffffu);
        c.put8(object + competition::byte_49, 1);
    }
    const auto year = c.u16(object + competition::year);
    c.put16(object + competition::year, year + 1u);
    c.set(4, comp::sext16(year));  // the original's r4 at the next call: the year before, `lha`
    if (k.virtual_call(0x94, glue++, {object}) == 0) {
        report(c, p, frame, Role::new_season, 0);
        return;
    }
    if (collect_clubs(c, p, object) == 0) {
        report(c, p, frame, Role::new_season, 1);
        return;
    }
    if (k(callee::set_up, 0, {object}) == 0) {
        report(c, p, frame, Role::new_season, 2);
        return;
    }
    if (k(callee::sort_standings, 0, {object, 0}) == 0) {
        report(c, p, frame, Role::new_season, 3);
        return;
    }
    // Virtual +0x64 (0x104aa0c0) after the lower levels' seasons (Serie A) or before them (the Premier League).
    const bool refresh_first = rules.pyramid && rules.pyramid->refresh_before_seasons;
    if (refresh_first) k.virtual_call(0x64, glue++, {object});
    if (rules.pyramid) end_pyramid_season(c, p, object, k, glue);
    if (!refresh_first) k.virtual_call(0x64, glue, {object});
    k(callee::touch_clubs, 0, {object});
    k(callee::officials_season, 0, {c.u32(c.toc(toc::officials)), c.u32(object + competition::record)});
}

std::uint32_t configure(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::configure);
    const auto& table = season_rules(c, p, object).table;
    // The promotion places the registry decides for this season (EnglandRules::promotion, resolved as english_rules::new_season).
    const auto promotion = season_rule_set(c, p, object).england.promotion;
    c.put16(object + competition::rounds, table.legs);
    c.put8(object + competition::type, table.type);
    c.put8(object + league::win_points, table.win_points);
    c.put8(object + league::draw_points, table.draw_points);
    c.put8(object + league::byte_c6, table.byte_c6);
    if (table.clears_a8_de) {
        c.put16(object + league::half_a8, 0);
        c.put16(object + league::half_de, 0);
    }
    for (std::uint32_t n = 0; n < table.tie_break_count; ++n) c.put8(object + league::tie_breaks + n, table.tie_breaks[n]);
    c.put8(object + league::automatic_promotion, table.automatic_promotion);
    c.put8(object + league::playoff_clubs, table.playoff_clubs);
    c.put8(object + league::byte_c2, table.byte_c2);
    c.put8(object + league::relegation, table.relegation);
    for (std::uint32_t n = 0; n < table.promotion_source.size(); ++n) {
        std::uint32_t value = 0;
        switch (table.promotion_source[n]) {
        case PromotionField::shipped: continue;
        case PromotionField::automatic: value = promotion.automatic; break;
        case PromotionField::playoff_clubs: value = promotion.playoff_clubs; break;
        case PromotionField::premier_relegated: value = promotion.premier_relegated; break;
        case PromotionField::conference_promoted: value = promotion.conference_promoted; break;
        case PromotionField::third_relegated: value = promotion.third_relegated; break;
        }
        c.put8(object + league::automatic_promotion + n, value);
    }
    c.put32(object + competition::parent, linked(c, object, p.binding.parent));
    c.put32(object + competition::next, linked(c, object, p.binding.next));
    if (p.binding.configure_bench) {
        c.put8(object + competition::bench, table.bench);
        c.put8(object + competition::substitutes, table.substitutions);
    }
    if (table.byte_4c >= 0) c.put8(object + competition::byte_4c, std::uint32_t(table.byte_4c));
    c.put16(object + league::flags, c.u16(object + league::flags) | table.flags);
    if (table.byte_e6 >= 0) c.put8(object + league::byte_e6, std::uint32_t(table.byte_e6));
    if (season_rules(c, p, object).premier_named_reserves) english_rules::named_reserves(c, object);
    if (p.binding.configure_next_cell)
        c.set({{8, c.toc(p.binding.next.slot)}, {9, 0}, {10, p.binding.configure_r10}});
    if (p.binding.configure_link_registers)
        c.set({{8, c.u32(object + competition::next)}, {9, c.u32(object + competition::parent)}, {10, p.binding.configure_r10}});
    // Virtual +0x44: the calendar of the table.
    c.put32(object + league::schedule,
            Calls{c, p, Role::configure}.virtual_call(
                0x44, 0, {object, 0xffffffffu, object + schedule_count, object + competition::code, 0}));
    return 1;
}

std::uint32_t collect_clubs(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::collect_clubs);
    const Calls k{c, p, Role::collect_clubs};
    const auto& rules = season_rules(c, p, object);
    c.put16(object + competition::club_count, std::uint16_t(rules.clubs));
    const auto rows = std::uint32_t(std::int32_t(c.i16(object + competition::club_count))) * league::standing_row;
    const auto standings = k(callee::allocate_block, 0, {rows});
    c.put32(object + league::standings, standings);
    if (!standings) {
        report(c, p, frame, Role::collect_clubs, 0);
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
        k(callee::place_club, 0, {object, placed++, club, 0, 0});
        if (std::int8_t(placed) == c.i16(object + competition::club_count)) break;
    }
    if (std::int8_t(placed) != c.i16(object + competition::club_count)) return 0;
    if (rules.prize_pool) {
        // The season's prize pool and, where the league files it, the prize news (the season's prizes are set: +0xe1).
        c.put32(object + prize, k(callee::prize_total, 0, {object, rules.prize_pool}));
        c.put8(object + league::byte_e1, 1);
        if (const auto* dated = rules.dated_news) {
            // By the game's date: the year of the date at TOC -0x7b80, a halfword, compared unsigned.
            const bool later = c.u16(c.toc(toc::date) + 2) > dated->after_year;
            // The calls' sites: the later list's, then the earlier's (listing order).
            std::size_t site = later ? 0 : dated->later.size();
            for (const auto& news : later ? dated->later : dated->earlier) {
                std::uint32_t record = 0;
                if (news.record == PrizeNews::Record::own) record = c.u32(object + competition::record);
                else if (news.record == PrizeNews::Record::cell)
                    record = c.u32(c.toc(comp::toc::records)) + c.u32(c.toc(news.cell)) * comp::record::size;
                if (news.r6) c.set(6, news.r6);
                k(callee::prize_news, site++, {object, news.amount, record});
            }
        } else if (rules.prize_news) {
            k(callee::prize_news, 0, {object, rules.prize_news, 0});
        }
    }
    return 1;
}

void preset_fixtures(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::preset_fixtures);
    const Calls k{c, p, Role::preset_fixtures};
    const auto& presets = season_rules(c, p, object).presets;
    // Rounds times matches per round (the clubs halved toward zero), 32-bit as `mullw`, read anew where the original does.
    const auto expected = [&] {
        return std::uint32_t(std::int32_t(c.i16(object + schedule_count))) *
               std::uint32_t(std::int32_t(c.i16(object + competition::club_count)) / 2);
    };
    const auto count = expected();
    const auto block = k(callee::allocate_array, 0, {count * preset_row + 0x10});
    const auto array = block ? k(callee::construct_array, 0, {block, c.toc(toc::preset_constructor), 0, preset_row, count})
                             : 0;
    c.put32(object + league::preset_fixtures, array);
    if (!c.u32(object + league::preset_fixtures)) {
        report(c, p, frame, Role::preset_fixtures, 0);
        return;
    }
    // Each listed match, whatever the array holds (the original files a fixed list into the computed size).
    const auto per_date = presets.dates.empty() ? 0 : presets.pairings.size() / presets.dates.size();
    std::uint32_t filed = 0;
    for (const auto& pairing : presets.pairings) {
        const auto& date = presets.dates[filed / per_date];
        k(callee::preset_fixture, filed,
          {c.u32(object + league::preset_fixtures) + filed * preset_row, object, date.day, date.month, date.year,
           pooled_name(c, p, pairing.home), pooled_name(c, p, pairing.away)});
        ++filed;
    }
    if (std::int32_t(filed) != std::int32_t(expected())) {
        const auto pool = c.toc(p.binding.pool_slot);
        k(callee::assert_text, 0,
          {pool + p.binding.text.preset_count, pool + p.binding.text.file,
           p.binding.sites[std::size_t(Role::preset_fixtures)].checks[1].line});
    }
    // A name the table does not have drops the whole list.
    for (std::uint32_t index = 0; std::int32_t(index) < std::int32_t(expected()); ++index) {
        const auto fixtures = c.u32(object + league::preset_fixtures);
        const auto row = fixtures + index * preset_row;
        if (c.i32(row + league_base::PresetFixture::home) != -1 && c.i32(row + league_base::PresetFixture::away) != -1)
            continue;
        if (fixtures) k(callee::release_array, 0, {fixtures - 0x10});
        c.put32(object + league::preset_fixtures, 0);
        return;
    }
}

std::uint32_t load_extra(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t file) {
    const auto frame = role_frame(c, p, Role::load_extra);
    // The tie count, one byte (fread).
    Calls{c, p, Role::load_extra}(callee::read_file, 0, {object + tie_count, 1, 1, file});
    return 1;
}

void save_extra(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t file) {
    const auto frame = role_frame(c, p, Role::save_extra);
    Calls{c, p, Role::save_extra}(callee::write_file, 0, {object + tie_count, 1, 1, file});
}
}
