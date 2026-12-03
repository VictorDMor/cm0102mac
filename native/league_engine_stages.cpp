// The league engine's stage roles: stage_calendar (+0x44), advance_stage (+0x30) and create_playoff_stages.
#include "league_engine_detail.hpp"
#include <algorithm>
#include <stdexcept>

namespace cm::aot::league_engine {
namespace {
// A knockout round row (cup_base_detail.hpp's Round).
constexpr std::uint32_t knockout_row = 0x78;

std::uint32_t sext8(std::uint32_t value) { return comp::sext8(value); }
std::uint32_t sext16(std::uint32_t value) { return comp::sext16(value); }

void format_round(Cpu& c, std::uint32_t object, std::uint32_t round, const RoundFormat& f) {
    // `extsb` of the tie count, read for each field as the original.
    const auto ties = [&] { return sext8(c.u8(object + 0xec)); };
    c.put16(round + 0x08, f.label);
    c.put16(round + 0x0a, f.index);
    c.put16(round + 0x0c, f.field_0c);
    c.put16(round + 0x0e, f.flags);
    c.put16(round + 0x10, f.field_10);
    c.put8(round + 0x18, f.byte_18);
    c.put16(round + 0x1a, f.sized_by_ties ? ties() << 1 : f.entrants);
    c.put16(round + 0x1c, f.sized_by_ties ? ties() : f.ties);
    c.put16(round + 0x1e, f.sized_by_ties ? ties() << 1 : f.field_1e);
    c.put16(round + 0x20, f.field_20);
    c.put8(round + 0x22, f.byte_22);
    c.put8(round + 0x23, f.leg_rule);
    c.put8(round + 0x24, f.byte_24);
    for (std::uint32_t n = 0; n < f.prizes.size(); ++n) c.put32(round + 0x6c + 4 * n, f.prizes[n]);
}
}

std::uint32_t stage_calendar(Cpu& c, const Profile& p, std::uint32_t object, std::int8_t stage, std::uint32_t count_out,
                             std::uint32_t code_out, std::uint32_t enabled_out) {
    const auto frame = role_frame(c, p, Role::stage_calendar);
    const Calls k{c, p, Role::stage_calendar};
    const auto& rules = season_rules(c, p, object);
    // `lha` of the season: the dates' year shift, sign-extended.
    const auto year = [&] { return sext16(c.u16(object + competition::year)); };

    // A league with December rounds (DecemberRounds) checks the December day between its allocation and its stages' reports.
    const std::size_t stage_checks = rules.december ? 2 : 1;
    if (stage == -1) {
        if (enabled_out) c.put8(enabled_out, 1);
        const auto* december = rules.december;
        const auto rounds = std::uint32_t(rules.calendar.size() + (december ? december->variants[0].rounds.size() +
                                                                                   december->closing.rounds.size() : 0));
        c.put16(count_out, rounds);
        c.put16(code_out, rules.league_code);
        const auto schedule = k(callee::allocate_block, 0, {rounds * league::round_row});
        if (!schedule) {
            report(c, p, frame, Role::stage_calendar, 0);
            return 0;
        }
        // A part's rounds from its own call sites (the sites are in calendar order within a part).
        const auto file = [&](const CalendarPart& part) {
            std::size_t slots = part.slot_site;
            for (std::uint32_t n = 0; n < part.rounds.size(); ++n) {
                const auto& round = part.rounds[n];
                const std::uint32_t index = part.first_round + n;
                // 0x104a9810's ninth argument (the round's word +0x48) is on the stack.
                c.put32(frame.at(0x38), 0);
                k(callee::round_date, part.date_site + n,
                  {schedule, index, round.date.day, round.date.month, round.date.next_year,
                   sext8(std::uint8_t(round.date.weekday)), round.kind, year()});
                if (!rules.tv_kickoff_slots) {
                    // One unscheduled slot at the round's first slot's site.
                    const auto& none = unscheduled[0];
                    k(callee::match_slot, slots,
                      {schedule, index, 0, sext16(std::uint16_t(none.first)), sext8(std::uint8_t(none.second)),
                       sext8(std::uint8_t(none.third)), none.tail});
                    slots += round.slots.size();
                    continue;
                }
                for (std::uint32_t slot = 0; slot < round.slots.size(); ++slot) {
                    const auto& s = round.slots[slot];
                    k(callee::match_slot, slots++,
                      {schedule, index, slot, sext16(std::uint16_t(s.first)), sext8(std::uint8_t(s.second)),
                       sext8(std::uint8_t(s.third)), s.tail});
                }
            }
        };
        file({rules.calendar, 0, 0, 0});
        if (december) {
            // The day of the pivot round counted from 1 December of the season's year (the year `lhz`, r7 -1), 16-bit as the
            // original's `extsh`, and its distance from the first variant's day compared unsigned.
            const auto date = k(callee::make_date, 0, {frame.at(0x40), 1, 11, c.u16(object + competition::year), 0xffffffffu});
            const auto day = std::int16_t(std::uint16_t(c.u16(schedule + december->pivot * league::round_row) - c.u16(date) + 1));
            const auto variant = std::uint32_t(std::int32_t(day)) - std::uint32_t(std::int32_t(december->first));
            if (variant < december->variants.size()) {
                file(december->variants[variant]);
            } else {
                report(c, p, frame, Role::stage_calendar, 1);
                file(december->fallback);
            }
            file(december->closing);
        }
        return schedule;
    }
    // The stages by the season's stored format (StoredFormat).
    const auto& phase = stored_rules(c, p, object);
    if (stage < 0 || std::size_t(stage) >= phase.stages.size()) {
        if (p.binding.stage_in_r8) c.set(8, sext8(std::uint8_t(stage)));  // the original's `extsb r8,r4`
        return 0;
    }
    const auto& playoff = phase.stages[std::size_t(stage)];
    // The draw and fixture dates' sites follow on from the earlier stages' rounds.
    std::size_t earlier = 0;
    for (std::size_t s = 0; s < std::size_t(stage); ++s) earlier += phase.stages[s].rounds.size();
    if (enabled_out) c.put8(enabled_out, 0);
    const auto rounds = std::uint32_t(playoff.rounds.size());
    c.put16(count_out, rounds);
    c.put16(code_out, playoff.code);
    const auto schedule = k(callee::allocate_block, std::size_t(stage) + 1, {rounds * knockout_row});
    if (!schedule) {
        report(c, p, frame, Role::stage_calendar, std::size_t(stage) + stage_checks);
        return 0;
    }
    if (playoff.zero_rows)
        for (std::uint32_t at = 0; at < rounds * knockout_row; ++at) c.put8(schedule + at, 0);
    for (std::uint32_t index = 0; index < rounds; ++index) {
        const auto& round = playoff.rounds[index];
        k(callee::draw_date, earlier + index,
          {schedule, index, round.draw.day, round.draw.month, round.draw.next_year, sext8(std::uint8_t(round.draw.weekday)),
           year()});
        // 0x10485570's last argument (the round's word) is on the stack.
        c.put32(frame.at(0x38), round.fixture_tail);
        k(callee::fixture_date, earlier + index,
          {schedule, index, round.fixture.day, round.fixture.month, round.fixture.next_year,
           sext8(std::uint8_t(round.fixture.weekday)),
           round.fixture_kind, year()});
        format_round(c, object, schedule + index * knockout_row, round.format);
    }
    // r4-r9 as the original's format stores leave them, where its clone says so (league_engine_detail.hpp).
    if (playoff.binding_registers && std::size_t(stage) < p.binding.stage_registers.size())
        for (unsigned n = 0; n < 6; ++n) {
            const auto value = p.binding.stage_registers[std::size_t(stage)][n];
            if (value == natural) continue;
            c.set(4 + n, value == twice_ties ? sext8(c.u8(object + 0xec)) << 1 : std::uint32_t(value));
        }
    return schedule;
}

void advance_stage(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::advance_stage);
    const auto count = c.u32(object + competition::word_2c);
    const auto last = c.i32(object + competition::last_stage);
    if (last >= std::int32_t(count - 1)) {
        report(c, p, frame, Role::advance_stage, 0);
        return;
    }
    c.put32(object + competition::last_stage, std::uint32_t(last) + 1);
    // The table is over: the first advance builds every playoff stage at once (and moves last_stage past them).
    if (c.i32(object + competition::last_stage) == 0) create_playoff_stages(c, p, object);
    else c.set({{4, count}, {5, std::uint32_t(last)}});  // the original's r4 and r5 at its return
}

void create_playoff_stages(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto& rules = stored_rules(c, p, object);
    if (rules.playoff_format == PlayoffFormat::tie_breaks) {
        create_tie_break_stage(c, p, object);
        return;
    }
    const auto frame = role_frame(c, p, Role::create_playoff_stages);
    const Calls k{c, p, Role::create_playoff_stages};
    const auto standings = [&] { return c.u32(object + league::standings); };

    if (rules.champion == ChampionCup::enters) {
        // The champion takes the cup's first entrant row, or the second when the first is taken.
        if (!p.binding.champion_cup_slot) throw std::logic_error("league engine: the champion's cup has no binding");
        const auto cup = comp::competition_object(c, c.u32(c.toc(p.binding.champion_cup_slot)));
        const auto entrants = c.u32(cup + entrant::table);
        const auto champion = c.u32(standings());
        c.put32(c.u32(entrants + entrant::club) != 0 ? entrants + entrant::size + entrant::club : entrants + entrant::club,
                champion);
    }
    // The stages' clubs (four words, reused by every stage) and, in the frame, each stage's count (+0x5a), code
    // (+0x58) and seed bytes (+0x5c).
    const auto clubs = k(callee::allocate_block, 0,
                         {rules.clubs_per_playoff_club ? sext8(c.u8(object + league::playoff_clubs)) * 4 : 0x10});
    if (!clubs) {
        report(c, p, frame, Role::create_playoff_stages, 0);
        return;
    }
    const auto count = frame.at(0x5a), code = frame.at(0x58);
    const auto stages = rules.stages.size();
    for (std::size_t index = 0; index < stages; ++index) {
        const auto& stage = rules.stages[index];
        const bool last = index + 1 == stages;
        const auto seeds = frame.at(stage.seeds_offset);
        for (std::uint32_t n = 0; n < stage.place_count; ++n) {
            c.put32(clubs + 4 * n, c.u32(standings() + stage.places[n] * league::standing_row));
            c.put8(seeds + n, stage.seed_bytes.empty() ? stage.places[n] : stage.seed_bytes[n]);
        }
        if (index == 0 && p.binding.first_seeds && !p.original->stages.empty() &&
            stage.places == p.original->stages[0].places) {
            const auto shipped = c.r(2) + std::uint32_t(p.binding.first_seeds);
            c.put16(seeds, c.u16(shipped));
            c.put16(seeds + 2, c.u16(shipped + 2));
        }
        // The original's r8 at the first stage's calendar call: the standings it read the clubs from.
        if (index == 0) c.set(8, standings());
        // Virtual +0x44: the calendar of the stage.
        const auto schedule = k.virtual_call(0x44, index, {object, std::uint32_t(index), count, code, 0});
        const auto created = k(callee::allocate_object, index, {cup_stage_size});
        if (created) {
            // CUP_STAGE's stack arguments (cup_stage_lifetime.cpp): the stage's type, `extra`, the code as its
            // extra rounds, the region, no custom draw, not numbered, no identifier, the seeds.
            c.put32(frame.at(0x38), stage.type);
            c.put32(frame.at(0x3c), stage.extra);
            c.put32(frame.at(0x40), stage.code_argument < 0 ? sext16(c.u16(code)) : std::uint32_t(stage.code_argument));
            c.put32(frame.at(0x44), stage.region);
            c.put32(frame.at(0x48), stage.draw_argument);
            c.put32(frame.at(0x4c), 0);
            c.put32(frame.at(0x50), 0);
            c.put32(frame.at(0x54), stage.seeds_argument ? seeds : 0);
            // The entrant count is the table's playoff byte (+0xc1) for every stage, the playout too.
            k(callee::stage_construct, index,
              {created, object, sext8(c.u8(object + league::playoff_clubs)), clubs, sext16(c.u16(count)),
               c.u32(object + competition::record), schedule, sext16(c.u16(object + competition::year))});
        }
        const auto slot = c.u32(object + competition::stages) + std::uint32_t(index) * 4;
        c.put32(slot, created);
        // The last stage frees the clubs and its schedule before its check; the first frees its schedule only after
        // its first round's draw, and a failed first stage leaks both (as the original). The free sites: the first
        // stage's schedule, then the last stage's two.
        if (last) {
            const auto first = p.binding.schedule_freed_first ? schedule : clubs;
            k(callee::free_block, 1, {first});
            k(callee::free_block, 2, {first == clubs ? schedule : clubs});
        }
        const auto created_stage = c.u32(c.u32(object + competition::stages) + std::uint32_t(index) * 4);
        if (!created_stage) {
            report(c, p, frame, Role::create_playoff_stages, index + 1);
            return;
        }
        k(callee::advance_round, index, {created_stage, 0});
        if (!last) k(callee::free_block, 0, {schedule});
    }
    if (p.binding.playoffs_set_last_stage) c.put32(object + competition::last_stage, std::uint32_t(stages) - 1);
}
}
