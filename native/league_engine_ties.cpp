// The league engine's tie-break play-offs (PlayoffFormat::tie_breaks, Serie A and B): daily_update (+0x1c), the
// tie-break stage (create_playoff_stages), its result (club_event +0x4c) and the order of the tied clubs.
#include "league_engine_detail.hpp"
#include <algorithm>
#include <optional>
#include <stdexcept>

namespace cm::aot::league_engine {
namespace {
constexpr std::uint32_t tie_count = 0xec, word_ac = 0xac;
constexpr std::uint32_t points = 0x1c, slot = 0x04, mark = 0x40, tie_low = 0x42, tie_high = 0x43;
// TOC word: the qsort descriptor of the league's order 2 (league_base_detail.hpp toc::standings_order_2).
constexpr std::int32_t standings_order_2 = league_base::toc::standings_order_2;

std::uint32_t row_of(Cpu& c, std::uint32_t object, std::int32_t index) {
    return c.u32(object + league::standings) + std::uint32_t(index) * league::standing_row;
}

// The zone table into the frame at `zones`: the shipped bytes from the module's TOC data (`cell`) while the season's
// table is the shipped one, else the season's.
void copy_zones(Cpu& c, const TieBreaks& ties, const TieBreaks& shipped, std::int32_t cell, std::uint32_t zones) {
    const bool from_binary = std::ranges::equal(ties.zones, shipped.zones);
    for (std::uint32_t n = 0; n < ties.zones.size(); ++n)
        c.put8(zones + n, from_binary ? c.u8(c.toc(cell) + n) : ties.zones[n]);
}
// The European refill: the nation's places (UEFA_SEEDING writes two bytes at `seeding`) and the relegation places,
// by 32-bit signed indices as the original (a mutated count writes past the table, into the frame).
struct Refill { std::int32_t european = 0, uefa = 0; bool done = false; };
Refill refill_european(const Calls& k, std::uint32_t object, const TieBreaks& ties, std::uint32_t zones, std::uint32_t seeding) {
    auto& c = k.c;
    k(callee::seeding, 0,
      {c.u32(c.toc(k.p.binding.seeding)), c.u32(c.u32(object + competition::record) + comp::record::nation), seeding + 1,
       seeding});
    const auto european = std::int32_t(std::int8_t(c.u8(seeding + 1))), uefa = std::int32_t(std::int8_t(c.u8(seeding)));
    const auto at = [&](std::int32_t index) { return zones + std::uint32_t(index); };
    for (std::int32_t n = 1; std::int16_t(n) < european; ++n) c.put8(at(std::int16_t(n)), 2);
    for (std::int32_t n = 0; std::int16_t(n) < uefa; ++n) c.put8(at(european + std::int16_t(n)), 3);
    c.put8(at(uefa + european), 4);
    c.put8(at(uefa + european + 1), 4);
    for (std::int32_t n = 0; std::int16_t(n) < std::int8_t(c.u8(object + league::relegation)); ++n)
        c.put8(at(std::int32_t(ties.last_place) - std::int16_t(n)), 5);
    return {european, uefa, true};
}
// The loop's leftovers at the no-tie vt +0x9c (Binding::daily_left / playoff_left).
struct LoopState {
    std::int32_t index = 0;          // the loop's index at its end
    std::int32_t equal = -1;         // the last row level on points with the next (daily)
    bool last_equal = false;         // the last row compared was level with the next
    Refill refill;
    std::uint32_t zones = 0;
};
void leave_loop(Cpu& c, std::uint32_t object, const std::array<Binding::Loop, 7>& left, const LoopState& loop) {
    using Loop = Binding::Loop;
    const auto standings = c.u32(object + league::standings);
    const auto refill = [&]() -> std::optional<std::uint32_t> {
        if (!loop.refill.done) return std::nullopt;
        if (loop.refill.uefa > 0) return std::uint32_t(loop.refill.uefa - 8);
        if (loop.refill.european > 1) return std::uint32_t(loop.refill.european - 8);
        return std::nullopt;
    };
    for (unsigned n = 0; n < 7; ++n) {
        std::optional<std::uint32_t> value;
        switch (left[n]) {
        case Loop::natural: break;
        case Loop::zero: value = 0; break;
        case Loop::zones: value = loop.zones; break;
        case Loop::standings: if (loop.index > 0) value = standings; break;
        case Loop::standings_or_zones: if (loop.index > 0) value = loop.last_equal ? loop.zones : standings; break;
        case Loop::index: value = std::uint32_t(loop.index); break;
        case Loop::offset: value = std::uint32_t(loop.index) * league::standing_row; break;
        case Loop::offset_before: if (loop.index > 0) value = std::uint32_t(loop.index - 1) * league::standing_row; break;
        case Loop::row_before: if (loop.index > 0) value = row_of(c, object, loop.index - 1); break;
        case Loop::points_before:
            if (loop.index > 0) value = comp::sext16(c.u16(row_of(c, object, loop.index - 1) + points));
            break;
        case Loop::equal_or_uefa:
            if (loop.equal >= 0) value = std::uint32_t(loop.equal);
            else if (loop.refill.done && loop.refill.uefa > 0) value = std::uint32_t(loop.refill.uefa - 8);
            break;
        case Loop::refill: value = refill(); break;
        }
        if (value) c.set(4 + n, *value);
    }
}

// The original's frame for the tie routines (its image: TieFrame).
guest::Frame tie_frame(Cpu& c, std::uint32_t entry, const TieFrame& f) {
    return guest::Frame(c, entry, f.size, {.first_gpr = f.first_gpr});
}
}

std::uint32_t daily_update(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t day, std::uint32_t flag) {
    const auto& rules = season_rules(c, p, object);
    const Calls k{c, p, Role::daily_update};
    if (rules.playoff_format != PlayoffFormat::tie_breaks)
        throw std::logic_error("league engine: only a tie-break league has its own daily update");
    const auto& f = p.binding.daily_frame;
    const guest::Frame frame = tie_frame(c, p.binding.entry(Role::daily_update), f);
    const auto& ties = *rules.ties;
    // The shipped table is copied before the base's day (the European refill comes after the checks below).
    const auto zones = frame.at(f.zones);
    copy_zones(c, ties, *p.original->ties, p.binding.zones_daily, zones);
    // The base reads r6-r10 too: the original leaves its zone copy's words there.
    for (unsigned n = 0; n < 5; ++n) {
        const auto held = p.binding.daily_zone_registers[n];
        const auto table = c.toc(p.binding.zones_daily);
        if (held >= 0) c.set(6 + n, held == 5 ? table : held == 4 ? c.u16(table + 0x10) : c.u32(table + 4 * std::uint32_t(held)));
    }
    const auto result = k(callee::base_daily, 0, {object, day, flag});
    if (std::int8_t(c.u8(object + league::byte_e0)) == 0 || c.i32(object + competition::word_2c) != 0 ||
        std::int8_t(flag) == 0 || std::int8_t(c.u8(object + league::byte_e6)) == 0)
        return result;
    LoopState loop;
    loop.zones = zones;
    if (ties.european) loop.refill = refill_european(k, object, ties, zones, frame.at(f.seeding));
    c.put8(object + competition::byte_49, 0);
    bool found = false;
    std::int32_t index = 0;
    for (; std::int16_t(index) < c.i16(object + competition::club_count) - 1; ++index) {
        const auto row = row_of(c, object, std::int16_t(index));
        loop.last_equal = c.i16(row + points) == c.i16(row + league::standing_row + points);
        if (!loop.last_equal) continue;
        loop.equal = std::int16_t(index);
        if (std::int8_t(c.u8(zones + std::uint32_t(std::int16_t(index)))) ==
            std::int8_t(c.u8(zones + std::uint32_t(std::int16_t(index) + 1))))
            continue;
        found = true;
        sort_tied_clubs(c, p, object, std::uint32_t(c.i16(row + points)));
        if (ties.first_tie_only) break;
    }
    if (found) {
        // One tie-break stage: its array, then vt +0x30 (advance_stage builds it).
        c.put32(object + competition::word_2c, 1);
        c.put32(object + competition::stages, k(callee::allocate_block, 0, {c.u32(object + competition::word_2c) << 2}));
        k.virtual_call(0x30, 0, {object});
    } else {
        c.put8(object + league::byte_e0, 0);
        c.put8(object + league::byte_e6, 0);
        loop.index = std::int16_t(index);
        leave_loop(c, object, p.binding.daily_left, loop);
        k.virtual_call(0x9c, 1, {object});
    }
    return result;
}

void create_tie_break_stage(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto& rules = season_rules(c, p, object);
    const auto& ties = *rules.ties;
    const Calls k{c, p, Role::create_playoff_stages};
    const auto& f = p.binding.playoff_frame;
    const guest::Frame frame = tie_frame(c, p.binding.entry(Role::create_playoff_stages), f);
    const auto zones = frame.at(f.zones), list = frame.at(f.list);
    copy_zones(c, ties, *p.original->ties, p.binding.zones_playoff, zones);
    LoopState loop;
    loop.zones = zones;
    if (ties.european) loop.refill = refill_european(k, object, ties, zones, frame.at(f.seeding));
    // The pairs of rows level on points across a zone boundary: both clubs into the list, their tie places marked
    // (+0x43 the lower row + 1, +0x42 the upper row + 1, +0x40 1); a row level only with the row above keeps its own
    // place in both bytes.
    std::uint32_t count = 0;
    std::int32_t index = 0;
    for (; std::int16_t(index) < c.i16(object + competition::club_count); ++index) {
        const std::int32_t i = std::int16_t(index);
        const auto clubs = std::int32_t(c.i16(object + competition::club_count));
        if (i < clubs - 1) {
            const auto row = row_of(c, object, i);
            if (c.i16(row + points) == c.i16(row + league::standing_row + points) &&
                std::int8_t(c.u8(zones + std::uint32_t(i))) != std::int8_t(c.u8(zones + std::uint32_t(i + 1)))) {
                c.put32(list + std::uint32_t(std::int16_t(count)) * 4, c.u32(row));
                ++count;
                c.put32(list + std::uint32_t(std::int16_t(count)) * 4, c.u32(row_of(c, object, i + 1)));
                ++index;
                ++count;
                c.put8(row_of(c, object, i) + tie_high, std::uint32_t(i + 2));
                c.put8(row_of(c, object, i + 1) + tie_low, std::uint32_t(i + 1));
                c.put8(row_of(c, object, i) + mark, 1);
                c.put8(row_of(c, object, i + 1) + mark, 1);
                continue;
            }
        }
        if (i > 0) {
            const auto row = row_of(c, object, i);
            if (c.i16(row + points) == c.i16(row - league::standing_row + points)) {
                c.put8(row + tie_high, std::uint32_t(i + 1));
                c.put8(row_of(c, object, i) + tie_low, std::uint32_t(i + 1));
            }
        }
    }
    c.put8(object + tie_count, std::uint32_t(std::int16_t(count) / 2));
    // The calendar is the role's last glue site; with no tie and `settle_without_ties` vt +0x9c comes first.
    const auto& glue_sites = p.binding.sites[std::size_t(Role::create_playoff_stages)].calls;
    const auto calendar_site =
        std::size_t(std::ranges::count(glue_sites, callee::glue, &Site::target)) - 1;
    if (std::int8_t(c.u8(object + tie_count)) == 0) {
        c.put32(object + competition::word_2c, 0);
        c.put32(object + competition::last_stage, 0xffffffffu);
        c.put8(object + league::byte_e6, 0);
        if (ties.settle_without_ties) {
            loop.index = std::int16_t(index);
            leave_loop(c, object, p.binding.playoff_left, loop);
            c.set(4, 0);
            k.virtual_call(0x9c, 0, {object});
        }
        return;
    }
    const auto& stage = rules.stages[0];
    const auto rounds = frame.at(f.count), code = frame.at(f.code);
    const auto schedule = k.virtual_call(0x44, calendar_site, {object, 0, rounds, code, 0});
    const auto created = k(callee::allocate_object, 0, {cup_stage_size});
    if (created) {
        c.put32(frame.at(0x38), stage.type);
        c.put32(frame.at(0x3c), stage.extra);
        c.put32(frame.at(0x40), comp::sext16(c.u16(code)));
        c.put32(frame.at(0x44), stage.region);
        c.put32(frame.at(0x48), 0);
        c.put32(frame.at(0x4c), 0);
        c.put32(frame.at(0x50), 0);
        c.put32(frame.at(0x54), 0);  // no seeds
        k(callee::stage_construct, 0,
          {created, object, count, list, comp::sext16(c.u16(rounds)), c.u32(object + competition::record), schedule,
           comp::sext16(c.u16(object + competition::year))});
    }
    c.put32(c.u32(object + competition::stages), created);
    const auto first = c.u32(c.u32(object + competition::stages));
    if (!first) {
        report(c, p, frame.at(0), Role::create_playoff_stages, 0);
        return;
    }
    k(callee::free_block, 0, {schedule});
    k(callee::advance_round, 0, {c.u32(c.u32(object + competition::stages)), 0});
    c.put32(object + competition::last_stage, 0);
    // The table keeps its order from now on (league_base::table::tie_break keep_order).
    c.put8(object + league::tie_breaks, 6);
}

std::uint32_t tie_break_event(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t club, std::int8_t event,
                              std::int8_t stage, std::uint32_t fixture) {
    const guest::Frame frame(c, p.binding.entry(Role::club_event), p.binding.sites[std::size_t(Role::club_event)].frame,
                             {.first_gpr = 13});
    const Calls k{c, p, Role::club_event};
    const auto& held = p.binding.event_registers;
    for (const auto& [n, value] : {std::pair{held.object, object}, {held.club, club},
                                   {held.event, comp::sext8(std::uint8_t(event))}, {held.fixture, fixture}})
        if (n) c.set(n, value);
    // The table's outcomes are the base class's (0x104a47f0).
    if (stage == -1) return k(callee::record_place, 0, {object, club, comp::sext8(std::uint8_t(event))});
    if (event != 1) return 0xffffffffu;
    const auto& ties = *season_rules(c, p, object).ties;
    if (ties.resort_on_result) {
        c.put32(object + word_ac, 0);
        k(callee::sort_standings, 0, {object, 0});
    }
    // The winner of a tie-break goes above the other club of its fixture (+0x1c home, +0x20 away) when that club is
    // the row above (the two rows swap) or the row below; both rows' slot bytes are renumbered and their ties cleared.
    const auto opponent = [&](std::uint32_t row) {
        const auto other = c.u32(row);
        return other == c.u32(fixture + 0x1c) || other == c.u32(fixture + 0x20);
    };
    // The path the move takes, for the original's r4-r10 at the final calls (Binding::event_left).
    enum class Path { none, swap, below } path = Path::none;
    std::int32_t moved_index = 0;
    std::array<std::uint8_t, 0x44> moved{};  // the moved row's bytes before the swap
    std::int32_t index = 0;
    for (; std::int16_t(index) < c.i16(object + competition::club_count); ++index) {
        const std::int32_t i = std::int16_t(index);
        if (c.u32(row_of(c, object, i)) != club) continue;
        if (i > 0 && opponent(row_of(c, object, i - 1))) {
            const auto row = row_of(c, object, i);
            for (std::uint32_t n = 0; n < moved.size(); ++n) moved[n] = c.u8(row + n);
            path = Path::swap;
            const auto image = league_base::read_row(c, row);
            league_base::copy_row(c, row_of(c, object, i - 1), row);
            league_base::write_row(c, row_of(c, object, i - 1), image);
            c.put8(row_of(c, object, i) + slot, std::uint32_t(i));
            c.put8(row_of(c, object, i - 1) + slot, std::uint32_t(i - 1));
            c.put8(row_of(c, object, i) + mark, 0xff);
            c.put8(row_of(c, object, i - 1) + mark, 0xff);
            break;
        }
        // The row below, also past the table's last row (as the original).
        if (i < c.i16(object + competition::club_count) && opponent(row_of(c, object, i + 1))) {
            path = Path::below;
            moved_index = i;
            c.put8(row_of(c, object, i) + slot, std::uint32_t(i));
            c.put8(row_of(c, object, i + 1) + slot, std::uint32_t(i + 1));
            c.put8(row_of(c, object, i) + mark, 0xff);
            c.put8(row_of(c, object, i + 1) + mark, 0xff);
            break;
        }
    }
    // The last tie decided: the check disarmed (vt +0x9c), the day's fixtures redone (vt +0x18), and the check's
    // first byte set again.
    std::uint32_t row = 0;
    for (; std::int16_t(row) < c.i16(object + competition::club_count); ++row)
        if (std::int8_t(c.u8(row_of(c, object, std::int16_t(row)) + mark)) == 1) return 0xffffffffu;
    c.put8(object + league::byte_e6, 0);
    c.put8(object + league::byte_e0, 0);
    using Left = Binding::Left;
    const auto clubs = comp::sext16(c.u16(object + competition::club_count));
    for (unsigned n = 0; n < 7; ++n) {
        const auto& spec = p.binding.event_left[n];
        const auto left = path == Path::swap ? spec.swap : path == Path::below ? spec.below : spec.none;
        std::uint32_t value = 0;
        switch (left) {
        case Left::natural: continue;
        case Left::count_offset: value = row * league::standing_row; break;
        case Left::count: value = clubs; break;
        case Left::one: value = 1; break;
        case Left::event: value = comp::sext8(std::uint8_t(event)); break;
        case Left::fixture: value = fixture; break;
        case Left::standings: if (clubs == 0) continue; value = c.u32(object + league::standings); break;
        case Left::row_offset:
            value = std::uint32_t(path == Path::below ? moved_index : std::int32_t(clubs)) * league::standing_row;
            break;
        case Left::row_byte: value = moved[spec.offset]; break;
        case Left::row_half: value = comp::sext16(std::uint32_t(moved[spec.offset]) << 8 | moved[spec.offset + 1u]); break;
        }
        c.set(4 + n, value);
    }
    if (const auto* kept = p.binding.event_kept) {
        using Kept = Binding::Kept;
        const auto& regs = path == Path::swap ? kept->swap : path == Path::below ? kept->below : kept->none;
        const auto winner = path == Path::below ? moved_index : std::int16_t(index);
        for (unsigned n = 0; n < regs.size(); ++n) {
            const auto& r = regs[n];
            std::uint32_t value = 0;
            switch (r.kind) {
            case Kept::held: continue;
            case Kept::index: value = std::uint32_t(winner); break;
            case Kept::index_less_1: value = std::uint32_t(winner - 1); break;
            case Kept::offset: value = std::uint32_t(winner) * league::standing_row; break;
            case Kept::row: value = row_of(c, object, winner); break;
            case Kept::minus_1: value = 0xffffffffu; break;
            case Kept::byte: value = moved[r.offset]; break;
            case Kept::half: value = comp::sext16(std::uint32_t(moved[r.offset]) << 8 | moved[r.offset + 1u]); break;
            case Kept::word:
                value = std::uint32_t(moved[r.offset]) << 24 | std::uint32_t(moved[r.offset + 1u]) << 16 |
                        std::uint32_t(moved[r.offset + 2u]) << 8 | moved[r.offset + 3u];
                break;
            case Kept::count: value = clubs; break;
            }
            c.set(13 + n, value);
        }
    }
    k.virtual_call(0x9c, 0, {object});
    k.virtual_call(0x18, 1, {object, 0, 0});
    c.put8(object + league::byte_e0, 1);
    return 0xffffffffu;
}

void sort_tied_clubs(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t level) {
    const auto frame = role_frame(c, p, Role::sort_clubs);
    const Calls k{c, p, Role::sort_clubs};
    k(callee::head_to_head, 0, {object, c.u32(object + league::standings)});
    std::uint32_t first = 0, tied = 0;
    for (std::uint32_t index = 0; std::int16_t(index) < c.i16(object + competition::club_count); ++index) {
        const auto row = c.u32(object + league::standings) + index * league::standing_row;
        if (std::int16_t(level) != c.i16(row + points)) continue;
        if (!first) first = row;
        ++tied;
    }
    k(callee::qsort, 0, {first, comp::sext16(tied), league::standing_row, c.toc(standings_order_2)});
    std::uint32_t index = 0;
    for (; std::int16_t(index) < c.i16(object + competition::club_count); ++index)
        c.put8(c.u32(object + league::standings) + index * league::standing_row + slot, index);
    // The original's r3-r5 at its return (its renumbering loop's).
    c.set({{3, comp::sext16(index)}, {4, index * league::standing_row}, {5, index}});
}
}
