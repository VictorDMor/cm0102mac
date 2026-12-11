// MANAGER_MANAGER.CPP leaves block (manager_manager_leaves.hpp), native-first: values live in native locals;
// the guest ABI appears only at the calls to code outside the block. Each routine opens the original's frame
// (size and saved registers) where it calls something, so the callees see the same stack pointer and the
// buffers they fill (a message record, a person list, three result bytes) lie where the original has them.
#include "manager_manager_leaves.hpp"
#include "guest_values.hpp"
#include "manager_manager_detail.hpp"
#include "manager_manager_people_text.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using guest::Frame;
namespace {
namespace toc_slot {
constexpr std::int32_t clubs = -0x7be8, leagues = -0x7b5c, today = -0x7b80, event = -0x7a9c, news_desk = -0x7bf0,
                       people_count = -0x7be4, deals = -0x7b7c, employer = -0x7ab8, shortlist = -0x7b40,
                       home_league = -0x7a0c, text_pool = -0x5368;
}
namespace callee {
constexpr std::uint32_t club_flag = 0x100c7d00, manager_flag = 0x100d3c40, signed_flag = 0x100d9440,
                        deal = 0x10082f90, results = 0x10459b50, league_bytes = 0x10462870, glue = 0x10781320,
                        days = 0x10718130, employer_record = 0x10103510, staff_level = 0x100d2f50,
                        news_for_person = 0x103fc710, file_news = 0x102cc140, file_news_more = 0x102cc030,
                        desk_big = 0x102cc8e0, desk_club = 0x102cc400, desk_league = 0x102cc280, copy_text = 0x10727890;
}
constexpr std::uint32_t row_size = 0x4c, club_size = 0x248;
namespace row {  // the club's row in the object's table (0x4c bytes)
constexpr std::uint32_t flags = 2, rating = 6, count_a = 8, count_b = 0xa, count_c = 0xc, seven = 0x10,
                        units = 0x12, spare_a = 0x14, spare_b = 0x16, stamp = 0x18, budget = 0x30, limit = 0x38;
}
namespace club {  // the club record (0x248 bytes)
constexpr std::uint32_t id = 0, region = 0x2c, league = 0x30, owner = 0x80, manager = 0x90, people = 0x98,
                        reputation = 0x1ec;
}
namespace person {  // a person record (0x70 bytes)
constexpr std::uint32_t id = 0, staff = 0x1c, club = 0x24, name_a = 0x28, name_b = 0x2c, name_c = 0x30, status = 0x62;
constexpr std::uint32_t since_day = 0x4c, since_year = 0x4e, since_word_a = 0x4c, since_word_b = 0x50;
}

// The row of a club in the object's table.
std::uint32_t row_of(const Cpu& c, std::uint32_t object, std::uint32_t club_id) { return c.u32(object) + club_id * row_size; }

// The event date (TOC -0x7a9c) against today's (TOC -0x7b80), the way the original tests it: the halfword at +2
// unsigned first, then, when they are equal, the one at +0 by the xor/shift sequence (a signed "greater").
bool event_after_today(const Cpu& c) {
    const auto other = c.toc(toc_slot::event), today = c.toc(toc_slot::today);
    const auto other_part = c.u16(other + 2), today_part = c.u16(today + 2);
    if (other_part > today_part) return true;
    if (other_part < today_part) return false;
    return std::int32_t(c.i16(other)) > std::int32_t(c.i16(today));
}

// The module's draw table, inlined at every site: one step, then the halfword it points at plus the base.
// `back` is the address after the `bl` of the redraw at that site.
class Draw {
public:
    explicit Draw(Cpu& c) : c(c), t(draw_table::cells(c)) {}
    std::int32_t next(std::uint32_t back) {
        const auto cursor = c.u32(t.cursor_cell) + 2;
        c.put32(t.cursor_cell, cursor);
        if (cursor > c.u32(t.last_cell)) {
            c.put32(t.cursor_cell, t.first);
            c.call(draw_table::redraw, back);
            c.put32(t.base_cell, c.r(3) & 0xffff);
        }
        return std::int32_t(c.u16(c.u32(t.cursor_cell)) + c.u32(t.base_cell));
    }
    // A draw modulo the halfword n (n != 0): the table's number modulo n, with n's sign. |n| is under 0x10000
    // here, so the original's floating-point split (it calls 0x10195e10) cannot run.
    std::int32_t below(std::int16_t n, std::uint32_t back) {
        const auto rest = remainder(next(back), n);
        return n > 0 ? rest : std::int32_t(0u - std::uint32_t(rest));
    }
    // The draw modulo a constant (the compiler's multiply-high sequences truncate toward zero).
    std::int32_t modulo(std::int32_t n, std::uint32_t back) { return next(back) % n; }

private:
    Cpu& c;
    draw_table::Table t;
};

// A news record's field (0x102cb4b0) taken from the person's name record at `at` + 0x20.
std::uint32_t name_id(const Cpu& c, std::uint32_t record, std::uint32_t at) { return c.u32(c.u32(record + at) + 0x20); }
}  // namespace

// ---- 0x101a9e00 ----
std::uint32_t departure_reason(Cpu& c, std::uint32_t object, std::uint32_t club_index) {
    Frame frame(c, 0x101a9e00, 0xa0, {.first_gpr = 15});
    const auto clubs = c.toc(toc_slot::clubs), deals = c.toc(toc_slot::deals), leagues = c.toc(toc_slot::leagues),
               today = c.toc(toc_slot::today);
    const auto league_table = [&](std::uint32_t club_at) {  // table[club's league index]
        return c.u32(c.u32(leagues) + c.u32(c.u32(club_at + club::league)) * 4);
    };
    Draw draw(c);
    const auto club_at = c.u32(clubs) + club_index * club_size;
    const auto done = [&](std::uint32_t code) { return guest::result(c, code); };
    c.set(3, club_at);
    c.call(callee::club_flag, 0x101a9e50);
    if (std::int8_t(c.r(3)) != 0) return done(0);
    c.set({{3, club_at}, {4, today}});
    c.call(callee::signed_flag, 0x101a9e6c);
    const bool signed_up = std::int8_t(c.r(3)) != 0;
    const auto kind_at = frame.at(0x3c), count_at = frame.at(0x3b);
    guest::enter(c, 0x101a9e84, {object, club_at, kind_at, count_at});
    club_upcoming_entry(c, object, club_at, kind_at, count_at);
    // The persons on the club's list of 50 with a deal of the flagged kind.
    std::int8_t flagged = 0;
    for (std::uint32_t slot = 0; slot < 50; ++slot) {
        const auto person_at = c.u32(club_at + club::people + slot * 4);
        if (!person_at || !c.u32(person_at + 0x14)) continue;
        c.set({{3, c.u32(deals)}, {4, person_at}, {5, club_at}});
        c.call(callee::deal, 0x101a9eb8);
        const auto deal = c.r(3);
        if (deal && (c.u32(deal + 0x50) & 0x10000000u)) ++flagged;
    }
    if (flagged > 2) return done(9);

    if (signed_up) {
        const auto league_at = c.u32(club_at + club::league), region = c.u32(club_at + club::region);
        if (league_at && region && c.i8(region + 0x120) != 0 && league_table(club_at)) {
            c.set({{3, c.u32(league_table(club_at) + 8)}, {4, club_at}});
            c.call(callee::results, 0x101a9f44);
            const auto results = c.r(3);
            c.set({{3, c.u32(league_table(club_at) + 8)}, {4, club_at}, {5, frame.at(0x3a)}, {6, frame.at(0x39)},
                   {7, frame.at(0x38)}});
            c.call(callee::league_bytes, 0x101a9f74);
            if (c.u8(results + 4) > 0x19 && c.i32(results + 0x58) > 1) {
                const auto league_object = league_table(club_at);
                c.set({{3, league_object}, {4, c.u32(leagues)}, {12, c.u32(c.u32(league_object) + 0xa4)}});
                c.call(callee::glue, 0x101a9fac);
                c.set(2, c.u32(frame.at(0x14)));
                if (std::int8_t(c.r(3)) != 0) {
                    const auto record = league_table(club_at);
                    const std::int32_t limit = std::int32_t(c.i16(record + 0x3e)) - std::int32_t(c.i8(record + 0xc3));
                    if (std::int32_t(c.u8(results + 0x76)) >= limit && std::int32_t(c.u8(frame.at(0x3a))) < limit)
                        return done(0xb);
                }
            }
        }
    }

    const auto row_at = [&] { return row_of(c, object, club_index); };
    if (signed_up && c.f64(row_at() + row::budget) < c.f64(row_at() + row::limit) &&
        c.i16(row_at() + row::units) < -0x12c)
        return done(0xa);
    if (c.i16(row_at() + row::units) < -0x2ee && c.u8(frame.at(0x3c)) != 1 && draw.modulo(3, 0x101aa078) == 0)
        return done(2);
    if (signed_up && (c.u8(row_at() + row::flags) & 0x10)) return done(7);
    if (c.i16(row_at() + row::seven) < -0x15e) return done(3);
    if (c.i16(row_at() + row::spare_a) < -0x2ee) return done(5);

    const std::int16_t second = c.i16(row_at() + row::count_b), first = c.i16(row_at() + row::rating);
    if (second < first) {
        // The two draws for the row's two counters (a halfword's absolute value is under 0x10000: always the
        // modulo path). Zero counters draw nothing.
        const std::int32_t by_second = second == 0 ? 0 : draw.below(second, 0x101aa154);
        const std::int16_t first_again = c.i16(row_at() + row::rating);
        const std::int32_t by_first = first_again == 0 ? 0 : draw.below(first_again, 0x101aa2b8);
        if (by_second < by_first) return done(8);
    }
    if (c.i16(row_at() + row::spare_b) < -0x2ee && draw.modulo(3, 0x101aa424) != 0) return done(4);

    if (const auto manager = c.u32(c.u32(clubs) + club_index * club_size + club::manager); manager) {
        const auto draw_value = draw.next(0x101aa498);
        const auto rest = draw_value % 2000;
        c.set({{3, today}, {4, c.u32(manager + person::since_word_a)}, {5, c.u32(manager + person::since_word_b)}});
        c.call(callee::days, 0x101aa4e0);
        if (std::int32_t(c.r(3)) > rest + 0x3e8) return done(6);
    }
    return done(0);
}

// ---- 0x101b2a30 ----
void post_outcome_news(Cpu& c, std::uint32_t object, std::uint32_t club_at, std::uint32_t flag) {
    if (!club_at) return;
    const auto manager = c.u32(club_at + club::manager);
    if (!manager || event_after_today(c)) return;
    Frame frame(c, 0x101b2a30, 0x160, {.first_gpr = 21});
    const auto buffer = frame.at(0x40);
    start_message(c, buffer, 0x1777, 0x101b2ae8);
    set_field(c, buffer, 0, c.u32(manager + person::id), 0x101b2af8);
    set_field(c, buffer, 1, name_id(c, manager, person::name_a), 0x101b2b0c);
    set_field(c, buffer, 2, name_id(c, manager, person::name_b), 0x101b2b20);
    set_field(c, buffer, 3, name_id(c, manager, person::name_c), 0x101b2b34);
    set_field(c, buffer, 4, c.u32(club_at + club::id), 0x101b2b44);
    if (const auto owner = c.u32(club_at + club::owner); owner) {
        set_field(c, buffer, 5, name_id(c, owner, person::name_a), 0x101b2b64);
        set_field(c, buffer, 6, name_id(c, owner, person::name_b), 0x101b2b7c);
        set_field(c, buffer, 7, name_id(c, owner, person::name_c), 0x101b2b94);
        set_field(c, buffer, 0xa, c.u32(owner + person::id), 0x101b2ba8);
    } else {
        set_field(c, buffer, 5, 0xffffffffu, 0x101b2bbc);
        set_field(c, buffer, 6, 0xffffffffu, 0x101b2bcc);
        set_field(c, buffer, 7, 0xffffffffu, 0x101b2bdc);
        set_field(c, buffer, 0xa, 0xffffffffu, 0x101b2bec);
    }
    // Which of the row's three counters lies 500 under its +6, each with its draw (a multiple of 3, then a
    // fifth of the third's second draw) in the order the original tests them.
    Draw draw(c);
    const auto row_at = [&] { return row_of(c, object, c.u32(club_at + club::id)); };
    const auto far_under = [&](std::uint32_t counter) {
        const std::int32_t rating = c.i16(row_at() + row::rating);  // read first, as the original does
        return std::int32_t(c.i16(row_at() + counter)) < rating - 0x1f4;
    };
    std::int8_t code = 0;
    if (far_under(row::count_a) && draw.modulo(3, 0x101b2c30) == 0) code = 2;
    else if (far_under(row::count_b) && draw.modulo(3, 0x101b2cb4) == 0) code = 1;
    else if (far_under(row::count_c) && draw.modulo(3, 0x101b2d38) == 0) code = draw.modulo(5, 0x101b2d8c) != 0 ? 4 : 3;
    set_field(c, buffer, 8, std::uint32_t(std::int32_t(code)), 0x101b2dec);
    set_field(c, buffer, 9, sext8(flag), 0x101b2dfc);
    std::int32_t digit = draw.modulo(10, 0x101b2e1c);
    if (const auto staff = c.u32(manager + person::staff); staff) {
        c.set({{3, staff}, {4, c.u8(staff + 0x3b)}});
        c.call(callee::staff_level, 0x101b2e68);
        if (std::int8_t(c.r(3)) > 10) digit = 1;
    }
    set_field(c, buffer, 0xb, std::uint32_t(digit), 0x101b2e88);
    const auto desk = c.u32(c.toc(toc_slot::news_desk));
    if (c.i32(manager + person::id) >= std::int32_t(c.u32(c.toc(toc_slot::people_count))) - 0x10) {
        c.set({{3, desk}, {4, buffer}});
        c.call(callee::desk_big, 0x101b2eac);
    } else if (c.i16(club_at + club::reputation) > 0x1388) {
        c.set({{3, desk}, {4, buffer}, {5, c.u32(club_at + club::region)}});
        c.call(callee::desk_club, 0x101b2ecc);
    } else if (const auto league_at = c.u32(club_at + club::league); league_at) {
        if (c.i32(league_at) != std::int32_t(c.u32(c.toc(toc_slot::home_league)))) {
            c.set({{3, desk}, {4, buffer}, {5, league_at}});
            c.call(callee::desk_league, 0x101b2efc);
        }
    }
    const auto stamp = row_of(c, object, c.u32(club_at + club::id)) + row::stamp;
    const auto today = c.toc(toc_slot::today);
    c.put16(stamp + 2, c.u16(today + 2));
    c.put16(stamp, c.u16(today));
    c.put8(stamp + 4, c.u8(today + 4));
}

// ---- 0x101b1720 ----
void post_move_reach_news(Cpu& c, std::uint32_t person_at, std::uint32_t count_at) {
    if (!person_at || !c.u32(person_at + person::club)) return;
    Draw draw(c);
    Frame frame(c, 0x101b1720, 0x1c0, {.first_gpr = 24});
    if (draw.next(0x101b1780) % 4 == 0) return;
    if (event_after_today(c)) return;
    const auto buffer = frame.at(0xb8), people = frame.at(0x40);
    start_message(c, buffer, 0x1776, 0x101b1820);
    set_field(c, buffer, 0, c.u32(person_at + person::id), 0x101b1830);
    set_field(c, buffer, 1, name_id(c, person_at, person::name_a), 0x101b1844);
    set_field(c, buffer, 2, name_id(c, person_at, person::name_b), 0x101b1858);
    set_field(c, buffer, 3, name_id(c, person_at, person::name_c), 0x101b186c);
    set_field(c, buffer, 4, sext8(c.u8(person_at + person::status)), 0x101b1880);
    set_field(c, buffer, 5, c.u32(c.u32(person_at + person::club)), 0x101b1894);
    set_field(c, buffer, 6, c.u32(count_at), 0x101b18a4);
    set_field(c, buffer, 7, guest::extended(std::int16_t(draw.next(0x101b18c4) % 4)), 0x101b1900);
    std::int8_t reached = 0;
    if (const auto shortlist = c.u32(c.toc(toc_slot::shortlist)); shortlist) {
        c.set({{3, shortlist}, {4, person_at}, {5, 0x52}, {6, people}, {7, 0x1e}});
        c.call(callee::news_for_person, 0x101b1924);
        reached = std::int8_t(c.r(3));
    }
    const auto desk = c.toc(toc_slot::news_desk);
    for (std::uint32_t n = 0; std::int8_t(n) < reached; ++n) {
        c.set({{3, c.u32(desk)}, {4, buffer}, {5, c.u32(people + n * 4)}});
        c.call(callee::file_news, 0x101b1950);
    }
}

// ---- 0x101b7830 ----
void post_tenure_news(Cpu& c, std::uint32_t club_at) {
    if (event_after_today(c)) return;
    Frame frame(c, 0x101b7830, 0x140, {.first_gpr = 29});
    const auto buffer = frame.at(0x40), today = c.toc(toc_slot::today);
    start_message(c, buffer, 0x1772, 0x101b78c4);
    set_field(c, buffer, 0, c.u32(club_at + club::id), 0x101b78d4);
    std::uint32_t days = 100;
    if (const auto manager = c.u32(club_at + club::manager); manager) {
        const auto years = std::uint32_t(c.u16(today + 2)) - c.u16(manager + person::since_year);
        days = years * 0x16d + (std::uint32_t(c.i16(today)) - std::uint32_t(std::int32_t(c.i16(manager + person::since_day))));
    }
    set_field(c, buffer, 1, days, 0x101b7914);
    c.set({{3, c.u32(c.toc(toc_slot::news_desk))}, {4, buffer}, {5, club_at}, {6, 0}, {7, 0}, {8, 0}, {9, 0}});
    c.call(callee::file_news_more, 0x101b7938);
}

// ---- 0x101b8e80 ----
void post_manager_names_news(Cpu& c, std::uint32_t club_at) {
    if (event_after_today(c)) return;
    Frame frame(c, 0x101b8e80, 0x130, {.first_gpr = 31});
    const auto buffer = frame.at(0x40);
    start_message(c, buffer, 0x1782, 0x101b8f08);
    set_field(c, buffer, 0, c.u32(club_at + club::id), 0x101b8f18);
    set_field(c, buffer, 1, c.u32(c.u32(club_at + club::manager) + person::id), 0x101b8f2c);
    set_field(c, buffer, 2, name_id(c, c.u32(club_at + club::manager), person::name_a), 0x101b8f44);
    set_field(c, buffer, 3, name_id(c, c.u32(club_at + club::manager), person::name_b), 0x101b8f5c);
    set_field(c, buffer, 4, name_id(c, c.u32(club_at + club::manager), person::name_c), 0x101b8f74);
    c.set({{3, c.u32(c.toc(toc_slot::news_desk))}, {4, buffer}, {5, club_at}, {6, 0}, {7, 0}, {8, 0}, {9, 0}});
    c.call(callee::file_news_more, 0x101b8f98);
}

// ---- 0x101b0020 ----
bool club_in_the_red(Cpu& c, std::uint32_t object, std::uint32_t club_at) {
    if (!club_at) return guest::result(c, 0);
    Frame frame(c, 0x101b0020, 0x40, {.first_gpr = 30});
    c.set(3, club_at);
    c.call(callee::manager_flag, 0x101b0050);
    if (std::int8_t(c.r(3)) == 0) return guest::result(c, 0);
    c.set(3, club_at);
    c.call(callee::club_flag, 0x101b0068);
    if (std::int8_t(c.r(3)) != 0) return guest::result(c, 0);
    c.set({{3, c.u32(c.toc(toc_slot::employer))}, {4, club_at}});
    c.call(callee::employer_record, 0x101b0088);
    const auto employer = c.r(3);
    // The row's halfword at +8 under 3000, an employer, and its 64-bit counter negative (the high word's sign: the
    // subfc/subfe chain at 0x101b00bc..0x101b00cc compares the signed 64-bit value with 0).
    const auto count = c.i16(row_of(c, object, c.u32(club_at)) + row::count_a);
    const bool red = count < 3000 && employer && c.i32(employer) < 0;
    return guest::result(c, red ? 1 : 0);
}

// ---- 0x101b0f30 ----
void set_row_ratings(Cpu& c, std::uint32_t object, std::uint32_t club_at, std::uint32_t value) {
    const auto row_at = row_of(c, object, c.u32(club_at));
    c.put16(row_at + row::rating, value);
    c.put16(row_at + row::count_a, value);
    c.put16(row_at + row::count_c, value);
    c.put16(row_at + row::count_b, value);
}

// ---- 0x101bb900, 0x101bdf00 ----
namespace {
struct Text { std::int8_t kind; std::uint32_t minus, back; };
void copy_text(Cpu& c, std::uint32_t entry, std::uint32_t out, std::uint32_t limit, std::int8_t kind,
               std::initializer_list<Text> texts) {
    Frame frame(c, entry, 0x40, {});
    if (!out || std::int32_t(std::int16_t(limit)) < 0xf) return;
    for (const auto& text : texts)
        if (text.kind == kind) {
            c.set({{3, out}, {4, c.toc(toc_slot::text_pool) + 0x20000u - text.minus}});
            c.call(callee::copy_text, text.back);
            return;
        }
}
}

void pick_request_text(Cpu& c, std::uint32_t kind, std::uint32_t out, std::uint32_t limit) {
    copy_text(c, 0x101bb900, out, limit, std::int8_t(kind),
              {{1, 0x1e55, 0x101bb970}, {2, 0x1e42, 0x101bb984}, {3, 0x1e26, 0x101bb998}, {4, 0x1e02, 0x101bb9ac},
               {5, 0x1ddd, 0x101bb9c0}, {6, 0x1dbd, 0x101bb9d4}});
}

void pick_pair_text(Cpu& c, std::uint32_t kind, std::uint32_t out, std::uint32_t limit) {
    copy_text(c, 0x101bdf00, out, limit, std::int8_t(kind), {{1, 0x61e, 0x101bdf54}, {2, 0x605, 0x101bdf68}});
}

void virtual_stub_false(Cpu& c) { c.set(3, 0); }
}  // namespace cm::aot::manager_manager
