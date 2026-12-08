// FIX_MAN.CPP block 3c: the day's pass and the rescheduling of clashes (tools/fix_man_audit.py). The pass that runs at each
// day change (friendly checks, the clash news, unmanned human friendlies, the fixture legs), the re-adding of a club's
// fixtures around a date, and the two routines that move a fixture away from a clash.
// Native-first; frames only where a call needs the original stack (every routine here makes calls and keeps buffers the
// callees fill), and the prologue image of 0x1048d8b0 that the import bridge 0x10bf7bbc reads (fix_man.hpp).
#include "fix_man.hpp"
#include "fix_man_adapter.hpp"
#include "fix_man_detail.hpp"

namespace cm::aot::fix_man {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;

// The routines of the other FIX_MAN blocks are called directly (their typed functions in fix_man.hpp), with the argument
// registers the original sets before its `bl` still set: the C++ reads the same values, and r3 takes the result as the
// original's code after the call expects.

// What the unit calls in other modules (reached with c.call).
namespace other {
constexpr std::uint32_t weekday = 0x10715b20;       // DATE.CPP (date): the weekday, 0..6, a signed halfword
constexpr std::uint32_t date_init = 0x10715880;     // DATE.CPP (date)
constexpr std::uint32_t date_make = 0x107156b0;     // DATE.CPP (date, day, year): the date, returned
constexpr std::uint32_t date_earlier = 0x10717b20;  // DATE.CPP (date out, date, days): the date `days` earlier
constexpr std::uint32_t date_later = 0x10717890;    // DATE.CPP (date out, date, days): the date `days` later
constexpr std::uint32_t date_add_days = 0x10715a30; // DATE.CPP (date, days, date out)
constexpr std::uint32_t friendly_check = 0x104aafa0; // (the owner of toc::stats_owner, a date)
constexpr std::uint32_t news_field = 0x102cb570;    // NEWS.CPP (news item, field)
constexpr std::uint32_t news_notify = 0x102cc140;   // NEWS.CPP (the news manager, news item, club record)
constexpr std::uint32_t human_managed = 0x1014c2e0; // HUMAN_MANAGER.CPP (club, 1, 1, 0, 0): a byte, nonzero when a human manages it
constexpr std::uint32_t cup_leg = 0x104864d0;       // CUP.CPP (stage, day, word, word): replays a fixture leg
constexpr std::uint32_t is_friendly = 0x10494d20;   // FRIENDLY.CPP (toc::fixture_rules's object, competition): a byte, nonzero for a friendly
constexpr std::uint32_t is_human_club = 0x100c7d00; // (club): a byte
}

constexpr std::uint32_t wrap_half(std::uint32_t half) { return std::uint32_t(std::int32_t(std::int16_t(half))); }

// The 5 bytes of a DATE.CPP date (day, year, one byte) from one buffer to another.
void copy_date(Cpu& c, std::uint32_t from, std::uint32_t to) {
    c.put16(to, c.u16(from));
    c.put16(to + 2, c.u16(from + 2));
    c.put8(to + 4, c.u8(from + 4));
}
// A fixture's 0x50 bytes, all of them (the stale ones among them are copied as the original copies them).
void copy_fixture(Cpu& c, std::uint32_t from, std::uint32_t to) {
    for (std::uint32_t at = 0; at < fixture::size; at += 4) c.put32(to + at, c.u32(from + at));
}
}

void daily_pass(Cpu& c, std::uint32_t object) {
    Frame frame(c, 0x10489280, 0xa0, {.first_gpr = 19});
    const auto today = c.toc(toc::today);
    // The registers the original holds from its prologue on (the cells' addresses, the object): the callees' prologues save
    // them, and a stale stack buffer copied to memory later can show them (see settle_after_add).
    c.set({{31, today}, {21, object}, {23, c.toc(toc::legs_list)}, {24, c.toc(toc::friendly_competition)},
           {25, c.toc(toc::news)}, {26, c.toc(toc::clubs)}, {27, c.toc(toc::stats_owner)}, {28, c.toc(toc::competitions)},
           {29, c.toc(toc::list_kinds)}});
    c.set(3, today);
    c.call(other::weekday, 0x104892bc);
    c.set(30, c.r(3));
    const auto weekday = std::int16_t(c.r(3));
    // Weekdays 2 and 3: the friendly check for the date three days ahead (and, on 3, one day ahead).
    if (weekday == 2 || weekday == 3) {
        const auto owner = [&] { return c.u32(c.toc(toc::stats_owner)); };
        c.set({{3, frame.at(0x50)}, {4, today}, {5, 3}});
        c.call(other::date_later, 0x104892e4);
        copy_date(c, frame.at(0x50), frame.at(0x60));
        c.set({{3, owner()}, {4, frame.at(0x60)}});
        c.call(other::friendly_check, 0x10489308);
        if (weekday == 3) {
            c.set({{3, frame.at(0x48)}, {4, today}, {5, 1}});
            c.call(other::date_later, 0x10489324);
            copy_date(c, frame.at(0x48), frame.at(0x58));
            c.set({{3, owner()}, {4, frame.at(0x58)}});
            c.call(other::friendly_check, 0x10489348);
        }
    }
    // The clash news the object has queued: told to each club it concerns, then the queue is freed.
    if (c.u32(object + season::pending) != 0) {
        const auto queue = c.u32(object + season::pending);
        c.put32(queue + list::cursor, c.u32(queue + list::head));
        for (;;) {
            c.set(3, c.u32(object + season::pending));
            c.call(list::next, 0x104893e4);
            const auto item = c.r(3);
            c.set(22, item);
            if (item == 0) break;
            const auto club_of = [&](std::uint32_t field, std::uint32_t after) {
                c.set({{3, item}, {4, field}});
                c.call(other::news_field, after);
                return c.u32(c.toc(toc::clubs)) + c.r(3) * club_record_size;
            };
            const auto first = club_of(news_item::first_club, 0x10489370);
            c.set(19, first);
            const auto second = club_of(news_item::second_club, 0x10489388);
            c.set(20, second);
            c.set({{3, item}, {4, news_item::tell_first}});
            c.call(other::news_field, 0x104893a0);
            if (c.r(3) != 0) {
                c.set({{3, c.u32(c.toc(toc::news))}, {4, item}, {5, first}});
                c.call(other::news_notify, 0x104893b8);
            }
            c.set({{3, item}, {4, news_item::tell_second}});
            c.call(other::news_field, 0x104893c4);
            if (c.r(3) != 0) {
                c.set({{3, c.u32(c.toc(toc::news))}, {4, item}, {5, second}});
                c.call(other::news_notify, 0x104893dc);
            }
        }
        c.set({{3, c.u32(object + season::pending)}, {4, 1}});
        c.call(list::destroy, 0x104893f8);
        c.put32(object + season::pending, 0);
    }
    // A weekend day that opens a new week (yesterday is in today's year): the friendlies no human club plays,
    // taken from the end of each day's lists while they are friendlies of the friendly competition.
    if (weekday == 5 || weekday == 6) {
        c.set({{3, frame.at(0x40)}, {4, today}, {5, 1}});
        c.call(other::date_earlier, 0x10489424);
        if (c.u16(frame.at(0x42)) == c.u16(today + 2)) {
            c.set({{3, frame.at(0x38)}, {4, today}, {5, 1}});
            c.call(other::date_earlier, 0x10489444);
            const auto day = std::uint32_t(c.u16(frame.at(0x38))) * season::day_size;
            c.set(30, day);
            for (std::uint8_t slot = 0; slot < season::slots; ++slot) {
                std::uint32_t kind = 0, offset = 0;
                c.set({{27, slot}, {31, day + slot * 4}});
                for (; std::int8_t(kind) < std::int8_t(list_kinds(c)); ++kind, offset += 4) {
                    c.set({{22, kind}, {25, offset}});
                    const auto fixtures = c.u32(c.u32(object + day + slot * 4) + offset);
                    c.set(26, fixtures);
                    c.put32(fixtures + list::cursor, c.u32(fixtures + list::tail));
                    for (auto node = c.u32(fixtures + list::cursor); node != 0; node = c.u32(fixtures + list::cursor)) {
                        c.set(20, node);
                        const auto match = c.u32(node);
                        c.set(19, match);
                        if (c.i32(match + fixture::competition_id) != c.i32(c.toc(toc::friendly_competition))) break;
                        if (c.u8(match + clash::field::level) != 1) break;
                        const auto managed = [&](std::uint32_t club, std::uint32_t after) {
                            c.set({{3, club}, {4, 1}, {5, 1}, {6, 0}, {7, 0}});
                            c.call(other::human_managed, after);
                            return std::int8_t(c.r(3)) != 0;
                        };
                        if (!managed(c.u32(match + fixture::home), 0x104894bc) && !managed(c.u32(match + fixture::away), 0x104894dc)) {
                            c.set(3, fixtures);
                            c.call(list::previous, 0x104894ec);
                            c.set({{3, fixtures}, {4, node}});
                            c.call(list::unlink, 0x104894f8);
                        } else {
                            c.set(3, fixtures);
                            c.call(list::previous, 0x10489504);
                        }
                    }
                }
                c.set({{22, kind}, {25, offset}});
            }
            c.set(27, season::slots);
        }
    }
    // The legs of fixtures the cups have to see again, replayed and cleared.
    const auto legs = c.toc(toc::legs_list);
    if (c.i16(legs + list::count) != 0) {
        c.put32(legs + list::cursor, c.u32(legs + list::head));
        for (;;) {
            c.set(3, legs);
            c.call(list::next, 0x104895d0);
            const auto leg_record = c.r(3);
            if (leg_record == 0) break;
            const auto id = c.i32(leg_record + leg::competition);
            if (id < 0) continue;
            const auto competitions = c.u32(c.toc(toc::competitions));
            if (competitions == 0) continue;
            auto stage = c.u32(competitions + std::uint32_t(id) * 4);
            if (stage == 0) continue;
            const auto index = c.i8(leg_record + leg::stage);
            if (index > c.i32(stage + competition_object::last_stage)) continue;
            if (index != -1) stage = c.u32(c.u32(stage + competition_object::stages) + std::uint32_t(index) * 4);
            if (c.u8(stage + competition_object::kind) != 1) continue;
            c.set({{3, stage}, {4, wrap_half(c.u16(leg_record + leg::day))}, {5, c.u32(leg_record + leg::word_8)},
                   {6, c.u32(leg_record + leg::word_c)}});
            c.call(other::cup_leg, 0x104895c8);
        }
        c.set(3, legs);
        c.call(list::clear, 0x104895e0);
    }
}

void readd_club_fixtures(Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t date) {
    Frame frame(c, 0x1048a020, 0x80, {.first_gpr = 27});
    // The registers the original holds (object, club, date; the first date's day and year after its call): the callees'
    // prologues save them (see settle_after_add).
    c.set({{27, object}, {28, club}, {29, date}});
    const auto found = frame.at(0x58);
    c.set(3, found);
    c.call(list::construct, 0x1048a044);
    c.set({{3, frame.at(0x48)}, {4, date}, {5, 1}});
    c.call(other::date_earlier, 0x1048a054);
    c.set({{31, wrap_half(c.u16(frame.at(0x48)))}, {30, c.u16(frame.at(0x4a))}});
    c.set({{3, frame.at(0x40)}, {4, date}, {5, 1}});
    c.call(other::date_later, 0x1048a06c);
    // The club's fixtures from the day before the date to the day after it (the callee reads the stack words -2 and 1).
    c.put32(frame.at(0x38), 0xfffffffe);
    c.put32(frame.at(0x3c), 1);
    c.set({{3, object}, {4, c.u16(frame.at(0x48))}, {5, c.u16(frame.at(0x4a))}, {6, c.u16(frame.at(0x40))},
           {7, c.u16(frame.at(0x42))}, {8, c.u32(club)}, {9, found}, {10, 0xffffffff}});
    c.link(0x1048a0a4);
    c.set(3, copy_range_fixtures(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f)));
    c.put32(found + list::cursor, c.u32(found + list::head));
    for (;;) {
        c.set(3, found);
        c.call(list::next, 0x1048a110);
        const auto match = c.r(3);
        c.set(30, match);
        if (match == 0) break;
        const auto when = frame.at(0x50);
        c.set({{3, when}, {4, wrap_half(c.u16(match + fixture::day))}, {5, c.u16(match + fixture::year)}});
        c.call(other::date_make, 0x1048a0c4);
        c.set({{3, object}, {4, match}});  // the callee's kind query reads r4 as its argument too
        c.link(0x1048a0d0);
        if (!remove_fixture(c, object, match)) continue;
        c.set({{3, object}, {4, match}});
        c.link(0x1048a0e4);
        replan_fixture(c, c.r(3), c.r(4));
        c.set({{3, object}, {4, match}, {5, 1}});
        c.link(0x1048a0f4);
        c.set(3, schedule_fixture(c, c.r(3), c.r(4), (c.r(5) & 0xff) != 0) ? 1u : 0u);
        c.set({{3, object}, {4, match}, {5, 0}, {6, when}});
        c.link(0x1048a108);
        note_clash(c, c.r(3), c.r(4), c.r(5), c.r(6));
    }
    c.set({{3, found}, {4, 0xffffffff}});
    c.call(list::destroy, 0x1048a124);
}

bool resolve_clash(Cpu& c, std::uint32_t object, std::uint32_t mover, std::uint32_t clashes) {
    Frame frame(c, 0x1048ce90, 0x140, {.first_gpr = 26});
    // r30 stays what the caller left unless the weekday has a case (a weekday outside 0..6 leaves it): it is the day
    // offset the date step reads.
    const auto caller_r30 = c.r(30);
    const auto search_result = frame.at(0x38);
    // The registers the original holds from its prologue on: the callees' prologues save them (see settle_after_add).
    c.set({{26, buffer(c)}, {27, pool(c)}, {28, object}, {29, mover}, {31, clashes}});
    c.set(3, frame.at(0x54));
    c.call(other::date_init, 0x1048cebc);
    c.set(3, frame.at(0x4c));
    c.call(other::date_init, 0x1048cec4);
    c.put32(search_result, 0);
    c.put32(clashes + list::cursor, c.u32(clashes + list::head));
    c.set(3, clashes);
    c.call(list::next, 0x1048cedc);
    const auto other_match = c.r(3);
    c.set(31, other_match);
    if (mover == 0 || other_match == 0) {
        assertion(c, frame, 0x1048cf04, 0x5c, 0x44, 0xde5,
                  {{26, buffer(c)}, {27, pool(c)}, {28, object}, {29, mover}, {31, other_match}});
        return true;
    }
    // Both fixtures are worked on as copies in the frame (the original's locals), the other one's date decides the step.
    const auto moved = frame.at(0xcc), partner = frame.at(0x7c);
    copy_fixture(c, mover, moved);
    copy_fixture(c, other_match, partner);
    const auto when = frame.at(0x3c);
    c.set({{3, when}, {4, wrap_half(c.u16(other_match + fixture::day))}, {5, c.u16(other_match + fixture::year)}});
    c.call(other::date_make, 0x1048d1f0);
    copy_date(c, when, frame.at(0x54));
    c.set(3, frame.at(0x54));
    c.call(other::weekday, 0x1048d210);
    // Days to the next free date by weekday (the jump table at toc::cases_ce90: Monday..Sunday, as the case labels set r30).
    constexpr std::uint32_t step_of[7] = {6, 2, 1, 2, 5, 6, 5};
    const auto weekday = std::uint32_t(std::int32_t(std::int16_t(c.r(3))));
    c.set({{3, frame.at(0x54)}, {4, weekday <= 6 ? step_of[weekday] : caller_r30}, {5, frame.at(0x4c)}});
    c.set(30, c.r(4));
    c.call(other::date_add_days, 0x1048d274);
    // The weaker side's fixture moves: the competition's level (+0x15 for a club 0x100c7d00 accepts), then the clubs'
    // second rating on a tie, and only a partner that has no score yet (byte 0xff) is moved the other way.
    const auto moved_home = c.u32(moved + fixture::home), partner_home = c.u32(partner + fixture::home);
    auto moved_level = c.i16(c.u32(moved + fixture::record) + competition_object::level);
    auto partner_level = c.i16(c.u32(partner + fixture::record) + competition_object::level);
    const auto hold_levels = [&] { c.set({{26, std::uint32_t(std::int32_t(moved_level))}, {27, std::uint32_t(std::int32_t(partner_level))}}); };
    hold_levels();
    c.set(3, moved_home);
    c.call(other::is_human_club, 0x1048d28c);
    if (std::int8_t(c.r(3)) != 0) moved_level = std::int16_t(moved_level + 0x15);
    hold_levels();
    c.set(3, partner_home);
    c.call(other::is_human_club, 0x1048d2a4);
    if (std::int8_t(c.r(3)) != 0) partner_level = std::int16_t(partner_level + 0x15);
    hold_levels();
    const bool partner_moves =
        (moved_level > partner_level || (moved_level == partner_level && c.i16(moved_home + clash::club::rating) >
                                                                              c.i16(partner_home + clash::club::rating))) &&
        std::int8_t(c.u8(partner + clash::field::score)) == -1;
    // The fixture that moves (a copy: it takes the new date), the one that stays, and the return addresses of its case.
    struct Case {
        std::uint32_t copy, stays, after_search, after_destroy, after_after_add, after_register, after_note;
    };
    const auto date_day = c.u16(frame.at(0x4c)), date_year = c.u16(frame.at(0x4e));
    Case moving;
    if (partner_moves) {
        c.set({{3, object}, {4, other_match}});
        c.link(0x1048d2fc);
        remove_fixture(c, object, other_match);
        c.set({{3, object}, {4, mover}, {5, 0}});
        c.link(0x1048d30c);
        c.set(3, schedule_fixture(c, c.r(3), c.r(4), (c.r(5) & 0xff) != 0) ? 1u : 0u);
        moving = {partner, mover, 0x1048d330, 0x1048d340, 0x1048d358, 0x1048d374, 0x1048d388};
    } else {
        moving = {moved, other_match, 0x1048d3b0, 0x1048d3c0, 0x1048d3d8, 0x1048d3f4, 0x1048d408};
    }
    c.put16(moving.copy + fixture::day, date_day);
    c.put16(moving.copy + fixture::year, date_year);
    c.set({{3, object}, {4, moving.copy}, {5, search_result}, {6, 0}});
    c.link(moving.after_search);
    c.set(3, fixture_clashes(c, c.r(3), c.r(4), c.r(5), c.r(6)));
    const auto clashing = c.r(3);
    if (clashing != 0) {
        c.set({{3, clashing}, {4, 1}});
        c.call(list::destroy, moving.after_destroy);
        if (c.u8(moving.copy + clash::field::level) == 1) return false;
        c.set({{3, object}, {4, moving.copy}});
        c.link(moving.after_after_add);
        replan_fixture(c, c.r(3), c.r(4));
    }
    c.set({{3, object}, {4, moving.copy}, {5, 0}});
    c.link(moving.after_register);
    c.set(3, schedule_fixture(c, c.r(3), c.r(4), (c.r(5) & 0xff) != 0) ? 1u : 0u);
    c.set({{3, object}, {4, moving.copy}, {5, moving.stays}, {6, 0}});
    c.link(moving.after_note);
    note_clash(c, c.r(3), c.r(4), c.r(5), c.r(6));
    return true;
}

void settle_after_add(Cpu& c, std::uint32_t object, std::uint32_t added) {
    // Its prologue image (r13-r31, LR) is read by the import bridge 0x10bf7bbc.
    Frame frame(c, 0x1048d8b0, 0x200, {.first_gpr = 13});
    const auto found = frame.at(0x7c), search_result = frame.at(0x40), step_date = frame.at(0x74);
    const auto first_copy = frame.at(0xdc), second_copy = frame.at(0x8c);
    // The original holds the object and the added fixture in r30 and r31 throughout, and the fields of the fixture it found in
    // r13-r29, as the two searches load them: the callees' prologues save those registers, and a stale stack buffer that
    // 0x10488ff0 copies into a news item shows them (the ref-week call 28 does: the news item's tail words are saved r20 and
    // r22). So the registers are set where the original sets them.
    c.set({{30, object}, {31, added}});
    c.set(3, step_date);
    c.call(other::date_init, 0x1048d8cc);
    c.set(3, found);
    c.call(list::construct, 0x1048d8d8);
    c.set({{3, c.u32(c.toc(toc::fixture_rules))}, {4, c.u32(added + fixture::record)}});
    c.call(other::is_friendly, 0x1048d8e8);
    if (std::int8_t(c.r(3)) != 0) {
        c.set({{3, found}, {4, 0xffffffff}});
        c.call(list::destroy, 0x1048d8fc);
        return;
    }
    // What differs between the two searches of a club: the days before the date (the first) or after it (the second), the
    // frame buffers the date steps write, and the original's return addresses.
    struct Search {
        bool before;  // the search of the days before the added fixture's date (the other: the days after)
        std::uint32_t make_date, step_out, inner_out, make, step, clear, find, next, friendly, inner, search, compare, next_clash,
            destroy, remove, register_fixture, note;
    };
    constexpr Search before{true, 0x64, 0x6c, 0x5c, 0x1048d950, 0x1048d960, 0x1048d980, 0x1048d9b8, 0x1048d9d0, 0x1048dcc0,
                           0x1048dce8, 0x1048dd28, 0x1048dd4c, 0x1048dd64, 0x1048dd78, 0x1048dd8c, 0x1048dd9c, 0x1048ddb0};
    constexpr Search after{false, 0x4c, 0x54, 0x44, 0x1048ddc4, 0x1048ddd4, 0x1048ddf4, 0x1048de2c, 0x1048de44, 0x1048e12c,
                             0x1048e144, 0x1048e184, 0x1048e1a8, 0x1048e1c0, 0x1048e1d4, 0x1048e1e8, 0x1048e1f8, 0x1048e20c};
    // One search for the club's fixtures two days before (or after) the added fixture's date; the first one found moves a
    // day further out unless the clash search at its new date lists a fixture other than itself. The search of the days
    // before also requires the found fixture to have no score.
    const auto search_club = [&](const Search& s, std::uint32_t club) {
        c.set({{3, frame.at(s.make_date)}, {4, wrap_half(c.u16(added + fixture::day))}, {5, c.u16(added + fixture::year)}});
        c.call(other::date_make, s.make);
        c.set({{3, frame.at(s.step_out)}, {4, c.r(3)}, {5, 2}});
        c.call(s.before ? other::date_earlier : other::date_later, s.step);
        copy_date(c, frame.at(s.step_out), step_date);
        c.set(3, found);
        c.call(list::clear, s.clear);
        // The callee reads the stack words -2 and 1.
        c.put32(frame.at(0x38), 0xfffffffe);
        c.put32(frame.at(0x3c), 1);
        const auto day = c.u16(step_date), year = c.u16(step_date + 2);
        c.set({{3, object}, {4, day}, {5, year}, {6, day}, {7, year}, {8, c.u32(club)}, {9, found}, {10, 0xffffffff}});
        c.link(s.find);
        c.set(3, copy_range_fixtures(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f)));
        if ((c.r(3) & 0xffff) == 0) return;
        c.put32(found + list::cursor, c.u32(found + list::head));
        c.set(3, found);
        c.call(list::next, s.next);
        const auto item = c.r(3);
        copy_fixture(c, item, first_copy);
        copy_fixture(c, first_copy, second_copy);
        const auto word = [&](std::uint32_t at) { return c.u32(first_copy + at); };
        const auto half = [&](std::uint32_t at) { return std::uint32_t(c.u16(first_copy + at)); };
        const auto signed_half = [&](std::uint32_t at) { return wrap_half(c.u16(first_copy + at)); };
        if (s.before) {
            c.set({{28, word(0x00)}, {27, word(0x04)}, {26, word(0x08)}, {25, word(0x0c)}, {24, word(0x10)}, {23, word(0x18)},
                   {22, word(0x1c)}, {21, word(0x20)}, {20, half(0x24)}, {19, half(0x26)}, {18, half(0x28)}, {17, half(0x2a)},
                   {16, half(0x2c)}, {15, signed_half(0x2e)}, {29, c.u8(first_copy + 0x3e)}, {13, c.u8(first_copy + 0x3f)}});
        } else {
            c.set({{15, word(0x00)}, {16, word(0x04)}, {17, word(0x08)}, {18, word(0x0c)}, {19, word(0x10)}, {20, word(0x18)},
                   {21, word(0x1c)}, {22, word(0x20)}, {23, half(0x24)}, {24, half(0x26)}, {25, half(0x28)}, {26, half(0x2a)},
                   {27, half(0x2c)}, {28, signed_half(0x2e)}, {29, signed_half(0x30)}, {14, c.u8(first_copy + 0x3f)},
                   {13, c.u8(first_copy + 0x40)}});
        }
        c.set({{3, c.u32(c.toc(toc::fixture_rules))}, {4, c.u32(item + fixture::record)}});
        c.call(other::is_friendly, s.friendly);
        if (std::int8_t(c.r(3)) != 0) return;
        if (s.before && std::int8_t(c.u8(second_copy + clash::field::score)) != -1) return;
        c.set({{3, frame.at(s.inner_out)}, {4, step_date}, {5, 1}});
        c.call(s.before ? other::date_earlier : other::date_later, s.inner);
        copy_date(c, frame.at(s.inner_out), step_date);
        c.put16(second_copy + fixture::year, c.u16(step_date + 2));
        c.put16(second_copy + fixture::day, c.u16(step_date));
        c.set(s.before ? 15 : 13, 0);
        c.set({{3, object}, {4, second_copy}, {5, search_result}, {6, 0}});
        c.link(s.search);
        c.set(3, fixture_clashes(c, c.r(3), c.r(4), c.r(5), c.r(6)));
        const auto clashing = c.r(3);
        c.set(s.before ? 13 : 14, clashing);
        bool present = false;
        if (clashing != 0) {
            c.put32(clashing + list::cursor, c.u32(clashing + list::head));
            for (;;) {
                c.set(3, clashing);
                c.call(list::next, s.next_clash);
                const auto other_item = c.r(3);
                if (other_item == 0) break;
                c.set({{3, first_copy}, {4, other_item}, {5, fixture::size}});
                c.call(routine::compare, s.compare);
                if (c.r(3) != 0) { c.set(s.before ? 15 : 13, 1); present = true; break; }
            }
            c.set({{3, clashing}, {4, 1}});
            c.call(list::destroy, s.destroy);
        }
        if (present) return;
        c.set({{3, object}, {4, first_copy}});
        c.link(s.remove);
        remove_fixture(c, object, first_copy);
        c.set({{3, object}, {4, second_copy}, {5, 0}});
        c.link(s.register_fixture);
        c.set(3, schedule_fixture(c, c.r(3), c.r(4), (c.r(5) & 0xff) != 0) ? 1u : 0u);
        c.set({{3, object}, {4, second_copy}, {5, added}, {6, 0}});
        c.link(s.note);
        note_clash(c, c.r(3), c.r(4), c.r(5), c.r(6));
    };
    for (std::uint32_t side = 0; std::int8_t(side) < 2; ++side) {
        const auto club = c.u32(added + (side == 0 ? fixture::home : fixture::away));
        c.set(14, club);
        const auto nation = c.u32(club + clash::club::nation);
        if (nation == 0 || std::int8_t(c.u8(nation + national_team::nation_active)) == 0) continue;
        search_club(before, club);
        search_club(after, club);
    }
    c.set({{3, found}, {4, 0xffffffff}});
    c.call(list::destroy, 0x1048e234);
}
}
