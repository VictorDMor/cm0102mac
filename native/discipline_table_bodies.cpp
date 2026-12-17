// DISCIPLINE.CPP table block (discipline_table.hpp): what the manager asks of the ruling bodies
// (RULING_BODY.CPP objects) on behalf of other modules, native-first.
#include "competition_overrides.hpp"
#include "compat/fixture_filter/query.hpp"
#include "compat/ruling_body/query.hpp"
#include "discipline_table.hpp"
#include "discipline_table_detail.hpp"

namespace cm::aot::discipline {
std::uint32_t governing_body(const guest::Cpu& c, std::uint32_t manager_object, std::uint32_t competition_object) {
    // +0x4a is not saved (the constructor restores it on every load), so a career's override is read here.
    const auto index = competition_overrides::ruling_body(c.s, competition_object, c.i8(competition_object + competition::ruling_body));
    if (index == no_ruling_body) return 0;
    return body_object(c, manager_object, std::uint32_t(std::int32_t(index)));
}

namespace {
namespace callee {
constexpr std::uint32_t virtual_call = 0x10781320, human_manager_check = 0x1014c2e0;
}
namespace vtable {
constexpr std::uint32_t competition_method = 8, all_bodies_method = 0xc;
}


// `lwz r12,0(r3); lwz r12,vtable_offset(r12); bl 0x10781320; lwz r2,0x14(r1)`: the glue switches the TOC for the
// method and leaves the caller's in the frame's linkage word. The caller sets r4... as the method reads them.
void call_virtual(guest::Cpu& c, std::uint32_t object, std::uint32_t vtable_offset, std::uint32_t return_address) {
    c.set(3, object);
    c.set(12, c.u32(c.u32(object) + vtable_offset));
    c.call(callee::virtual_call, return_address);
    c.set(2, c.u32(c.sp() + 0x14));
}
}

void notify_competition_body(guest::Cpu& c, std::uint32_t manager_object, std::uint32_t competition_id_at) {
    guest::Frame frame(c, 0x100df260, 0x40, {});
    const auto competition_at = competition_object(c, c.u32(competition_id_at));
    if (competition_at == 0) return;
    const auto body = governing_body(c, manager_object, competition_at);
    if (body == 0) return;
    call_virtual(c, body, vtable::competition_method, 0x100df2b8);
}

void notify_all_bodies(guest::Cpu& c, std::uint32_t manager_object, std::uint32_t argument) {
    guest::Frame frame(c, 0x100df2d0, 0x50, {.first_gpr = 28});
    for (std::int8_t index = 0; index < manager::body_count; ++index) {
        const auto body = body_object(c, manager_object, std::uint32_t(index));
        if (body == 0) continue;
        c.set(4, argument);
        call_virtual(c, body, vtable::all_bodies_method, 0x100df320);
    }
}

std::uint32_t is_suspended(guest::Cpu& c, std::uint32_t manager_object, std::uint32_t person,
                           std::uint32_t competition_id_at, std::uint32_t rule_argument_a, std::uint32_t rule_argument_b) {
    guest::Frame frame(c, 0x100e7920, 0x50, {.first_gpr = 27});
    if (!person_in_table(c, person)) return 0;
    if (c.u32(c.toc(table_toc::competitions)) == 0) return 0;
    const auto competition_at = competition_object(c, c.u32(competition_id_at));
    if (competition_at == 0) return 0;
    const auto ask = [&](std::uint32_t body, bool general, std::uint32_t back) {
        return rulebook::Body{body}.suspended(c, {person}, general, rule_argument_a, rule_argument_b, back);
    };
    // The general body (index 0) first, then the competition's own.
    if (ask(body_object(c, manager_object, 0), true, 0x100e79b0)) return 1;
    const auto body = governing_body(c, manager_object, competition_at);
    if (body == 0) return 0;
    if (!ask(body, false, 0x100e79f8)) return 0;
    const auto human_manager = c.u32(person + person_record::human_manager);
    if (human_manager != 0) {
        c.set({{3, human_manager}, {4, 0}, {5, 1}, {6, 0}, {7, 0}});
        c.call(callee::human_manager_check, 0x100e7a20);
        if (std::int8_t(c.r(3)) != 0) {
            // The human manager's list of 20 pointers: the first entry that is this person is cleared.
            auto list_at = c.u32(person + person_record::human_manager) + person_record::human_manager_list;
            for (std::int8_t n = 0; n < person_record::human_manager_list_size; ++n, list_at += 4)
                if (c.u32(list_at) == person) {
                    c.put32(list_at, 0);
                    break;
                }
        }
    }
    return 1;
}

std::uint32_t body_query_for_competition(guest::Cpu& c, std::uint32_t manager_object, std::uint32_t person,
                                         std::uint32_t competition_id_at) {
    guest::Frame frame(c, 0x100e7a90, 0x40, {});
    if (!person_in_table(c, person)) return 0;
    const auto competition_at = competition_object(c, c.u32(competition_id_at));
    if (competition_at == 0 || person == 0) return 0;
    const auto body = governing_body(c, manager_object, competition_at);
    if (body == 0) return 0;
    const rulebook::PersonId id{c.u32(person + person_record::id)};
    return rulebook::Body{body}.warning(c, id, c.u32(competition_at + competition::ruling_argument), 0x100e7b24);
}

std::uint32_t body_query_for_slot(guest::Cpu& c, std::uint32_t manager_object, std::uint32_t person, std::int8_t slot,
                                  std::uint32_t argument_a, std::uint32_t argument_b) {
    guest::Frame frame(c, 0x100e7b40, 0x40, {});
    if (!person_in_table(c, person)) return 0;
    // A null person passes the test above and is read here (the original's address 0).
    const auto index = c.i8(slot_address(row_address(c, manager_object, c.u32(person + person_record::id)), slot));
    if (index == no_ruling_body) return 0;
    const rulebook::Body body{body_object(c, manager_object, std::uint32_t(std::int32_t(index)))};
    return body.describe(c, {person}, argument_a, argument_b, 0x100e7bb0);
}

void match_day_fixture(guest::Cpu& c, std::uint32_t manager_object, std::uint32_t fixture_at, std::uint32_t argument) {
    guest::Frame frame(c, 0x100e6e90, 0x50, {.first_gpr = 28});
    const auto send = [&](std::uint32_t body, bool home, bool away, bool serve, std::uint32_t back) {
        rulebook::Body{body}.process(c, {fixture_at, argument, home, away, serve}, back);
    };
    const auto competition_id = c.i32(fixture_at + fixture::competition_id);
    std::uint32_t competition_at = 0;
    if (competition_id > -1) competition_at = competition_object(c, std::uint32_t(competition_id));
    if (competition_at != 0) {
        if (const auto body = governing_body(c, manager_object, competition_at); body != 0) {
            send(body, true, true, true, 0x100e6f1c);
            return;
        }
    }
    const fixture_filter::Friendlies filter{c.u32(c.toc(table_toc::fixture_filter))};
    if (!filter.contains(c, {c.u32(fixture_at + fixture::filter_word)}, 0x100e6f30) &&
        c.i32(fixture_at + fixture::competition_id) != c.i32(c.toc(table_toc::friendly_competition)))
        return;
    // Each side's league (a pointer at +0x30 of the side) has its own ruling body.
    const auto side_body = [&](std::uint32_t side_field) -> std::uint32_t {
        const auto league = c.u32(c.u32(fixture_at + side_field) + fixture::side_league);
        if (league == 0) return 0;
        const auto league_competition = competition_object(c, c.u32(league));
        return league_competition == 0 ? 0 : governing_body(c, manager_object, league_competition);
    };
    if (const auto body = side_body(fixture::home_side); body != 0) send(body, true, false, false, 0x100e6fb4);
    if (const auto body = side_body(fixture::away_side); body != 0) send(body, false, true, false, 0x100e701c);
}
}
