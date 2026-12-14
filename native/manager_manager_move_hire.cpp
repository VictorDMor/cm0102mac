// MANAGER_MANAGER.CPP move block (manager_manager_move.hpp): the board row after a post is renewed (0x1019dd00),
// a manager takes a post (0x101b0100) and the row's reaction to the manager's results (0x101b83f0 and its news).
#include "manager_manager_daily.hpp"
#include "manager_manager_move.hpp"
#include "manager_manager_move_detail.hpp"
#include "manager_manager_review.hpp"
#include "manager_manager_rematch.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace move;

// ---- 0x101b8b00 ----
void post_category_news(Cpu& c, std::uint32_t object, std::uint32_t link, std::uint32_t club, std::uint32_t step) {
    (void)object;
    guest::Frame frame(c, 0x101b8b00, 0x140, {.first_gpr = 29});
    guest::keep(c, {{29, link}, {30, club}, {31, step}});
    copy_event_date(c, frame);
    if (event_after_today(c)) return;
    const auto buffer = frame.at(0x40);
    start_message(c, buffer, 0x1781, 0x101b8b98);
    set_field(c, buffer, 0, c.u32(club), 0x101b8ba8);
    set_field(c, buffer, 1, c.u32(link), 0x101b8bb8);
    set_field(c, buffer, 2, sext8(step), 0x101b8bc8);
    out(c, 0x102cc030, 0x101b8bec, {c.u32(c.toc(cell::news_desk)), buffer, club, 0, 0, 0, 0});
}

// ---- 0x101bde70 ----
bool region_claimed(Cpu& c, std::uint32_t region, std::uint32_t exclude) {
    if (region == 0) return true;
    const auto people = c.u32(c.toc(cell::people));
    const auto count = c.i32(c.toc(cell::people_count));
    auto at = people + std::uint32_t(count - 0x10) * person::size;
    for (int n = 0; n < 0x10; ++n, at += person::size) {
        if (i8(c.u8(at + person::flag)) == 0 || at == exclude) continue;
        const auto side = c.u32(at + person::job_club);
        if (side == 0) continue;
        const auto link = c.u32(side + club::league);
        if (link == 0) continue;
        if (c.u32(link + league::owner) == region) return true;
    }
    return false;
}

// ---- 0x101b7bc0 ----
void post_vacancy_news(Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t person) {
    guest::Frame frame(c, 0x101b7bc0, 0x140, {.first_gpr = 25});
    Draws draws(c);
    const auto& table = draws.table();
    guest::keep(c, {{25, object}, {26, club}, {27, person}, {30, table.base_cell}, {31, table.cursor_cell}});
    const auto buffer = frame.at(0x38);
    const auto row = [&] { return c.u32(object) + c.u32(club) * row::size; };
    start_message(c, buffer, 0x1774, 0x101b7bf4);
    set_field(c, buffer, 0, c.u32(club), 0x101b7c04);
    set_field(c, buffer, 1, 0, 0x101b7c14);
    if (c.u32(club + club::manager) != 0) return;
    if (i8(out(c, 0x100c7d00, 0x101b7c28, {club})) == 0) {
        const auto standing = out(c, 0x10103510, 0x101b7c40, {c.u32(c.toc(cell::standing)), club});
        c.put64(row() + row::factor, c.u64(c.toc(cell::doubles) + pool::record));
        out(c, 0x100f5770, 0x101b7c74, {standing, 0, 0, 0, 1, 0});
        set_field(c, buffer, 2, c.r(4), 0x101b7c84);
        const auto old = c.u32(club + club::manager);
        const std::uint32_t mask = (c.u8(row() + row::b2) & row::human) ? 0xffffffffu : 0;
        c.put32(club + club::manager, person);
        c.put8(row() + row::b2, c.u8(row() + row::b2) | row::human);
        guest::keep(c, {{28, mask}, {29, old}});
        guest::enter(c, 0x101b7cd8, {object, club, 0});
        retire_post(c, object, club, 0);
        c.put32(club + club::manager, old);
        c.put8(row() + row::b2, (c.u8(row() + row::b2) & 0x7f) | (mask & row::human));
        set_field(c, buffer, 3, sext16(c.u16(row() + row::flags)), 0x101b7d18);
        const auto drawn = draws.next(0x101b7d40);
        set_field(c, buffer, 4, std::uint32_t(std::int32_t(drawn) % 2), 0x101b7d74);  // the signed remainder: -1, 0 or 1
    } else {
        set_field(c, buffer, 2, 0, 0x101b7d88);
        set_field(c, buffer, 3, 0xffffffff, 0x101b7d98);
        set_field(c, buffer, 4, 0, 0x101b7da8);
    }
    out(c, 0x102cbc10, 0x101b7dc0, {c.u32(c.toc(cell::news_desk)), buffer, person, 1});
}

// ---- 0x101b83f0 ----
void adjust_row_by_category(Cpu& c, std::uint32_t object, std::uint32_t link, std::uint32_t club) {
    guest::Frame frame(c, 0x101b83f0, 0x70, {.first_gpr = 23});
    Draws draws(c);
    const auto& table = draws.table();
    const auto leagues_cell = c.toc(cell::leagues);
    guest::keep(c, {{23, object}, {24, link}, {25, club}, {26, leagues_cell}, {27, table.base_cell}, {28, table.first},
                    {29, table.last_cell}, {30, table.cursor_cell}});
    const auto manager = c.u32(club + club::manager);
    if (manager == 0) return;
    const auto league = c.u32(c.u32(leagues_cell) + c.u32(link) * 4);
    if (league == 0) return;
    const std::int32_t days = std::int32_t(out(c, 0x10718130, 0x101b8454,
                                              {c.toc(cell::today), c.u32(manager + person::job_since), c.u32(manager + person::job_since + 4)}));
    guest::keep(c, {{31, std::uint32_t(days)}});
    const auto row = [&] { return c.u32(object) + c.u32(club) * row::size; };
    const auto rating = [&] { return std::int32_t(c.i16(row() + row::rating_a)); };
    const auto set_rating = [&](std::int32_t v) { c.put16(row() + row::rating_a, std::uint32_t(v)); };
    const auto reputation = [&] { return std::int32_t(c.i16(club + club::reputation)); };
    if (days < 0x16d && rating() < 0x1964) set_rating(0x1964);
    const auto category = std::int32_t(i8(league_method(c, frame, league, league::method_category, club, 0x101b84a4)));
    const auto announce = [&](std::int32_t step, std::uint32_t back) {
        guest::enter(c, back, {object, link, club, std::uint32_t(step)});
        post_category_news(c, object, link, club, std::uint32_t(step));
    };
    const auto file = [&](std::uint32_t detail, std::uint32_t back) { append_record(c, frame.at(0x38), object, club, 1, detail, back); };
    const auto review_board = [&](std::uint32_t back) {
        guest::enter(c, back, {object, club, 0});
        review(c, object, club, 0);
    };
    // Lowered by `step`, kept between 1 and `top` (the first test the row's high bound, the second its floor).
    const auto lower = [&](std::int32_t step, std::int32_t top) {
        set_rating(rating() - step);
        if (rating() > top) set_rating(top);
        else if (rating() < 1) set_rating(1);
    };
    switch (category) {
    case -3:
        lower(0x6d6, 0xbb8);
        announce(-3, 0x101b8ab4);
        file(0, 0x101b8adc);
        break;
    case -2:
        lower(0x4e2, 0xbb8);
        announce(-2, 0x101b8970);
        if (days > 0x2da) {
            file(0, 0x101b89a0);
        } else {
            const auto drawn = draws.below(15000, 0x101b89c4) + 0x4e2;
            if (drawn < reputation()) file(0, 0x101b8a34);
            else review_board(0x101b8a48);
        }
        break;
    case -1:
        lower(0x2ee, 0xdac);
        announce(-1, 0x101b8828);
        if (days > 0x5b4) {
            file(6, 0x101b8858);
        } else if (days > 0x2da) {
            const auto drawn = draws.below(20000, 0x101b8884);
            if (drawn < reputation()) file(0, 0x101b88f0);
            else review_board(0x101b8904);
        }
        break;
    case 0:
        set_rating(rating() - 0xfa);
        if (c.i16(row() + row::flags) == -3) {
            set_rating(0xdac);
            announce(0, 0x101b86d4);
            if (days > 0xe42) {
                file(6, 0x101b8704);
            } else if (reputation() > 0x1a5e && days > 0x5b4) {
                const auto drawn = draws.below(15000, 0x101b873c);
                if (drawn < reputation()) file(6, 0x101b87a8);
                else review_board(0x101b87bc);
            }
        }
        break;
    case 1:
        break;
    case 2: {
        set_rating(rating() + 0x2ee);
        if (rating() > 0x2710) set_rating(0x2710);
        if (rating() < 0x1964) set_rating(0x1964);
        announce(2, 0x101b85c0);
        const auto answer = i8(out(c, 0x1014c2e0, 0x101b85d8, {club, 0, 1, 0, 0}));
        if (answer == 0 && days > 0xe42) {
            const auto drawn = std::int16_t(draws.below(15000, 0x101b8608) + 0xea6);
            if (drawn < reputation()) file(6, 0x101b867c);
        }
        break;
    }
    case 3:
        set_rating(rating() + 0x4e2);
        if (rating() > 0x2710) set_rating(0x2710);
        if (rating() < 0x2134) set_rating(0x2134);
        announce(3, 0x101b8544);
        break;
    default:
        break;
    }
}

// ---- 0x1019dd00 ----
void renew_club_row(Cpu& c, std::uint32_t object, std::uint32_t club) {
    guest::Frame frame(c, 0x1019dd00, 0xb0, {.first_gpr = 20, .gpr_offset = -0x40, .first_fpr = 31});
    native_fp::Arithmetic fp(c);
    Draws draws(c);
    const auto& table = draws.table();
    const auto id = c.u32(club);
    const auto offset = id * row::size;
    const auto pool_at = c.toc(cell::doubles), floats = c.toc(cell::floats);
    const auto links_cell = c.toc(cell::links), tactics_cell = c.toc(cell::tactics);
    guest::keep(c, {{20, object}, {21, club}, {22, id}, {23, offset}, {24, links_cell}, {25, tactics_cell},
                    {26, table.base_cell}, {27, table.first}, {28, table.last_cell}, {29, table.cursor_cell},
                    {30, floats}, {31, pool_at}});
    const auto row = [&] { return c.u32(object) + offset; };
    const auto bias = [&] { return c.f64(pool_at + pool::bias); };
    const auto reputation = [&] { return std::int32_t(c.i16(club + club::reputation)); };
    const auto fl = [&](std::uint32_t at) { return double(c.f32(floats + at)); };
    const auto staff_of_manager = [&] { return c.u32(c.u32(club + club::manager) + person::staff); };
    const auto set_human_bit = [&] { c.put8(row() + row::b2, (c.u8(row() + row::b2) & 0x7f) | row::human); };

    set_human_bit();
    guest::enter(c, 0x1019dd64, {object, club, 1});
    retire_post(c, object, club, 1);
    set_human_bit();
    {   // The tactics object's table of the clubs' states: this club's entry is set to 2.
        const auto tactics = c.u32(tactics_cell);
        c.put8(c.u32(c.u32(tactics + 0x988) + 0xdc) + id * 0xc + 4, 2);
    }

    // The manager's own ratings are pulled to the club's reputation (his record at +0x1c).
    {
        const auto manager = c.u32(club + club::manager);
        const auto same_region = c.u32(club + club::region) == c.u32(manager + person::home);
        const auto record = c.u32(manager + person::staff);
        const auto scale = c.f64(pool_at + pool::scale_c);
        if (same_region) {
            const std::int32_t a = c.i16(record + staff::b);
            auto delta = fp.fsubs(widened(reputation() - a), bias());
            auto base = fp.fsub(widened(a), bias());
            c.put16(record + staff::b, std::uint32_t(fp.fctiwz(0, fp.multiply_add<0x1019ddf8>(scale, delta, base))));
            const auto again = staff_of_manager();
            const std::int32_t a2 = c.i16(again + staff::a);
            base = fp.fsub(widened(a2), bias());
            delta = fp.fsubs(widened(reputation() - a2), bias());
            c.put16(again + staff::a, std::uint32_t(fp.fctiwz(0, fp.multiply_add<0x1019de40>(scale, delta, base))));
        } else {
            const std::int32_t other = c.i16(record + staff::c), a = c.i16(record + staff::b);
            const auto delta = fp.fsubs(widened(reputation() - other), bias());
            const auto base = fp.fsub(widened(a), bias());
            c.put16(record + staff::b, std::uint32_t(fp.fctiwz(0, fp.multiply_add<0x1019dea0>(scale, delta, base))));
        }
    }

    // f31: the manager's second rating against the reputation, with the floats' markers for a missing value.
    double f31 = fp.fsubs(widened(c.i16(staff_of_manager() + staff::b)), bias());
    if (fl(fpool::marker) == f31) {  // (fcmpu: equal; a NaN is not equal)
        const std::int32_t rep = c.i16(club + club::reputation);
        if (rep == 0) {
            f31 = fl(fpool::fallback);
        } else {
            const std::int32_t half = std::int32_t(std::uint32_t(rep) + (std::uint32_t(rep) >> 31)) >> 1;
            f31 = fp.fsubs(widened(half), bias());
        }
    } else if (f31 < fl(fpool::floor_)) {
        const auto x = draws.below(1000, 0x1019df4c) + 500;
        f31 = fp.fsubs(widened(x), bias());
    }
    double f1 = fp.fsubs(widened(reputation()), bias());
    if (fl(fpool::marker) == f1) {
        f1 = fp.frsp(f31);
    } else if (f1 < fl(fpool::floor_)) {
        const auto x = draws.below(750, 0x1019e004) + 250;
        f1 = fp.fsubs(widened(x), bias());
    }
    f31 = fp.fmuls(fl(fpool::scale), fp.fdivs(f31, f1));
    if (f31 > fl(fpool::high)) f31 = fl(fpool::high);
    else if (f31 < fl(fpool::low)) f31 = fl(fpool::low);

    // The ratings are drawn around f31.
    const auto around = [&](std::uint32_t at, std::uint32_t back_a, std::uint32_t back_b) {
        const auto a = draws.below(500, back_a);
        const auto b = draws.below(500, back_b);
        const auto sum = fp.fadds(f31, fp.fsubs(widened(a), bias()));
        c.put16(row() + at, std::uint32_t(fp.fctiwz(0, fp.fsubs(sum, fp.fsubs(widened(b), bias())))));
        return a;
    };
    around(row::rating_a, 0x1019e0ac, 0x1019e100);
    if (c.i16(row() + row::rating_a) < 0x186a) {
        c.put16(row() + row::rating_a, std::uint32_t(draws.below(1250, 0x1019e1bc) + 0x186a));
    } else if (c.i16(row() + row::rating_a) > 0x251c) {
        c.put16(row() + row::rating_a, std::uint32_t(0x2710 - draws.below(500, 0x1019e230)));
    }
    std::int32_t keep30 = 0;
    {
        const auto a = draws.below(500, 0x1019e298);
        keep30 = a;  // r30 holds it at the calls below
        const auto b = draws.below(500, 0x1019e2ec);
        c.put16(row() + row::rating_b, std::uint32_t(c.i16(row() + row::rating_a) + a - b));
    }
    if (c.i16(row() + row::rating_b) < 0x186a) {
        c.put16(row() + row::rating_b, std::uint32_t(draws.below(1250, 0x1019e370) + 0x186a));
    } else if (c.i16(row() + row::rating_b) > 0x2710) {
        c.put16(row() + row::rating_b, 0x2710);
    }
    around(row::rating_c, 0x1019e3ec, 0x1019e440);
    if (c.i16(row() + row::rating_c) < 0x1482) {
        c.put16(row() + row::rating_c, std::uint32_t(draws.below(250, 0x1019e4fc) + 0x1482));
    } else if (c.i16(row() + row::rating_c) > 0x2710) {
        c.put16(row() + row::rating_c, 0x2710);
    }
    const auto last_first = around(row::rating_d, 0x1019e578, 0x1019e5cc);
    if (c.i16(row() + row::rating_d) < 0x1676) {
        c.put16(row() + row::rating_d, std::uint32_t(draws.below(250, 0x1019e688) + 0x1676));
    } else if (c.i16(row() + row::rating_d) > 0x2710) {
        c.put16(row() + row::rating_d, 0x2710);
    }
    guest::keep(c, {{22, std::uint32_t(last_first)}, {30, std::uint32_t(keep30)}});

    // The row's counters are cleared.
    c.put16(row() + row::c10, 0);
    c.put16(row() + row::c12, 0);
    c.put16(row() + row::c14, 0);
    c.put16(row() + row::c16, 0);
    c.put8(row() + row::b2, c.u8(row() + row::b2) & 0xef);
    c.put8(row() + row::b2, c.u8(row() + row::b2) & 0xdf);
    c.put8(row() + row::b2, c.u8(row() + row::b2) & 0xbf);
    c.put64(row() + row::factor, c.u64(pool_at + pool::record));
    c.put8(row() + row::b4, 0);
    c.put8(row() + row::b3, c.u8(row() + row::b3) & 0x87);
    c.put8(row() + row::b2, c.u8(row() + row::b2) & 0xfb);
    c.put32(row() + row::w28, 0);
    c.put8(row() + row::b5, 0);
    c.put8(row() + row::b3, c.u8(row() + row::b3) & 0x7f);
    c.put8(row() + row::b40, c.u8(row() + row::b40) & 0xe0);

    out(c, 0x10382890, 0x1019e7e0, {c.u32(c.toc(cell::deals)), c.u32(club + club::manager), club, 1, offset + row::b40,
                                    c.u32(object), offset + 3, offset + 2});
    if (c.i32(c.u32(club + club::manager)) >= c.i32(c.toc(cell::people_count)) - 0x10) {
        out(c, 0x103e9ac0, 0x1019e808, {c.u32(tactics_cell), club});
        out(c, 0x1036ec30, 0x1019e818, {c.u32(c.u32(tactics_cell) + 0x988), club});
        for (std::uint32_t n = 0; n < 50; ++n) {
            guest::keep(c, {{22, n * 4}, {23, n}});
            const auto slot = c.u32(club + club::applicants + n * 4);
            if (slot != 0) out(c, 0x103afb90, 0x1019e848, {c.u32(links_cell), club, slot, 1, 1});
        }
    }
    if (i8(out(c, 0x100c7d00, 0x1019e860, {club})) != 0) {
        c.put8(row() + row::b1, 0);
    } else {
        const auto standing = out(c, 0x10103510, 0x1019e878, {c.u32(c.toc(cell::standing)), club});
        if (standing != 0) c.put8(row() + row::b1, out(c, 0x100f55b0, 0x1019e884, {standing}));
        else c.put8(row() + row::b1, 0);
    }
}

// ---- 0x101b0100 ----
void hire_manager(Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t person) {
    guest::Frame frame(c, 0x101b0100, 0x2c0, {.first_gpr = 22});
    // The vacancy planner can return from reporting a failed search with
    // another TOC in r2. Both the notice and the deal lookup read the live
    // pointer through the cell kept in r24 at entry (0x101b0110).
    const guest::Kept<24> object_cell(c, c.toc(cell::object));
    const auto today = c.toc(cell::today), count_cell = c.toc(cell::people_count);
    const auto success_flag = c.toc(slots::success), message_buffer = c.toc(slots::message), pool_str = c.toc(slots::pool);
    guest::keep(c, {{22, count_cell}, {23, today}, {25, success_flag}, {26, message_buffer},
                    {27, pool_str}, {28, object}, {29, club}, {31, person}});
    const auto is_human = [&](std::uint32_t back) { return i8(out(c, 0x100c7d00, back, {club})) != 0; };
    const auto leagues = [&](std::uint32_t id) { return c.u32(c.u32(c.toc(cell::leagues)) + id * 4); };
    const auto status_is = [&](std::uint32_t at, std::int32_t a, std::int32_t b) {
        const auto s = std::int32_t(i8(c.u8(at)));
        return s == a || s == b;
    };

    // The post the person holds now, which this move ends: the club that has him.
    std::uint32_t employer = 0;
    bool human = is_human(0x101b013c);
    if (human && c.u32(person + person::side_club) != 0 && status_is(person + person::side_status, 5, 0xc)) {
        employer = c.u32(person + person::side_club);
    } else {
        human = is_human(0x101b0178);
        employer = (!human && c.u32(person + person::job_club) != 0) ? c.u32(person + person::job_club) : 0;
    }
    guest::keep(c, {{30, employer}});
    if (employer != 0) {
        const auto first_human = is_human(0x101b01a8);
        if (!first_human && status_is(person + person::status, 5, 0xc) && employer == c.u32(person + person::job_club)) {
            const auto region = c.u32(employer + club::region), link = c.u32(employer + club::league);
            if (region != 0 && i8(c.u8(region + region::flags)) != 0 && link != 0 && leagues(c.u32(link)) != 0)
                {
                guest::enter(c, 0x101b0224, {object, employer, person});
                plan_vacancy(c, object, employer, person);
            }
        } else if (is_human(0x101b0238) && status_is(person + person::side_status, 5, 0xc) &&
                   employer == c.u32(person + person::side_club) && c.i16(employer + club::reputation) > 0xdac &&
                   c.u32(c.u32(employer + club::region) + 0x74) == 0) {
            guest::enter(c, 0x101b0290, {object, employer, person});
            plan_vacancy(c, object, employer, person);
        }
    }
    if (employer != 0 && !is_human(0x101b02a0) && status_is(person + person::status, 0xf, 0xc))
        out(c, 0x10084a80, 0x101b02e0, {c.u32(object_cell), person});

    // The hiring date goes into the club's row (+0x20).
    out(c, 0x107156f0, 0x101b02f8, {frame.at(0x38), 0x17, 7, 0x7b3, 0xffffffff});
    {
        const auto club_id = c.u32(club);
        const auto dest = c.u32(object) + club_id * row::size + row::date;
        c.put16(dest + 2, c.u16(frame.at(0x3a)));
        c.put16(dest, c.u16(frame.at(0x38)));
        c.put8(dest + 4, c.u8(frame.at(0x3c)));
    }
    const auto fail = [&](std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line) {
        assertion(c, {.at = at, .file = pool_str + 0x37, .format = pool_str + 0x4b, .title = pool_str + 0x58,
                      .name = frame.at(name), .extension = frame.at(extension), .line = line},
                  message_buffer, success_flag);
    };
    if (c.u32(person + person::staff) == 0) fail(0x101b0344, 0x278, 0xb0, 0x346f);

    const auto end_post_or = [&](std::uint32_t back, std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line) {
        if (c.u32(person + person::post_a) != 0) {
            guest::enter(c, back, {object, person, employer});
            end_post(c, object, person, employer);
        } else {
            fail(at, name, extension, line);
        }
    };
    const auto clear_post_or = [&](std::uint32_t back, std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line) {
        if (c.u32(person + person::staff) != 0) {
            guest::enter(c, back, {object, person, employer});
            clear_post(c, object, person, employer);
        } else {
            fail(at, name, extension, line);
        }
    };
    const auto say = [&](std::uint32_t back, std::uint32_t kind, std::uint32_t named) {
        guest::enter(c, back, {object, person, named, club, kind});
        announce(c, object, person, named, club, kind);
    };

    if (!is_human(0x101b0388)) {
        if (employer == 0 || employer != c.u32(person + person::job_club)) {
            say(0x101b07d4, 2, 0);
        } else {
            const auto index = std::uint32_t(std::int32_t(i8(c.u8(person + person::status))) - 5);
            if (index <= 10) (void)c.toc(-0x53f4);  // the jump table's address, read before the switch
            switch (index <= 10 ? index : 99) {
            case 10:
                end_post_or(0x101b03e8, 0x101b0400, 0x258, 0xa8, 0x3480);
                clear_post_or(0x101b0458, 0x101b0470, 0x238, 0xa0, 0x3486);
                say(0x101b04c4, 2, employer);
                break;
            case 6:
                end_post_or(0x101b04e4, 0x101b04fc, 0x218, 0x98, 0x348f);
                say(0x101b0550, 1, employer);
                break;
            case 7:
                end_post_or(0x101b0570, 0x101b0588, 0x1f8, 0x90, 0x3498);
                clear_post_or(0x101b05e0, 0x101b05f8, 0x1d8, 0x88, 0x349e);
                say(0x101b064c, 3, employer);
                break;
            case 1:
            case 3:
                clear_post_or(0x101b066c, 0x101b0684, 0x1b8, 0x80, 0x34a8);
                say(0x101b06d8, 2, employer);
                break;
            case 0:
                clear_post_or(0x101b06f8, 0x101b0710, 0x198, 0x78, 0x34b1);
                say(0x101b0764, 3, employer);
                break;
            default:
                if (c.u32(person + person::staff) != 0) {
                    guest::enter(c, 0x101b0784, {object, person, employer});
                    clear_post(c, object, person, employer);
                }
                if (c.u32(person + person::post_a) != 0) {
                    guest::enter(c, 0x101b07a0, {object, person, employer});
                    end_post(c, object, person, employer);
                }
                say(0x101b07b8, 2, employer);
                break;
            }
        }
    } else {
        if (employer == 0 || employer != c.u32(person + person::side_club)) {
            say(0x101b0c1c, 2, 0);
        } else {
            const auto index = std::uint32_t(std::int32_t(i8(c.u8(person + person::side_status))) - 5);
            if (index <= 10) (void)c.toc(-0x53f8);
            switch (index <= 10 ? index : 99) {
            case 10:
                end_post_or(0x101b0830, 0x101b0848, 0x178, 0x70, 0x34e4);
                clear_post_or(0x101b08a0, 0x101b08b8, 0x158, 0x68, 0x34ea);
                say(0x101b090c, 2, employer);
                break;
            case 6:
                end_post_or(0x101b092c, 0x101b0944, 0x138, 0x60, 0x34f3);
                say(0x101b0998, 1, employer);
                break;
            case 7:
                end_post_or(0x101b09b8, 0x101b09d0, 0x118, 0x58, 0x34fc);
                clear_post_or(0x101b0a28, 0x101b0a40, 0xf8, 0x50, 0x3502);
                say(0x101b0a94, 2, employer);
                break;
            case 1:
            case 3:
                clear_post_or(0x101b0ab4, 0x101b0acc, 0xd8, 0x48, 0x350c);
                say(0x101b0b20, 2, employer);
                break;
            case 0:
                clear_post_or(0x101b0b40, 0x101b0b58, 0xb8, 0x40, 0x3515);
                say(0x101b0bac, 3, employer);
                break;
            default:
                if (c.u32(person + person::staff) != 0) {
                    guest::enter(c, 0x101b0bcc, {object, person, employer});
                    clear_post(c, object, person, employer);
                }
                if (c.u32(person + person::post_a) != 0) {
                    guest::enter(c, 0x101b0be8, {object, person, employer});
                    end_post(c, object, person, employer);
                }
                say(0x101b0c00, 2, employer);
                break;
            }
        }
        if (c.u8(person + person::side_status) != 5) c.put8(person + person::side_status, 5);
    }

    // The new post: the news desk and the regions' claims, the hiring date, the club's links.
    const auto in_last_sixteen = [&] { return c.i32(person + person::id) >= c.i32(count_cell) - 0x10; };
    if (in_last_sixteen()) {
        out(c, 0x102cda60, 0x101b0c58, {c.u32(c.toc(cell::news_desk)), person, employer});
        const auto region = c.u32(club + club::region);
        if (region != 0 && (c.u8(region + region::flags) & 1) != 0) {
            if (employer != 0 && c.u32(employer + club::region) != 0) {
                guest::enter(c, 0x101b0c90, {object, c.u32(employer + club::region), person});
                const bool claimed = region_claimed(c, c.u32(employer + club::region), person);
                guest::result(c, claimed ? 1 : 0);
                if (!claimed) {
                    const auto other = c.u32(employer + club::region);
                    c.put8(other + region::flags, c.u8(other + region::flags) & 0xfd);
                    c.put8(other + region::flags, c.u8(other + region::flags) | 1);
                }
            }
            const auto mine = c.u32(club + club::region);
            c.put8(mine + region::flags, c.u8(mine + region::flags) & 0xfe);
            c.put8(mine + region::flags, c.u8(mine + region::flags) | 2);
        }
    }
    if (is_human(0x101b0ce0)) {
        c.put16(person + person::side_since + 2, c.u16(today + 2));
        c.put16(person + person::side_since, c.u16(today));
        c.put8(person + person::side_since + 4, c.u8(today + 4));
    } else {
        c.put16(person + person::job_since + 2, c.u16(today + 2));
        c.put16(person + person::job_since, c.u16(today));
        c.put8(person + person::job_since + 4, c.u8(today + 4));
    }
    c.put32(club + club::manager, person);
    if (!is_human(0x101b0d28)) {
        c.put32(person + person::job_club, club);
        const auto post = c.u32(person + person::post_a);
        bool placed = false;
        if (post != 0 && c.i16(post + 0xa) + 0x2ee > c.i16(club + club::reputation)) {
            std::uint32_t n = 0;
            while (n < 50 && c.u32(club + club::applicants + n * 4) != 0) ++n;
            if (n < 50) {
                c.put32(club + club::applicants + n * 4, person);
                placed = true;
            }
        }
        c.put8(person + person::status, placed ? 0xc : 5);
    } else {
        c.put32(person + person::side_club, club);
        c.put8(person + person::side_status, 5);
    }
    if (in_last_sixteen()) {
        out(c, 0x1030f950, 0x101b0df0, {c.u32(c.toc(cell::hire_a)), person});
        out(c, 0x103d2860, 0x101b0e08, {c.u32(c.toc(cell::hire_b)), person, employer, club});
    }
    guest::enter(c, 0x101b0e14, {object, club});
    renew_club_row(c, object, club);
    if (!is_human(0x101b0e1c)) {
        for (std::uint32_t n = 0; n < 50; ++n) {
            const auto holder = c.u32(club + club::applicants + n * 4);
            guest::keep(c, {{22, n * 4}, {25, n}});
            if (holder == 0 || c.u32(holder + person::post_a) == 0) continue;
            const auto deal = out(c, 0x10082f20, 0x101b0e50, {c.u32(object_cell), holder});
            if (deal == 0) continue;
            guest::keep(c, {{23, deal}});
            struct Release {
                std::uint32_t bit, back;
            };
            for (const auto [bit, back] : {Release{0x8, 0x101b0e6c}, {0x200, 0x101b0e84}, {0x400, 0x101b0e9c}, {0x2000, 0x101b0eb4},
                                           {0x10000, 0x101b0ed0}, {0x80000, 0x101b0eec}, {0x800000, 0x101b0f08}})
                if ((c.u32(deal + 0x50) & bit) != 0) out(c, 0x1037f7d0, back, {deal, bit});
        }
    }
}
}
