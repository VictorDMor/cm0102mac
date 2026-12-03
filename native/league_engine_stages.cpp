// The league engine's stage roles: stage_calendar (+0x44), advance_stage (+0x30) and create_playoff_stages.
#include "league_engine_detail.hpp"
#include <algorithm>
#include <stdexcept>

namespace cm::aot::league_engine {
namespace {
// The original's call sites in a stage's calendar, per stage (the Serie C shape has two; a later stage reuses the
// last one's, a later round the last round's: return addresses only).
struct StageSites {
    std::uint32_t allocation, report, name, extension;
    std::array<std::array<std::uint32_t, 2>, 2> rounds;  // the draw's and the fixture's return offsets
    // r4-r9 as the original's stores of the last round's format leave them (its register allocation; its callers'
    // callers can read them).
    std::array<std::uint32_t, 6> leftover;
};
constexpr std::array<StageSites, 2> calendar_sites{{
    {0xb00, 0xb1c, 0x78, 0x48, {{{0xb7c, 0xba8}, {0xc28, 0xc54}}}, {0x802, 2, 5, 0x800, 0, 1}},
    {0xcec, 0xd08, 0x58, 0x40, {{{0xd68, 0xd94}, {0xd68, 0xd94}}}, {0x800, 2, 4, 5, 0x200, 0}},
}};
// The playoff routine's per-stage sites (C1 layout; Binding::playoff_shift moves them for a clone without the
// champion step).
struct PlayoffSites {
    std::uint32_t calendar, allocation, construct, report, name, extension, advance;
};
constexpr std::array<PlayoffSites, 2> playoff_sites{{
    {0x128, 0x13c, 0x19c, 0x1c8, 0x98, 0x68, 0x210},
    {0x238, 0x298, 0x2f8, 0x334, 0x78, 0x60, 0x37c},
}};

// A knockout round row (cup_base_detail.hpp's Round).
constexpr std::uint32_t knockout_row = 0x78;

std::uint32_t sext8(std::uint32_t value) { return comp::sext8(value); }
std::uint32_t sext16(std::uint32_t value) { return comp::sext16(value); }

void format_round(Cpu& c, std::uint32_t round, const RoundFormat& f) {
    c.put16(round + 0x08, f.label);
    c.put16(round + 0x0a, f.index);
    c.put16(round + 0x0c, f.field_0c);
    c.put16(round + 0x0e, f.flags);
    c.put16(round + 0x10, f.field_10);
    c.put8(round + 0x18, f.byte_18);
    c.put16(round + 0x1a, f.entrants);
    c.put16(round + 0x1c, f.ties);
    c.put16(round + 0x1e, f.field_1e);
    c.put16(round + 0x20, f.field_20);
    c.put8(round + 0x22, f.byte_22);
    c.put8(round + 0x23, f.leg_rule);
    c.put8(round + 0x24, f.byte_24);
    for (std::uint32_t n = 0; n < f.prizes.size(); ++n) c.put32(round + 0x6c + 4 * n, f.prizes[n]);
}
}

std::uint32_t stage_calendar(Cpu& c, const Profile& p, std::uint32_t object, std::int8_t stage, std::uint32_t count_out,
                             std::uint32_t code_out, std::uint32_t enabled_out) {
    const StackFrame frame(c, 0xd0);
    const auto entry = p.binding.entry(Role::stage_calendar);
    const auto& lines = p.binding.lines.calendar;
    const auto& rules = season_rules(c, p, object);
    // `lha` of the season: the dates' year shift, sign-extended.
    const auto year = [&] { return sext16(c.u16(object + competition::year)); };

    if (stage == -1) {
        if (enabled_out) c.put8(enabled_out, 1);
        const auto rounds = std::uint32_t(rules.calendar.size());
        c.put16(count_out, rounds);
        c.put16(code_out, rules.league_code);
        const auto schedule = call(c, callee::allocate_block, entry + 0x54, {rounds * league::round_row});
        if (!schedule) {
            report(c, p, frame, entry + 0x70, 0x98, 0x50, lines[0]);
            return 0;
        }
        for (std::uint32_t index = 0; index < rounds; ++index) {
            const auto& round = rules.calendar[index];
            // 0x104a9810's ninth argument (the round's word +0x48) is on the stack.
            c.put32(frame.at(0x38), 0);
            call(c, callee::round_date, entry + 0xdc + 0x4c * std::min(index, 33u),
                 {schedule, index, round.date.day, round.date.month, round.date.next_year, round.date.weekday, round.kind,
                  year()});
            for (std::uint32_t slot = 0; slot < round.slots.size(); ++slot) {
                const auto& s = round.slots[slot];
                call(c, callee::match_slot, entry + 0xfc + 0x4c * std::min(index, 33u),
                     {schedule, index, slot, sext16(std::uint16_t(s.first)), sext8(std::uint8_t(s.second)),
                      sext8(std::uint8_t(s.third)), s.tail});
            }
        }
        return schedule;
    }
    if (stage < 0 || std::size_t(stage) >= rules.stages.size()) {
        c.set(8, sext8(std::uint8_t(stage)));  // the original's `extsb r8,r4`
        return 0;
    }
    const auto& playoff = rules.stages[std::size_t(stage)];
    const auto& sites = calendar_sites[std::min<std::size_t>(std::size_t(stage), calendar_sites.size() - 1)];
    if (enabled_out) c.put8(enabled_out, 0);
    const auto rounds = std::uint32_t(playoff.rounds.size());
    c.put16(count_out, rounds);
    c.put16(code_out, playoff.code);
    const auto schedule = call(c, callee::allocate_block, entry + sites.allocation, {rounds * knockout_row});
    if (!schedule) {
        report(c, p, frame, entry + sites.report, sites.name, sites.extension, lines[std::min<std::size_t>(std::size_t(stage) + 1, 2)]);
        return 0;
    }
    for (std::uint32_t index = 0; index < rounds; ++index) {
        const auto& round = playoff.rounds[index];
        const auto& back = sites.rounds[std::min<std::uint32_t>(index, 1)];
        call(c, callee::draw_date, entry + back[0],
             {schedule, index, round.draw.day, round.draw.month, round.draw.next_year, round.draw.weekday, year()});
        // 0x10485570's last argument (the round's word) is on the stack.
        c.put32(frame.at(0x38), round.fixture_tail);
        call(c, callee::fixture_date, entry + back[1],
             {schedule, index, round.fixture.day, round.fixture.month, round.fixture.next_year, round.fixture.weekday,
              round.fixture_kind, year()});
        format_round(c, schedule + index * knockout_row, round.format);
    }
    for (unsigned n = 0; n < sites.leftover.size(); ++n) c.set(4 + n, sites.leftover[n]);
    return schedule;
}

void advance_stage(Cpu& c, const Profile& p, std::uint32_t object) {
    const StackFrame frame(c, 0x70);
    const auto entry = p.binding.entry(Role::advance_stage);
    const auto count = c.u32(object + competition::word_2c);
    const auto last = c.i32(object + competition::last_stage);
    if (last >= std::int32_t(count - 1)) {
        report(c, p, frame, entry + 0x44, 0x40, 0x38, p.binding.lines.advance_stage);
        return;
    }
    c.put32(object + competition::last_stage, std::uint32_t(last) + 1);
    // The table is over: the first advance builds every playoff stage at once (and moves last_stage past them).
    if (c.i32(object + competition::last_stage) == 0) create_playoff_stages(c, p, object);
    else c.set({{4, count}, {5, std::uint32_t(last)}});  // the original's r4 and r5 at its return
}

void create_playoff_stages(Cpu& c, const Profile& p, std::uint32_t object) {
    const StackFrame frame(c, 0x100);
    const auto& rules = season_rules(c, p, object);
    const auto base = p.binding.entry(Role::create_playoff_stages) + std::uint32_t(p.binding.playoff_shift);
    const auto& lines = p.binding.lines.playoff;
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
    const auto clubs = call(c, callee::allocate_block, base + 0x7c, {0x10});
    if (!clubs) {
        report(c, p, frame, base + 0x98, 0xb8, 0x70, lines[0]);
        return;
    }
    const auto count = frame.at(0x5a), code = frame.at(0x58), seeds = frame.at(0x5c);
    const auto stages = rules.stages.size();
    for (std::size_t index = 0; index < stages; ++index) {
        const auto& stage = rules.stages[index];
        const auto& sites = playoff_sites[std::min<std::size_t>(index, playoff_sites.size() - 1)];
        const bool last = index + 1 == stages;
        for (std::uint32_t n = 0; n < stage.places.size(); ++n) {
            c.put32(clubs + 4 * n, c.u32(standings() + stage.places[n] * league::standing_row));
            c.put8(seeds + n, stage.places[n]);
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
        const auto schedule = comp::virtual_call(c, 0x44, base + sites.calendar, {object, std::uint32_t(index), count, code, 0});
        const auto created = call(c, callee::allocate_object, base + sites.allocation, {cup_stage_size});
        if (created) {
            // CUP_STAGE's stack arguments (cup_stage_lifetime.cpp): the stage's type, `extra`, the code as its
            // extra rounds, the region, no custom draw, not numbered, no identifier, the seeds.
            c.put32(frame.at(0x38), stage.type);
            c.put32(frame.at(0x3c), stage.extra);
            c.put32(frame.at(0x40), sext16(c.u16(code)));
            c.put32(frame.at(0x44), stage.region);
            c.put32(frame.at(0x48), 0);
            c.put32(frame.at(0x4c), 0);
            c.put32(frame.at(0x50), 0);
            c.put32(frame.at(0x54), seeds);
            // The entrant count is the table's playoff byte (+0xc1) for every stage, the playout too.
            call(c, callee::stage_construct, base + sites.construct,
                 {created, object, sext8(c.u8(object + league::playoff_clubs)), clubs, sext16(c.u16(count)),
                  c.u32(object + competition::record), schedule, sext16(c.u16(object + competition::year))});
        }
        const auto slot = c.u32(object + competition::stages) + std::uint32_t(index) * 4;
        c.put32(slot, created);
        // The last stage frees the clubs and its schedule before its check; the first frees its schedule only after
        // its first round's draw, and a failed first stage leaks both (as the original).
        if (last) {
            const auto first = p.binding.schedule_freed_first ? schedule : clubs;
            call(c, callee::free_block, base + 0x308, {first});
            call(c, callee::free_block, base + 0x310, {first == clubs ? schedule : clubs});
        }
        const auto created_stage = c.u32(c.u32(object + competition::stages) + std::uint32_t(index) * 4);
        if (!created_stage) {
            report(c, p, frame, base + sites.report, sites.name, sites.extension, lines[std::min<std::size_t>(index + 1, 2)]);
            return;
        }
        call(c, callee::advance_round, base + sites.advance, {created_stage, 0});
        if (!last) call(c, callee::free_block, base + 0x218, {schedule});
    }
    c.put32(object + competition::last_stage, std::uint32_t(stages) - 1);
}
}
