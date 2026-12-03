// The league engine's outcome roles: club_event (+0x4c), describe_fixture (+0x50), result_points (+0x70) and
// prepare_moves (+0xac).
#include "league_engine_detail.hpp"
#include "league_base.hpp"

namespace cm::aot::league_engine {
namespace {
// The playoff stage `stage` is, or null for the table (-1) or a stage the rules do not have.
const PlayoffStage* playoff_stage(const Rules& rules, std::int8_t stage) {
    return stage >= 0 && std::size_t(stage) < rules.stages.size() ? &rules.stages[std::size_t(stage)] : nullptr;
}

// The original's r28-r31 while describe_fixture's callees run, put back at its return (the caller's values).
class KeptRegisters {
public:
    explicit KeptRegisters(Cpu& c) : c_(c), saved_{c.r(28), c.r(29), c.r(30), c.r(31)} {}
    ~KeptRegisters() {
        for (unsigned n = 0; n < saved_.size(); ++n) c_.set(28 + n, saved_[n]);
    }
    KeptRegisters(const KeptRegisters&) = delete;
    KeptRegisters& operator=(const KeptRegisters&) = delete;

private:
    Cpu& c_;
    std::array<std::uint32_t, 4> saved_;
};
}

std::uint32_t club_event(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t club, std::int8_t event,
                         std::int8_t stage, std::uint32_t output, std::uint32_t fixture) {
    const auto& rules = season_rules(c, p, object);
    if (rules.playoff_format == PlayoffFormat::tie_breaks) return tie_break_event(c, p, object, club, event, stage, fixture);
    const auto frame = role_frame(c, p, Role::club_event);  // the link register and the callees' linkage words
    const Calls k{c, p, Role::club_event};
    const auto history = [&] { return c.u32(c.toc(toc::history)); };
    const auto record = [&] { return c.u32(object + competition::record); };
    if (stage == -1) {
        // The table's outcomes: the base class's (0x104a47f0) plus a playoff place (1).
        switch (event) {
        case 5: k(callee::staff_title, 0, {history(), club, record()}); break;
        case 0: k(callee::staff_promotion, 0, {history(), club, record(), 100}); break;
        case 1: {
            const auto& h = rules.table_honour;
            k(callee::staff_honour, 0, {history(), club, record(), h[0], h[1], h[2]});
            break;
        }
        case 3: k(callee::staff_relegation, 0, {history(), club, record()}); break;
        default: break;
        }
        return 0;
    }
    if (rules.playoff_events == PlayoffEvents::english) {
        // Whatever the stage: the club's row (the walk goes on past a club through a round).
        for (std::int32_t row = 0; row < c.i16(object + competition::club_count); ++row) {
            const auto at = std::uint32_t(row) * league::standing_row;
            if (c.u32(c.u32(object + league::standings) + at) != club) continue;
            const auto mark = [&](std::uint8_t value) { c.put8(c.u32(object + league::standings) + at + standing_mark, value); };
            if (event == 1) {
                k(callee::staff_promotion, 1, {history(), club, record(), 0x32});
                mark(0);
                c.put8(output, 1);
                return 0;
            }
            if (event == 0) {
                const auto& h = rules.playoff_honour;
                k(callee::staff_honour, 1, {history(), club, record(), h[0], h[1], h[2]});
            } else if (event == -1 || event == 2) {
                mark(0xfe);
                return 0;
            }
        }
        return 0;
    }
    const auto* playoff = playoff_stage(rules, stage);
    if (!playoff) return 0;
    // The club's standings row; a club found with another outcome keeps the walk going (as the original).
    for (std::int32_t row = 0; row < c.i16(object + competition::club_count); ++row) {
        const auto at = std::uint32_t(row) * league::standing_row;
        if (c.u32(c.u32(object + league::standings) + at) != club) continue;
        const auto mark = [&](std::uint8_t value) { c.put8(c.u32(object + league::standings) + at + standing_mark, value); };
        const bool beaten = event == 2 || event == -1;
        if (playoff->purpose == StagePurpose::promotion) {
            if (event == 1) {
                k(callee::staff_promotion, 1, {history(), club, record(), 0x32});
                mark(0);
                return 0;
            }
            if (beaten) {
                // The final's share between 30 and 50 by the fixture's halfword +0x34 (inferred: the leg).
                const auto share = k(callee::interpolated_share, 0,
                                        {0x1e, 0x32, comp::sext16(c.u16(fixture + 0x34)), 2});
                k(callee::staff_final_defeat, 0,
                     {history(), club, record(), comp::sext16(c.u16(fixture + 0x32)), comp::sext16(c.u16(fixture + 0x30)),
                      share});
                mark(0xfe);
                return 0;
            }
        } else {
            if (event == 1) {
                mark(0xfe);
                return 0;
            }
            if (beaten) {
                k(callee::staff_relegation, 1, {history(), club, record()});
                mark(3);
                return 0;
            }
        }
    }
    return 0;
}

void describe_fixture(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t club, std::uint32_t kind,
                      std::uint32_t stage, std::uint32_t mode, std::uint32_t pass, std::uint8_t stack_byte,
                      std::uint8_t form, std::uint32_t output) {
    // The original's frame (0x60) and its r29-r31 (and r28 on the text paths) at every call: 0x1074bab0 copies a
    // 0xd0-byte row of its own stack into the text object, whose bytes past the name are what the earlier callees
    // (the formatter, 0x1074b830, COMP's text) left there, their saved registers among them (fidelity.md).
    const auto frame = role_frame(c, p, Role::describe_fixture);
    const KeptRegisters kept(c);
    const Calls k{c, p, Role::describe_fixture};
    const auto buffer = c.toc(toc::text), clubs_cell = c.toc(toc::clubs);
    const auto& allocation = p.binding.describe_registers;
    for (unsigned n = 0; n < 3; ++n) {
        using Held = Binding::DescribeHeld;
        const auto held = allocation.held[n];
        c.set(29 + n, held == Held::output ? output : held == Held::buffer ? buffer : clubs_cell);
    }
    c.set(allocation.form_register, form);
    c.set(allocation.byte_register, stack_byte);

    // The playoff outcomes with the league's own wording: the text's pool offset and the wording (1 the promotion's,
    // 2 the relegation's: the order of their formatter, 0x1074b830 and 0x1074bab0 sites).
    const auto* playoff = playoff_stage(season_rules(c, p, object), std::int8_t(stage));
    std::uint32_t text = 0, wording = 0;
    if (std::int8_t(form) == 0 && playoff) {
        if (std::int8_t(kind) == 1 && playoff->purpose == StagePurpose::promotion) {
            text = p.binding.text.promotion;
            wording = 1;
        } else if (std::int8_t(kind) == -1 && playoff->purpose == StagePurpose::relegation) {
            text = p.binding.text.relegation;
            wording = 2;
        }
    }
    if (!wording) {
        // COMP.CPP's fate text, with the original's r10 (0) and its stack arguments as parameters.
        // r3-r9 are the caller's still; the last three arguments go on the stack.
        c.put32(frame.at(0x38), stack_byte);
        c.put32(frame.at(0x3c), form);
        c.put32(frame.at(0x40), output);
        c.set(10, 0);
        k(callee::fate_text, std::int8_t(form) != 0 ? 0 : 1);
        (void)mode;
        (void)pass;
        return;
    }
    // "<club> win promotion" / "<club> relegated", then the club's link.
    const auto row = club * club::size;  // `mulli`: 32-bit
    c.set(28, row);
    const auto pool = c.toc(p.binding.pool_slot);
    if (allocation.pool_in_r10) c.set(10, pool);
    const auto gender = comp::sext8(c.u8(c.u32(clubs_cell) + row + club::name_gender));
    const auto site = wording - 1;
    k(callee::format, site, {buffer, pool + text, gender, gender, c.u32(clubs_cell) + row + club::name});
    k(callee::set_text, site, {output, buffer});
    k(callee::append_link, site,
         {output, c.u32(clubs_cell) + row + club::name, 0x7d5, c.u32(clubs_cell) + row});
}

void result_points(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t club, std::int8_t kind,
                   std::uint32_t first, std::uint32_t second, std::uint32_t third) {
    const auto frame = role_frame(c, p, Role::result_points);
    const auto row = Calls{c, p, Role::result_points}(callee::stats_row, 0, {c.u32(object + competition::stats), club});
    const auto& marks = stored_rules(c, p, object).marks;  // by the season's stored format (StoredFormat)
    // Compared as the low bytes, stored as the low bytes.
    const auto band_of = [&](std::uint32_t value) -> const Band* {
        for (const auto& band : marks.bands)
            if ((value & 0xff) >= band.first && (value & 0xff) < band.end) return &band;
        return nullptr;
    };
    if (kind == -1) {
        if (const auto* band = band_of(second)) second = band->first;
        if (const auto* band = band_of(third)) third = band->end - 1u;
    } else if (kind == 0 && marks.playoff == PlayoffMarks::offset) {
        // Places first..last of the stage become the table's (compared as the low bytes, signed as the original's `cmpwi`).
        const auto moved = [&](std::uint32_t& value) {
            if ((value & 0xff) >= marks.first && (value & 0xff) <= marks.last) value = (value & 0xff) + marks.offset;
        };
        moved(first);
        moved(second);
        moved(third);
    } else if (kind == 0) {
        ++first;
        ++second;
        ++third;
    } else if (kind == 1 && marks.playoff == PlayoffMarks::serie_c) {
        if ((second & 0xff) == 2) second = marks.promoted[1];
        else if ((second & 0xff) == 1) second = marks.promoted[0];
    }
    c.put8(row + 0x76, first);
    c.put8(row + 0x77, second);
    c.put8(row + 0x78, third);
    if (p.binding.result_r4_kind) c.set(4, comp::sext8(std::uint8_t(kind)));  // the original's r4 at return: the kind, `extsb`
}

void prepare_moves(Cpu& c, const Profile& p, std::uint32_t object) {
    if (season_rules(c, p, object).moves == MovePlaces::table) {
        league_base::mark_clubs_of_competition(c, object);
        return;
    }
    // The first playoff stage, read before anything is written (a missing stages array faults there, as the original).
    const auto stage = c.u32(c.u32(object + competition::stages));
    // The base class's places (0x104aa340, inlined by the original): the clubs of the league's own record get it and
    // their standings row + 1.
    for (std::uint32_t row = 0; std::int16_t(row) < c.i16(object + competition::club_count); ++row) {
        const auto at = row * league::standing_row;
        const auto record = c.u32(object + competition::record);
        const auto club_row = c.u32(c.u32(object + league::standings) + at);
        if (c.u32(club_row + club::division) != record) continue;
        c.put32(club_row + club::placed_in, record);
        c.put8(c.u32(c.u32(object + league::standings) + at) + club::place, row + 1);
    }
    // Then its entrants: the winner 2nd, the runner-up 3rd, the others from 4th in entry order.
    std::uint32_t index = 0, offset = 0, next = 4;
    for (; std::int16_t(index) < c.i16(stage + competition::club_count); ++index, offset += entrant::size) {
        const auto at = c.u32(stage + entrant::table) + offset;
        const auto state = c.i8(at + entrant::state);
        const auto place = state == 1 ? 2u : state == 2 ? 3u : next++;
        c.put8(c.u32(at + entrant::club) + club::place, place);
    }
    // The registers the original leaves (0x104a9160 passes r4-r9 on to its next virtual call).
    c.set({{3, comp::sext16(index)}, {4, 3}, {5, 2}, {6, offset}, {7, index}, {8, stage}, {9, next}});
}
}
