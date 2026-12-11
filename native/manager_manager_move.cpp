// MANAGER_MANAGER.CPP move block (manager_manager_move.hpp): the club row after a manager's post ends
// (0x101b5b20) and the two news writers it calls (0x101b7000, 0x101b75d0).
#include "manager_manager_move.hpp"
#include "manager_manager_move_detail.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace move;

// ---- 0x101b7000 ----
void post_row_news(Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t flags, std::uint32_t level) {
    (void)object;
    guest::Frame frame(c, 0x101b7000, 0x130, {.first_gpr = 29});
    guest::keep(c, {{29, club}, {30, flags}, {31, level}});
    const auto buffer = frame.at(0x38);
    start_message(c, buffer, 0x177e, 0x101b7034);
    set_field(c, buffer, 0, c.u32(club), 0x101b7044);
    set_field(c, buffer, 1, sext16(flags), 0x101b7054);
    set_field(c, buffer, 2, level, 0x101b7064);
    out(c, 0x102cc030, 0x101b7088, {c.u32(c.toc(cell::news_desk)), buffer, club, 0, 0, 0, 0});
}

// ---- 0x101b75d0 ----
void post_flags_news(Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t flags) {
    (void)object;
    guest::Frame frame(c, 0x101b75d0, 0x130, {.first_gpr = 30});
    guest::keep(c, {{30, flags}, {31, club}});
    copy_event_date(c, frame);
    if (event_after_today(c)) return;
    const auto buffer = frame.at(0x40);
    start_message(c, buffer, 0x1771, 0x101b7660);
    set_field(c, buffer, 0, c.u32(club), 0x101b7670);
    set_field(c, buffer, 1, sext16(flags), 0x101b7680);
    out(c, 0x102cc140, 0x101b7694, {c.u32(c.toc(cell::news_desk)), buffer, club});
}

// ---- 0x101b5b20 ----
void retire_post(Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t announce) {
    guest::Frame frame(c, 0x101b5b20, 0xc0, {.first_gpr = 18});
    native_fp::Arithmetic fp(c);
    Draws draws(c);
    const auto pool = c.toc(cell::doubles);
    const auto leagues_cell = c.toc(cell::leagues);
    const auto standing_cell = c.toc(cell::standing);
    const auto& table = draws.table();
    guest::keep(c, {{19, 0}, {21, standing_cell}, {22, 0}, {23, leagues_cell}, {24, table.base_cell}, {25, table.first},
                    {26, table.last_cell}, {27, table.cursor_cell}, {28, pool}, {29, object}, {30, club}, {31, announce}});
    const auto row = [&] { return c.u32(object) + c.u32(club) * row::size; };
    const auto flags_at = [&] { return row() + row::flags; };
    const auto level_at = [&] { return row() + row::level; };
    const auto level = [&] { return c.i32(level_at()); };
    const auto set_level = [&](std::int32_t v) { c.put32(level_at(), std::uint32_t(v)); };
    const auto bias = [&] { return c.f64(pool + pool::bias); };
    const auto announcing = [&] { return i8(announce) != 0; };
    const auto is_human = [&](std::uint32_t back) { return i8(out(c, 0x100c7d00, back, {club})) != 0; };
    const auto row_human = [&] { return (c.u8(row() + row::b2) & row::human) != 0; };
    const auto table_base = [&] { return c.u32(leagues_cell); };
    const auto league_at = [&](std::uint32_t id) { return c.u32(table_base() + id * 4); };
    const auto league_of = [&] { return league_at(c.u32(c.u32(club + club::league))); };
    // extsb of the skill byte of the person's staff record.
    const auto staff_skill = [&](std::uint32_t person) { return std::int32_t(i8(c.u8(c.u32(person + person::staff) + staff::skill))); };
    const auto set_flag = [&](std::uint32_t bit) { c.put16(flags_at(), c.u16(flags_at()) | bit); };
    const auto announce_flags = [&](std::uint32_t back) {
        guest::enter(c, back, {object, club, sext16(c.u16(flags_at()))});
        post_flags_news(c, object, club, sext16(c.u16(flags_at())));
    };

    // The row starts over: no flags, no level, the product of the reputation with itself and the factor scaled.
    c.put16(flags_at(), 0);
    c.put32(level_at(), 0);
    {
        const std::int32_t reputation = c.i16(club + club::reputation);
        const auto product = fp.fsub(widened(std::int32_t(std::uint32_t(reputation) * std::uint32_t(reputation))), bias());
        c.put_f64(row() + row::product, fp.fmul(c.f64(pool + pool::scale_a), product));
        c.put_f64(row() + row::factor, fp.fmul(c.f64(row() + row::factor), c.f64(pool + pool::scale_a)));
        c.put8(row() + row::b0, 0);
    }

    // A manager of long standing at a club that is not human may be leaving: the longer the stay (and the lower the
    // row's first rating) the likelier that a record {1, 6, club} goes to the object's list.
    std::int32_t days = 0;
    if (!row_human() && c.u32(club + club::manager) != 0 && !is_human(0x101b5c30)) {
        const auto manager = c.u32(club + club::manager);
        days = std::int32_t(out(c, 0x10718130, 0x101b5c4c,
                                {c.toc(cell::today), c.u32(manager + person::job_since), c.u32(manager + person::job_since + 4)}));
        guest::keep(c, {{19, std::uint32_t(days)}});
        const auto leaves = [&](std::int32_t modulus, std::uint32_t back_with, std::uint32_t back_without,
                                std::uint32_t append_with, std::uint32_t append_without) {
            const auto helper = c.u32(club + club::staff_person);
            if (helper != 0 && c.u32(helper + person::staff) != 0) {
                const auto drawn = draws.below(modulus, back_with);
                if (drawn > staff_skill(helper)) append_record(c, frame.at(0x3c), object, club, 1, 6, append_with);
            } else {
                const auto drawn = draws.below(modulus, back_without);
                if (drawn > 10) append_record(c, frame.at(0x3c), object, club, 1, 6, append_without);
            }
        };
        if (days > 0xe42 && c.i16(row() + row::rating_a) < 0xdac) leaves(30, 0x101b5cac, 0x101b5d4c, 0x101b5d28, 0x101b5db8);
        else if (days > 0x721 && c.i16(row() + row::rating_a) < 0xbb8) leaves(20, 0x101b5e18, 0x101b5eb4, 0x101b5e90, 0x101b5f1c);
    }

    if (is_human(0x101b5f24)) {
        // A human club: its level and flag set come from the table of its region (0x102b7450), when it has the entry.
        if (i8(out(c, 0x100ce250, 0x101b5f34, {club})) != 0) {
            if (announcing()) {
                guest::enter(c, 0x101b5f58, {object, club, 0, 0xffffffff});
                post_row_news(c, object, club, 0, 0xffffffff);
            }
        } else {
            const auto entry = out(c, 0x102b7450, 0x101b5f6c, {c.u32(c.toc(cell::regions)), c.u32(club + club::region)});
            guest::keep(c, {{20, entry}});
            if (entry != 0 && league_at(c.u32(entry)) != 0) {
                const auto answer = league_method(c, frame, league_at(c.u32(entry)), league::method_form, club, 0x101b5f9c);
                c.put16(flags_at(), answer);
                c.put32(level_at(), c.u32(entry));
                if (announcing()) {
                    guest::enter(c, 0x101b5ff8, {object, club, sext16(c.u16(flags_at())), c.u32(level_at())});
                    post_row_news(c, object, club, sext16(c.u16(flags_at())), c.u32(level_at()));
                }
            } else {
                c.put16(flags_at(), 0);
                c.put32(level_at(), 0xffffffff);
                if (announcing()) {
                    guest::enter(c, 0x101b6048, {object, club, 0, 0xffffffff});
                    post_row_news(c, object, club, 0, 0xffffffff);
                }
            }
        }
    } else {
        // Not human: the club's standing in its league sets the level and the flag set.
        out(c, 0x104b7e30, 0x101b6064, {c.u32(c.toc(cell::region_rules)), c.u32(club + club::region), frame.at(0x39), frame.at(0x38)});
        if (c.u32(club + club::manager) != 0) {
            const auto link = c.u32(club + club::league), region = c.u32(club + club::region);
            if (link == 0 || region == 0 || i8(c.u8(region + region::flags)) == 0 || league_at(c.u32(link)) == 0) {
                c.put16(flags_at(), 0x10);
            } else {
                const auto rules = out(c, 0x10459b50, 0x101b60b8, {c.u32(league_of() + league::owner), club});
                guest::keep(c, {{20, rules}});
                std::uint32_t other_rules = 0;
                const std::int32_t round = c.i32(club + club::round);
                if (round > -1 && round != c.i32(c.toc(cell::round_cell))) {
                    const auto competition = c.u32(c.toc(cell::competitions)) + std::uint32_t(round) * 0x6c;
                    other_rules = out(c, 0x10459b50, 0x101b6100, {c.u32(league_at(c.u32(competition)) + league::owner), club});
                    guest::keep(c, {{22, other_rules}});
                }
                if (rules == 0 || c.u8(rules + rule::base) < 1) {
                    set_level(8);
                    c.put16(flags_at(), c.u16(flags_at()) | 0x40);
                    announce_flags(0x101b616c);
                    return;
                }
                c.put32(level_at(), c.u8(rules + rule::base));
                if (level() == c.i16(league_of() + league::size)) set_level(level() - 1);
                const auto standing = out(c, 0x10103510, 0x101b61cc, {c.u32(standing_cell), club});
                guest::keep(c, {{18, standing}});
                const auto relation = i8(out(c, 0x100f55b0, 0x101b61d4, {standing}));
                if (relation == 0) {
                    // The signed 64-bit figure 0x100f5770 gives against 250 times the reputation.
                    out(c, 0x100f5770, 0x101b6284, {standing, 0, 0, 0, 1, 0});
                    const std::int64_t figure = std::int64_t((std::uint64_t(c.r(3)) << 32) | c.r(4));
                    const std::int64_t bar = std::int64_t(std::int32_t(std::uint32_t(std::int32_t(c.i16(club + club::reputation))) * 250u));
                    if (bar < figure && level() > 5) set_level(level() - 1);
                } else if (relation > 0) {
                    if (relation == 2) set_level(level() > 5 ? level() - 3 : level() - 2);
                    else if (relation == 1) set_level(level() > 5 ? level() - 2 : level() - 1);
                } else if (relation == -2) {
                    set_level(level() + 1);
                } else if (relation > -2) {
                    if (level() < 5) set_level(level() + 1);
                }
                // The club's league against its rival's and the days of the manager's stay move the level again.
                const auto first = c.u32(club + club::league), second = c.u32(club + club::rival);
                if (first == 0 || second == 0 || first == second) {
                    if (days < 0x16d) set_level(level() + 1);
                    else if (days > 0x447 && level() > 10) set_level(level() - 1);
                    // (between 0x16d and 0x447 the original tests days > 0x721: dead)
                } else if (c.i16(first + league::rating) > c.i16(second + league::rating)) {
                    if (level() > 10) set_level(level() + 1);
                    set_level(level() > 5 ? level() + 2 : level() + 4);
                } else {
                    const auto v = level();
                    if (v > 10) set_level(v - 7);
                    else if (v > 5) set_level(v - 3);
                    else if (v > 2) set_level(v - 2);
                }
                {  // from 1 to the league's size less one, kept as a byte
                    std::int32_t v = level();
                    if (v < 1) {
                        v = 1;
                    } else {
                        const std::int32_t limit = c.i16(league_of() + league::size) - 1;
                        if (limit < v) v = limit;
                    }
                    set_level(std::int8_t(v));
                }
                if (row_human() && c.u8(rules + rule::low) >= 1 && c.u8(rules + rule::high) >= 1) {
                    const auto sum = std::int32_t(c.u8(rules + rule::step)) + level();
                    const auto scaled = fp.fmul(c.f64(pool + pool::scale_b), fp.fsubs(widened(sum), bias()));
                    set_level(std::int8_t(std::int32_t(fp.fctiwz(0, scaled))));
                    std::int32_t v = level();
                    const std::int32_t low = c.u8(rules + rule::low), high = c.u8(rules + rule::high);
                    if (low > v) v = low;
                    else if (high < v) v = high;
                    set_level(std::int8_t(v));
                }
                // The league's own methods (+0xa0, +0xa4) and its bounds on the level choose the flag set.
                const auto ask = [&](std::uint32_t slot, std::uint32_t second_argument, std::uint32_t back) {
                    // The rank methods read r5, which holds the row there.
                    return i8(league_method(c, frame, league_of(), slot, second_argument, back,
                                            slot == league::method_rank ? std::optional{row()} : std::nullopt)) != 0;
                };
                const auto choose = [&] {
                    if (!ask(league::method_ask, table_base(), 0x101b65d0) && level() <= std::int32_t(i8(c.u8(frame.at(0x39))))) {
                        set_flag(2);
                        return;
                    }
                    if (const auto tier_region = c.u32(club + club::region);
                        tier_region != 0 && c.i32(tier_region + region::tier) != c.i32(c.toc(cell::tier_cell)) &&
                        !ask(league::method_ask, table_base(), 0x101b6650) &&
                        level() <= std::int32_t(i8(c.u8(frame.at(0x39)))) + std::int32_t(i8(c.u8(frame.at(0x38))))) {
                        set_flag(1);
                        return;
                    }
                    if (ask(league::method_ask, table_base(), 0x101b66bc) && level() <= std::int32_t(i8(c.u8(league_of() + league::low)))) {
                        set_flag(4);
                        return;
                    }
                    const auto league_now = league_of();
                    const auto high = c.u8(league_now + league::high);
                    if (i8(high) != 0 && level() <= std::int32_t(i8(high))) {
                        set_flag(8);
                        return;
                    }
                    if (level() <= c.i16(league_now + league::size) / 2) {  // truncated toward zero
                        c.put16(flags_at(), 0x40);
                        return;
                    }
                    if (ask(league::method_rank, std::uint32_t(level()), 0x101b67a4)) {
                        const auto league_again = league_of();
                        if (level() >= c.i16(league_again + league::size) - std::int32_t(i8(c.u8(league_again + league::margin)))) {
                            set_flag(0x20);
                            return;
                        }
                    }
                    c.put16(flags_at(), ask(league::method_rank, table_base(), 0x101b6820) ? 0x10 : 0);
                };
                choose();
                // A club of the original's game (not human) may have its flag set stirred by draws on its helper.
                if (!row_human() && !ask(league::method_ask, table_base(), 0x101b68a4)) {
                    const auto helper = c.u32(club + club::staff_person);
                    if (helper != 0 && c.u32(helper + person::staff) != 0) {
                        const auto cap = [&] { return staff_skill(c.u32(club + club::staff_person)) + c.i32(level_at()) * 5; };
                        const auto first_draw = draws.below(50, 0x101b68e8);
                        if (first_draw > cap()) {
                            set_flag(0x80);
                        } else {
                            const auto second_draw = draws.below(75, 0x101b6980);
                            if (second_draw > cap()) {
                                set_flag(0x100);
                            } else {
                                const auto third_draw = draws.below(100, 0x101b6a18);
                                if (third_draw > cap()) set_flag(0x200);
                            }
                        }
                        if (other_rules != 0 && c.u8(other_rules + rule::low) <= 1) {
                            const std::int32_t bound = (0x1d - staff_skill(c.u32(club + club::staff_person))) / 5;
                            const std::int32_t base = c.u8(other_rules + rule::base);
                            if (base <= bound) {
                                set_flag(0x400);
                            } else if (base <= bound + 4) {
                                c.put16(flags_at(), c.u16(flags_at()) ^ 0x80);
                                c.put16(flags_at(), c.u16(flags_at()) ^ 0x200);
                                set_flag(0x100);
                            }
                        }
                    }
                }
            }
            if (announcing()) announce_flags(0x101b6ba0);
        }
    }

    // A first rating under 0x1964 pulls the four ratings up along a fixed slope.
    if (c.i16(row() + row::rating_a) < 0x1964) {
        const auto slope = c.f64(pool + pool::slope), scale = c.f64(pool + pool::scale_c);
        const auto adjust = [&](std::uint32_t at, double value) {
            c.put16(row() + at, std::uint32_t(std::int32_t(fp.fctiwz(0, fp.fmul(scale, value)))));
        };
        adjust(row::rating_a, fp.multiply_add<0x101b6bec>(slope, fp.fsub(widened(c.i16(row() + row::rating_a)), bias()),
                                                          c.f64(pool + pool::offset_a)));
        adjust(row::rating_b, fp.multiply_add<0x101b6c30>(slope, fp.fsub(widened(c.i16(row() + row::rating_b)), bias()),
                                                          c.f64(pool + pool::offset_b)));
        adjust(row::rating_c, fp.multiply_add<0x101b6c6c>(slope, fp.fsub(widened(c.i16(row() + row::rating_c)), bias()),
                                                          c.f64(pool + pool::offset_b)));
        adjust(row::rating_d, fp.multiply_add<0x101b6ca8>(slope, fp.fsub(widened(c.i16(row() + row::rating_d)), bias()),
                                                          c.f64(pool + pool::offset_b)));
    }

    // The row's relation byte: 0 for a human club or one the standing gives nothing for.
    if (is_human(0x101b6cc8)) {
        c.put8(row() + row::b1, 0);
    } else {
        const auto standing = out(c, 0x10103510, 0x101b6cdc, {c.u32(standing_cell), club});
        if (standing == 0) c.put8(row() + row::b1, 0);
        else c.put8(row() + row::b1, out(c, 0x100f55b0, 0x101b6ce8, {standing}));
    }

    // The manager's own ratings follow the club's reputation up.
    if (const auto manager = c.u32(club + club::manager); manager != 0 && c.u32(manager + person::staff) != 0) {
        const auto record = c.u32(manager + person::staff);
        const std::int32_t a = c.i16(record + staff::b), reputation = c.i16(club + club::reputation);
        if (a < reputation) {
            const auto step = fp.fmul(c.f64(pool + pool::scale_c), fp.fsubs(widened(reputation - a), bias()));
            c.put16(record + staff::b, std::uint32_t(a + std::int32_t(fp.fctiwz(0, step))));
            const auto again = c.u32(c.u32(club + club::manager) + person::staff);
            if (c.i16(again + staff::b) > 0x2710) c.put16(again + staff::b, 0x2710);
            const auto last = c.u32(c.u32(club + club::manager) + person::staff);
            const std::int32_t c2 = c.i16(last + staff::c), rep = c.i16(club + club::reputation);
            const auto pull = fp.fmul(c.f64(pool + pool::scale_d), fp.fsubs(widened(rep - c2), bias()));
            c.put16(last + staff::c, std::uint32_t(c2 + std::int32_t(fp.fctiwz(0, pull))));
            const auto final_record = c.u32(c.u32(club + club::manager) + person::staff);
            if (c.i16(final_record + staff::c) > 0x2710) c.put16(final_record + staff::c, 0x2710);
        }
    }
    if (const auto manager = c.u32(club + club::manager); manager != 0 && c.u32(manager + person::staff) != 0) {
        const auto record = c.u32(manager + person::staff);
        const std::int32_t reputation = c.i16(club + club::reputation), a = c.i16(record + staff::b);
        if (reputation > a) {
            const auto step = fp.fmul(c.f64(pool + pool::scale_c), fp.fsubs(widened(reputation - a), bias()));
            c.put16(record + staff::b, std::uint32_t(a + std::int32_t(fp.fctiwz(0, step))));
        }
    }
    if (const auto manager = c.u32(club + club::manager); manager != 0) {
        if (c.i32(manager + person::id) >= c.i32(c.toc(cell::people_count)) - 0x10 && i8(c.u8(manager + person::level)) < 0x14)
            c.put8(manager + person::level, c.u8(manager + person::level) + 1);
    }

    // The row's counters and flags are cleared.
    c.put8(row() + row::b2, c.u8(row() + row::b2) & 0x7f);
    c.put8(row() + row::b4, 0);
    c.put8(row() + row::b3, c.u8(row() + row::b3) & 0x87);
    c.put8(row() + row::b2, c.u8(row() + row::b2) & 0xfb);
    c.put32(row() + row::w28, 0);
    c.put8(row() + row::b5, 0);
    c.put8(row() + row::b3, c.u8(row() + row::b3) & 0x7f);
    c.put8(row() + row::b40, c.u8(row() + row::b40) & 0xe0);
    c.put16(row() + row::c12, 0);
    c.put16(row() + row::c14, 0);
    c.put16(row() + row::c16, 0);
    if (const auto watched = c.u32(c.toc(cell::watch)); watched != 0) out(c, 0x1010a000, 0x101b6fdc, {watched, club});
}
}
