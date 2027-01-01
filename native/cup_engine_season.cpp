// The cup engine's object and season roles: construct, destroy (+0x08), new_season (+0x10), daily_update (+0x1c), load_extra
// (+0x28), save_extra (+0x2c), stage_calendar (+0x44) and configure (+0x94); and the season's rules.
#include "cup_engine_detail.hpp"
#include <stdexcept>

namespace cm::aot {
bool cm0001_restoring_england(const guest::Cpu&, std::uint32_t england_stack);  // eng_conference_cup.cpp
}

namespace cm::aot::cup_engine {
namespace {
// The cup object's fields (CUP.CPP's; comp_detail.hpp names the base competition's).
namespace cup {
inline constexpr std::uint32_t rounds = 0xa0, entrants = 0xa4, round_state = 0xa8, matches = 0xac, draw_state = 0xb0,
                               byte_49 = 0x49, byte_4a = 0x4a;
}
namespace competition = comp::competition;
constexpr std::uint32_t sext16(std::uint32_t value) { return std::uint32_t(std::int32_t(std::int16_t(value))); }
constexpr std::uint32_t sext8(std::uint32_t value) { return std::uint32_t(std::int32_t(std::int8_t(value))); }
// The England builder's return address when it appends the 00/01 Conference Cup (eng_conference_cup.cpp, england_finish).
constexpr std::uint32_t old_save_builder_site = 0x103514dc;

bool failed(const Profile& p, std::uint32_t result) {
    return p.binding.setup_test == SetupTest::zero ? result == 0 : std::int32_t(result) < 0;
}
// The entrants, rounds and matches blocks: freed in this order; `clear` stores null after each (new_season), destroy does not.
void free_blocks(Cpu& c, const Calls& k, std::uint32_t object, bool clear) {
    if (const auto entrants = c.u32(object + cup::entrants)) {
        k(callee::free_block, 0, {entrants});
        if (clear) c.put32(object + cup::entrants, 0);
    }
    if (const auto rounds = c.u32(object + cup::rounds)) {
        k(callee::free_block, 1, {rounds});
        if (clear) c.put32(object + cup::rounds, 0);
    }
    if (c.u32(object + cup::matches)) {
        for (std::int32_t n = 0; n < c.i16(object + competition::rounds); ++n) {
            const auto slot = c.u32(object + cup::matches) + std::uint32_t(n) * 4;
            if (const auto block = c.u32(slot)) {
                k(callee::free_block, 2, {block});
                if (clear) c.put32(c.u32(object + cup::matches) + std::uint32_t(n) * 4, 0);
            }
        }
        k(callee::free_block, 3, {c.u32(object + cup::matches)});
        if (clear) c.put32(object + cup::matches, 0);
    }
}
// select_entrants as the original's `bl` calls it from `role` (the link register its caller-site test reads).
std::uint32_t entrants_from(Cpu& c, const Profile& p, const Calls& k, std::uint32_t object, bool rollover) {
    c.set_lr(k.at(p.binding.entry(Role::select_entrants)));
    return select_entrants(c, p, object, rollover);
}
// SetupPolicy::season_year_start: the entrant rows of the object's club count, zeroed (the daily fills them); null on failure.
std::uint32_t empty_entrants(Cpu& c, const Calls& k, std::uint32_t object) {
    c.put32(object + cup::entrants, k(callee::allocate_zeroed, 0, {sext16(c.u16(object + competition::club_count)), entry_size}));
    return c.u32(object + cup::entrants);
}
}

const char* role_name(Role role) {
    static constexpr const char* names[] = {"construct",  "destroy",    "new_season",  "stage_calendar", "configure",
                                            "select_entrants", "daily_update", "load_extra", "save_extra", "random",
                                            "news_action", "dialog_draw", "dialog_answer", "advance_stage",
                                            "record_final_places", "club_event", "describe_fixture", "rank_teams",
                                            "result_points", "select_pool", "create_sections", "create_final"};
    static_assert(std::size(names) == role_count);
    return names[std::size_t(role)];
}

const Rules& season_rules(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto resolved = competition_rules(c.s, p.competition, c.i16(object + competition::year));
    // The alternate object: its record is the competition record the binding's cell names (an id past the records is none).
    bool alternate = false;
    if (p.binding.alternate_record_cell) {
        const auto id = c.u32(c.toc(p.binding.alternate_record_cell));
        alternate = id < c.u32(c.toc(p.binding.record_count_cell)) &&
                    c.u32(object + competition::record) == c.u32(c.toc(toc::records)) + id * 0x6c;
    }
    const Rules* rules = p.select ? p.select(resolved, alternate) : nullptr;
    return rules ? *rules : *p.original;
}

std::uint32_t construct(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t year, std::uint32_t record) {
    if (p.binding.sections) return construct_sections(c, p, object, year, record);
    const auto caller = c.sp();
    const auto entry_lr = c.lr();
    const auto frame = role_frame(c, p, Role::construct);
    const Calls k{c, p, Role::construct};
    // The object in the caller's parameter word, where the original keeps it (and the 00/01 load test reads it).
    c.put32(caller + 0x18, object);
    k(callee::cup_construct, 0, {object});
    c.put32(object + competition::vtable, c.toc(p.binding.vtable_slot));
    c.put16(object + competition::year, year);
    c.put8(object + cup::round_state, 0);
    c.put8(object + competition::owner, 0xff);
    c.put32(object + competition::last_stage, 0xffffffffu);
    c.put32(object + competition::word_2c, 0);
    c.put32(object + competition::record, record);
    c.put8(object + competition::type, 1);
    const auto& rules = season_rules(c, p, object);
    if (rules.bench) c.put8(object + competition::bench, *rules.bench);
    if (rules.substitutes) c.put8(object + competition::substitutes, *rules.substitutes);
    c.put8(object + cup::byte_4a, 9);
    c.put8(object + cup::draw_state, 0);
    const bool deferred = rules.setup != SetupPolicy::at_construct;
    if (deferred) c.put8(object + competition::byte_45, 0);
    for (const auto& extra : p.binding.extras)
        if (extra.init == ExtraByte::Init::before_load) c.put8(object + extra.offset, extra.value);
    // Virtual +0x20: a cup the save holds is read, not set up. r5-r9 as the original's stores leave them.
    for (unsigned n = 0; n < p.binding.start_registers.size(); ++n)
        if (p.binding.start_registers[n] != leave) c.set(5 + n, std::uint32_t(p.binding.start_registers[n]));
    if (k.virtual_call(0x20, 0, {object, 1}) != 0) return object;
    if (const auto& start = season_rules(c, p, object);
        start.absent_from_old_saves && entry_lr == old_save_builder_site && cm0001_restoring_england(c, c.u32(frame.at(0)))) {
        // A career saved before this cup existed: no object (the caller destroys it, freeing these fields when non-zero).
        c.put32(object + cup::rounds, 0);
        c.put32(object + cup::entrants, 0);
        c.put32(object + cup::matches, 0);
        c.put16(object + competition::rounds, 0);
        return 0;
    }
    for (const auto& extra : p.binding.extras)
        if (extra.init == ExtraByte::Init::fresh) c.put8(object + extra.offset, extra.value);
    if (deferred) {
        // The daily sets the season up: here only the rows, of the rules' size.
        c.put16(object + competition::club_count, rules.entrants);
        if (!empty_entrants(c, k, object)) {
            report(c, p, frame, Role::construct, 0);
            return object;
        }
    } else if (failed(p, entrants_from(c, p, k, object, false))) {
        report(c, p, frame, Role::construct, 0);
        return object;
    }
    if (failed(p, k.virtual_call(0x94, 1, {object}))) {
        report(c, p, frame, Role::construct, 1);
        return object;
    }
    if (failed(p, k.virtual_call(0x9c, 2, {object}))) {
        report(c, p, frame, Role::construct, 2);
        return object;
    }
    // The statistics object: the allocation's address is stored even when the constructor is skipped.
    const auto stats = k(callee::allocate_object, 0, {statistics_size});
    if (stats) k(callee::stats_construct, 0, {stats, object});
    c.put32(object + competition::stats, stats);
    if (!c.u32(object + competition::stats)) {
        report(c, p, frame, Role::construct, 3);
        return object;
    }
    if (!deferred) k.virtual_call(0x64, 3, {object});
    return object;
}

std::uint32_t destroy(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t deleting) {
    if (p.binding.sections) return destroy_sections(c, p, object, deleting);
    if (!object) return 0;
    const auto frame = role_frame(c, p, Role::destroy);
    const Calls k{c, p, Role::destroy};
    c.put32(object + competition::vtable, c.toc(p.binding.vtable_slot));
    free_blocks(c, k, object, false);
    if (const auto stats = c.u32(object + competition::stats)) k(callee::stats_destroy, 0, {stats, 1});
    k(callee::cup_destroy, 0, {object, 0});
    if (std::int16_t(deleting) > 0) k(callee::free_object, 0, {object});
    return object;
}

void new_season(Cpu& c, const Profile& p, std::uint32_t object) {
    if (p.binding.sections) return new_season_sections(c, p, object);
    const auto frame = role_frame(c, p, Role::new_season);
    const Calls k{c, p, Role::new_season};
    c.put8(object + cup::byte_49, 0);
    free_blocks(c, k, object, true);
    if (const auto stats = c.u32(object + competition::stats)) k(callee::stats_reset, 0, {stats, 1});
    c.put16(object + competition::year, c.u16(object + competition::year) + 1);
    c.put8(object + cup::round_state, 0);
    c.put8(object + cup::draw_state, 0);
    // The season's set-up: each step fails on a negative result (every cup's new_season, whatever their constructors test); a cup
    // the daily sets up gets only its empty rows (of the club count it has), and its ranking waits.
    const bool deferred = season_rules(c, p, object).setup != SetupPolicy::at_construct;
    if (deferred) {
        c.put8(object + competition::byte_45, 0);
        for (const auto& extra : p.binding.extras)
            if (extra.new_season_clears) c.put8(object + extra.offset, 0);
        if (!empty_entrants(c, k, object)) return report(c, p, frame, Role::new_season, 0);
    } else if (std::int32_t(entrants_from(c, p, k, object, true)) < 0) {
        return report(c, p, frame, Role::new_season, 0);
    }
    if (std::int32_t(k.virtual_call(0x94, 0, {object})) < 0) return report(c, p, frame, Role::new_season, 1);
    if (std::int32_t(k.virtual_call(0x9c, 1, {object})) < 0) return report(c, p, frame, Role::new_season, 2);
    if (!deferred) k.virtual_call(0x64, 2, {object});
}
namespace {
// DATE 0x107156f0's date (day, month, year; no weekday) in the frame at `buffer`, compared with the given date as the original
// does: the year halfwords (+2, unsigned), then the day-of-year halfwords (+0, signed).
bool is_date(Cpu& c, const Calls& k, std::uint32_t buffer, std::uint32_t date, std::uint32_t day, std::uint32_t month, std::uint32_t year,
             std::size_t nth) {
    const auto made = k(callee::make_date, nth, {buffer, day, month, year, 0xffffffffu});
    // The FA Cup compares a full copy sixteen bytes below each result.
    // On multi-week, CLUB_RECORDS later sends one byte of this padding
    // (sp+0x3e after the September test) to its season archive.
    const auto copy = buffer - 0x10;
    const auto first = c.u32(made), second = c.u32(made + 4);
    c.put32(copy, first);
    const auto given_year = c.u16(date + 2), made_year = c.u16(copy + 2);
    c.put32(copy + 4, second);
    return made_year == given_year && c.i16(copy) == c.i16(date);
}
}
std::uint32_t daily_update(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t date, std::uint32_t phase) {
    const auto frame = role_frame(c, p, Role::daily_update);
    const Calls k{c, p, Role::daily_update};
    const auto& rules = season_rules(c, p, object);
    // The season's set-up (not yet done this season, a phase byte set): the entrants, rounds, fixture tree and ranking, after the
    // old blocks are freed (their fields are not cleared: select_entrants and configure replace them); then, if the rules say, the
    // first round's draw. A failed step returns the rules' setup_failure after the assertion.
    const auto set_up = [&]() -> std::optional<std::uint32_t> {
        free_blocks(c, k, object, false);
        c.put8(object + competition::byte_45, 1);
        const auto fail = [&](std::size_t nth) {
            report(c, p, frame, Role::daily_update, nth);
            return rules.setup_failure;
        };
        if (std::int32_t(entrants_from(c, p, k, object, false)) < 0) return fail(0);
        if (std::int32_t(k.virtual_call(0x94, 0, {object})) < 0) return fail(1);
        if (std::int32_t(k.virtual_call(0x9c, 1, {object})) < 0) return fail(2);
        k.virtual_call(0x64, 2, {object});
        if (rules.draw_first_round) k(callee::draw_round, 0, {object, 0});
        return std::nullopt;
    };
    if (rules.setup == SetupPolicy::season_year_start) {
        // The first morning of the season's year.
        if (c.i8(object + competition::byte_45) == 0 &&
            std::int32_t(c.i16(object + competition::year)) == std::int32_t(c.u16(c.u32(c.toc(toc::game)) + toc::game_year)) &&
            std::int8_t(phase) != 0)
            if (const auto failed = set_up()) return *failed;
    } else if (rules.setup == SetupPolicy::dated && c.i8(object + competition::byte_45) == 0 && std::int8_t(phase) != 0) {
        // The dated news item once on its day (and no set-up that day), else the set-up day of the given date's year.
        const auto news = rules.news;
        if (news && is_date(c, k, frame.at(0x50), date, news->day, news->month, std::uint32_t(news->year), 0) &&
            c.i8(object + p.binding.flag_byte) == 0) {
            c.put8(object + p.binding.flag_byte, 1);
            const auto club = c.u32(c.toc(toc::clubs)) + c.u32(c.toc(news->club_cell)) * club_size;
            if (std::int8_t(k(callee::human_manager, 0, {club, 0, 1, 0, 0})) != 0) {
                const auto item = frame.at(0xd0);
                k(callee::news_init, 0, {item, news->kind, 0});
                k(callee::news_word, 0, {item, 0, 1});
                k(callee::news_file, 0, {c.u32(c.toc(toc::managers)), item,
                                         c.u32(c.toc(toc::clubs)) + c.u32(c.toc(news->club_cell)) * club_size});
            }
        } else if (is_date(c, k, frame.at(0x48), date, rules.setup_day.day, rules.setup_day.month,
                           c.u16(date + 2), news ? 1 : 0)) {  // `lhz`: the year zero-extended (0x104c60ec)
            if (const auto failed = set_up()) return *failed;
        }
    }
    return k(callee::cup_daily, 0, {object, date, phase});
}
std::uint32_t load_extra(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t file) {
    const auto frame = role_frame(c, p, Role::load_extra);
    const Calls k{c, p, Role::load_extra};
    std::size_t reads = 0;
    for (const auto& extra : p.binding.extras) {
        // A byte newer than the save's version reads as its old value.
        if (extra.newer_than && std::int32_t(k(callee::file_version, 0, {c.u32(c.toc(toc::file))})) <= std::int32_t(extra.newer_than)) {
            c.put8(object + extra.offset, extra.old_value);
            continue;
        }
        if (k(callee::read_block, reads++, {object + extra.offset, 1, 1, file}) != 1 && p.binding.extras_checked) {
            report(c, p, frame, Role::load_extra, 0);
            c.set(4, c.toc(toc::success));  // the original's `lwz r4,-0x7bac(r2)` to clear the flag
            return 0;
        }
    }
    return 1;
}
std::uint32_t save_extra(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t file) {
    const auto frame = role_frame(c, p, Role::save_extra);
    const Calls k{c, p, Role::save_extra};
    std::uint32_t result = 0;
    std::size_t writes = 0;
    for (const auto& extra : p.binding.extras) result = k(callee::write_block, writes++, {object + extra.offset, 1, 1, file});
    return result;
}
std::uint32_t stage_calendar(Cpu& c, const Profile& p, std::uint32_t object, std::int8_t stage, std::uint32_t count_out,
                             std::uint32_t code_out, std::uint32_t enabled_out) {
    if (stage != -1 && !p.binding.sections) return 0;  // only a cup with sections has other stages
    const auto& rules = season_rules(c, p, object);
    // Stage -1, the cup's own rounds, or one of its other stages (Rules::stages); any other has none.
    const CupStage own{rules.code, rules.rounds, 0, 0};
    if (stage != -1 && (stage < 0 || std::size_t(stage) >= rules.stages.size())) {
        if (p.binding.stage_in_r8) c.set(8, sext8(std::uint8_t(stage)));  // the original's `extsb r8,r4`
        return 0;
    }
    const auto& filed = stage == -1 ? own : rules.stages[std::size_t(stage)];
    const auto frame = role_frame(c, p, Role::stage_calendar);
    const Calls k{c, p, Role::stage_calendar};
    const auto rounds = std::uint32_t(filed.rounds.size());
    if (enabled_out) c.put8(enabled_out, 0);
    c.put16(count_out, rounds);
    c.put16(code_out, filed.code);
    const auto schedule = k(callee::allocate_block, filed.allocation_site, {rounds * round_size});
    if (!schedule) {
        report(c, p, frame, Role::stage_calendar, filed.allocation_site);
        if (p.binding.calendar_flag_in_r4) c.set(4, c.toc(toc::success));  // the original's `lwz r4,-0x7bac(r2)` to clear the flag
        return 0;
    }
    const auto year = [&] { return sext16(c.u16(object + competition::year)); };
    const bool at_exit = rules.sites == RuleSites::exit;
    for (std::uint32_t index = 0; index < rounds; ++index) {
        const auto& [round, field_12, field_14, per_extra, per_club, withdrawn, has_withdrawn] = filed.rounds[index];
        const auto back = [&](std::uint32_t target) {
            return at_exit ? p.binding.calendar_exit : k.at(target, filed.first_date_site + index);
        };
        competition_engine::call(c, callee::draw_date, back(callee::draw_date),
                                 {schedule, index, round.draw.day, round.draw.month, round.draw.next_year,
                                  sext8(std::uint8_t(round.draw.weekday)), year()});
        c.put32(frame.at(0x38), round.fixture_tail);
        competition_engine::call(c, callee::fixture_date, back(callee::fixture_date),
                                 {schedule, index, round.fixture.day, round.fixture.month, round.fixture.next_year,
                                  sext8(std::uint8_t(round.fixture.weekday)), round.fixture_kind, year()});
        const auto row = schedule + index * round_size;
        const auto& f = round.format;
        c.put16(row + 0x08, f.label);
        c.put16(row + 0x0a, f.index);
        c.put16(row + 0x0c, f.field_0c);
        c.put16(row + 0x0e, f.flags);
        c.put16(row + 0x10, f.field_10);
        if (field_12 != no_field_12) c.put16(row + 0x12, std::uint32_t(field_12));
        c.put8(row + 0x18, f.byte_18);
        if (field_14 != no_field_14) c.put32(row + 0x14, std::uint32_t(field_14));
        // The counts that move with the clubs the count byte counts (a signed byte) and with the object's clubs, or the withdrawn
        // values while the withdrawn byte is 1.
        const bool out = has_withdrawn && c.u8(object + p.binding.withdrawn_byte) == 1;
        const auto counted = [&](unsigned n, std::uint16_t value) {
            if (out) return std::uint32_t(withdrawn[n]);
            auto result = std::uint32_t(value);
            if (per_extra[n]) result += std::uint32_t(per_extra[n] * c.i8(object + p.binding.count_byte));
            if (per_club[n]) result += std::uint32_t(per_club[n] * c.i16(object + competition::club_count));
            return result;
        };
        c.put16(row + 0x1a, counted(0, f.entrants));
        c.put16(row + 0x1c, counted(1, f.ties));
        c.put16(row + 0x1e, counted(2, f.field_1e));
        c.put16(row + 0x20, counted(3, f.field_20));
        c.put8(row + 0x22, f.byte_22);
        c.put8(row + 0x23, f.leg_rule);
        c.put8(row + 0x24, f.byte_24);
        for (std::uint32_t n = 0; n < 3; ++n) c.put32(row + 0x6c + 4 * n, f.prizes[n]);
    }
    if (!at_exit)
        for (unsigned n = 0; n < p.binding.calendar_registers.size(); ++n)
            if (p.binding.calendar_registers[n] != leave) c.set(4 + n, std::uint32_t(p.binding.calendar_registers[n]));
    return schedule;
}

std::uint32_t configure(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::configure);
    const Calls k{c, p, Role::configure};
    c.put32(object + competition::word_28, season_rules(c, p, object).prize);
    // Virtual +0x44: this cup's stage_calendar for stage -1, its counts into the object.
    c.put32(object + cup::rounds,
            k.virtual_call(0x44, 0, {object, 0xffffffffu, object + competition::rounds, object + competition::code, 0}));
    return 1;
}
}
