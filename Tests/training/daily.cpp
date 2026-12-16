#include "fixture.hpp"
#include "cases.hpp"
#include "compat/training/draw.hpp"
#include "day_input.hpp"
#include "compat/training/daily.hpp"

namespace cm::checks::training {
void check_draw() {
    const auto run = owner::draw;
    const auto answer = [](State&, Word t, unsigned n) -> Word {
        require(t == refill && n <= 2, "extra correction or refill");
        return n == 1 ? 0x87654321 : 0x1234ffff;
    };
    auto s = input(draw_entry);
    guest::Cpu c(*s);
    for (Word bound : {0u, 1u, 65535u, 65536u, 65537u, 0xffff0000u, 0xffff0001u, 0xffffffffu, 0x80000000u, 0x7fffffffu,
                       0x1999999au, 0x33333333u, 0x0ccccccdu, 0xf3333333u}) {
        for (Word bias : {0u, 1u, 0x10000u, 0x7fffffffu, 0x80000000u, 0xffffffffu})
            for (unsigned pattern = 0; pattern < 4; ++pattern) {
                draw_input(c, bias, pattern);
                c.set(3, bound);
                const auto result = compare(*s, run, {.reply = answer, .mutation = true});
                if (!bound) require(result->memory.read<4>(cursor) == c.u32(cursor), "zero advanced draw pool");
            }
    }
    for (double value : {0.0, -0.0, 1.0, -1.0, 65535.0, std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()}) {
        draw_input(c, 3, 0);
        c.set(3, 0x7fffffff);
        c.put_f64(factors, value);
        compare(*s, run, {.reply = answer, .mutation = true});
    }
    draw_input(c, 1, 3);
    c.set(3, 65536);
    for (unsigned i : {1u, 2u}) compare(*s, run, {.reply = answer, .stop_at = i});
    compare(*s, run, {.reply = answer, .repeat_unobserved = true});
    draw_input(c, 1, 0);
    compare(*s, run, {.reply = answer, .change = [](State& st, Effects& e, Word at, unsigned) {
                          if (at == draw_table + 4 && !e.mutated) {
                              e.mutated = true;
                              guest::Cpu(st).put32(salt, 1234);
                          }
                      }});
    c.s.wr<1>(1308, 1);
    compare(*s, run, {.reply = answer, .trap = Trap::inexact});
    c.s.wr<1>(1308, 0);
    c.s.wr<1>(1304, 1);
    c.put_f64(factors, 0.0);
    compare(*s, run, {.reply = answer, .trap = Trap::invalid});
    for (Word bound : {1u, 65536u, 0xffffffffu, 0x80000000u}) {
        for (int slot : {-0x7b90, -0x7b84, -0x7b88}) {
            draw_input(c, 0, 0);
            c.set(3, bound);
            c.put32(toc + slot, 0);
            compare(*s, run, {.reply = answer, .fault = true});
        }
        draw_input(c, 0, 0);
        c.put32(cursor, 0x7ffff000);
        c.put32(pool_end, 0x80000000);
        compare(*s, run, {.reply = answer, .fault = true});
    }
    draw_input(c, 0, 0);
    c.set(3, 65536);
    c.put32(toc - 0x4c7c, 0);
    compare(*s, run, {.reply = answer, .fault = true});
    report(draw_entry, 131, {refill});
}

void check_day() {
    const auto run = owner::update_player;
    for (int weeks : {0, 1, 2, 29, 30, 31, -1})
        for (int flags : {0, 4, 8, 12, 15})
            for (int kind : {0, 1, 2, 3}) {
                DailyPlan plan{.weeks = weeks, .affiliation = kind, .flags = flags};
                auto s = plan.input();
                auto result = compare(*s, run, {.reply = plan, .mutation = true});
                require(result->memory.read<2>(selection + 2) == 5, "daily week");
            }
    for (int mode = 0; mode < 4; ++mode) {
        DailyPlan plan{.null_schedule = mode == 3};
        auto s = plan.input();
        if (mode == 0) s->wr<4>(16, 0);
        if (mode == 1) s->memory.write<4>(staff, 90);
        if (mode == 2) s->memory.write<4>(staff + 0x14, 0);
        compare(*s, run, {.reply = plan, .mutation = true});
    }
    auto check = [run](DailyPlan plan) {
        auto s = plan.input();
        return compare(*s, run, {.reply = plan, .mutation = true});
    };
    for (int flags : {0, 4, 8, 12})
        for (int affiliation : {0, 1, 2, 3})
            for (int skill : {15, 16, 18, 19})
                for (int kinds : {0, 1, 2, 3}) {
                    check({.weeks = 2,
                           .skill = skill,
                           .affiliation = affiliation,
                           .group_types = kinds,
                           .flags = flags,
                           .row_count = 2,
                           .job = true,
                           .per_draw = true});
                }
    for (int effort : {-128, -31, -30, 19, 20, 21, 24, 25, 26, 70, 71, 127})
        for (int coaching : {-32768, 0, 95, 96, 100, 104, 105, 32767})
            for (int level : {-8, -7, -6, 0, 4, 5, 7}) {
                check({.weeks = 3, .level = level, .effort = effort, .coaching = coaching, .per_draw = true});
            }
    for (int skill : {-128, 15, 18, 19, 127})
        for (int effort : {-30, 20, 21, 25, 70})
            for (Word seed : {0u, 1u, 2u, 3u, 9u, 10u, 19u, 20u, 65535u}) {
                check({.weeks = 3, .skill = skill, .effort = effort, .seed = seed});
            }
    for (int weeks : {0, 1, 2, 31, -1})
        for (int forced : {0, 1, 2, -32768})
            for (int progress : {-128, -8, -1, 0, 1, 50, 51, 99, 100, 101, 127})
                for (Word seed : {0u, 9u, 16u}) {
                    check({.weeks = weeks,
                           .forced = forced,
                           .row_count = 2,
                           .progress = progress,
                           .proficiency = 2,
                           .job = true,
                           .seed = seed});
                }
    for (int proficiency : {-128, -127, 0, 1, 2, 3, 18, 19, 20, 126, 127})
        for (int progress : {-1, 0, 1, 100})
            check({.row_count = 3, .progress = progress, .proficiency = proficiency, .job = true});
    for (int attitude : {-128, 0, 1, 10, 14, 15, 16, 127})
        for (int aptitude : {-128, 0, 1, 2, 11, 12, 13, 127})
            for (Word seed : {0u, 1u, 2u, 10u, 11u}) {
                check({.row_count = 2,
                       .progress = 1,
                       .aptitude = aptitude,
                       .attitude = attitude,
                       .job = true,
                       .seed = seed});
            }
    for (int value : {-128, -96, -95, -94, -5, 0, 5, 104, 105, 106, 127}) {
        check({.row_count = 2, .progress = 100, .review_value = value, .job = true});
    }
    check({.row_count = 3, .progress = 100, .job = true, .disabled = true});
    check({.row_count = 3, .progress = 100, .job = true, .blocked = true});
    check({.row_count = 3, .progress = 100, .injury_stage = -1, .job = true});
    check({.row_count = -1});
    for (Word missing : {0x103d0bb0, 0x103d0bf8, 0x103d0c4c, 0x103d0e00, 0x103d0e48}) {
        DailyPlan plan{.affiliation = 3, .flags = missing > 0x103d0d00 ? 4 : 0, .missing = missing};
        auto s = plan.input();
        compare(*s, run, {.reply = plan, .fault = true});
        // Make just the second lookup valid after the club disappears.
        s->memory.map(0x90, 4);
        s->memory.write<4>(0x90, coach);
        compare(*s, run, {.reply = plan, .mutation = true});
    }
    constexpr Word elapsed = stack - 0x140 + 0xe4, reciprocal = stack - 0x140 + 0xec,
                   position_count = stack - 0x140 + 0xe8;
    // The signed-byte loop index wraps while the address keeps advancing.
    // Bound a malformed run at a real call, then at a live count change.
    {
        DailyPlan plan{.flags = 4, .row_count = 128, .progress = 0};
        auto s = plan.input();
        auto result = compare(*s, run, {.reply = plan, .stop_at = 150});
        require(result->pc == direction_entry && result->r<4>(16) > table + 128 * 8 &&
                    std::int8_t(result->r<4>(80)) < 0,
                "Lost signed retraining wrap");
    }
    {
        DailyPlan plan{.row_count = 128, .progress = 0};
        auto s = plan.input();
        compare(*s, run, {.reply = plan, .change = [](State& st, Effects& effects, Word at, unsigned) {
                              if (!effects.mutated && at == table + 128 * 8 + 7) {
                                  require(st.r<4>(13 * 4) == 128, "Wrong position iteration after wrap");
                                  effects.mutated = true;
                                  st.memory.write<4>(position_count, 0xffffff80);
                              }
                          }});
    }
    for (Word at : {elapsed, reciprocal, position_count, selection + 6, table + 7, week_cell}) {
        DailyPlan plan{.weeks = 2, .row_count = 2, .job = true, .per_draw = true};
        auto s = plan.input();
        compare(*s, run, {.reply = plan, .change = [=](State& st, Effects& e, Word cell, unsigned) {
                              if (!e.mutated && at == cell && (at != elapsed || st.r<4>(56) == 5)) {
                                  e.mutated = true;
                                  guest::Cpu c(st);
                                  if (at == elapsed)
                                      c.put16(at, 0);
                                  else if (at == reciprocal)
                                      c.put32(at, 0x80000000);
                                  else if (at == position_count)
                                      c.put32(at, 1);
                                  else if (at == week_cell)
                                      c.put16(at, 0);
                                  else
                                      c.put8(at, 0x85);
                              }
                          }});
    }
    // The first coaching lookup separates schedule selection from the
    // remaining areas and from position updates. Replace each live pointer
    // there and check an effect that depends on the replacement.
    constexpr Word schedule_slot = stack - 0x140 + 0xdc, assignment_slot = stack - 0x140 + 0xe0;
    for (Word slot : {schedule_slot, assignment_slot, daily_rows}) {
        DailyPlan plan{.forced = 1, .effort = 60, .row_count = 1, .progress = -1, .seed = 0};
        auto s = plan.input();
        guest::Cpu c(*s);
        c.put8(selection + 8 + 4, 0x50);
        c.put32(row, staff_id);
        c.put32(row + 4, 0x00010aff);
        const auto replacement = slot == schedule_slot     ? schedule_at + 152
                                 : slot == assignment_slot ? selection + 8
                                                           : row;
        const auto reply = [=](State& st, Word target, unsigned n) {
            if (slot == schedule_slot && target == intensity_query && st.r<4>(16)) {
                require(st.r<4>(12) == replacement && st.r<4>(16) < 5, "stale daily schedule");
                return Word(0);
            }
            return plan(st, target, n);
        };
        const auto result =
            compare(*s, run, {.reply = reply, .change = [=](State& st, Effects& e, Word cell, unsigned) {
                                  if (!e.mutated && cell == reciprocal) {
                                      e.mutated = true;
                                      st.memory.write<4>(slot, replacement);
                                  }
                              }});
        require(result->memory.read<1>(out) == Word(slot != assignment_slot) &&
                    result->memory.read<1>(out + 1) == Word(slot == schedule_slot ? 0xff : 1) &&
                    result->memory.read<1>(table + 6) == Word(slot == daily_rows ? 10 : 12) &&
                    result->memory.read<1>(row + 6) == Word(slot == daily_rows ? 12 : 10),
                "stale daily input pointer");
    }
    for (int weeks : {0, 1, 2, 31}) {
        DailyPlan plan{
            .weeks = weeks, .forced = 1, .effort = 60, .upper = 120, .row_count = 2, .progress = -1, .seed = 0};
        const auto result = check(plan);
        require(result->memory.read<1>(out) == Word(std::min(weeks, 30)) && result->memory.read<1>(table + 6) == 12 &&
                    result->memory.read<1>(table + 14) == 8,
                "backlog or forced position selected the wrong weeks");
    }
    for (Word at : {staff + 0x14, task + 0x6328, toc - 0x7b84, toc - 0x7b90, toc - 0x7b88, toc - 0x7be4}) {
        DailyPlan plan{.row_count = 2};
        auto s = plan.input();
        s->memory.write<4>(at, 0x32320000);
        compare(*s, run, {.reply = plan, .fault = true});
    }
    for (Word sp : {stack - 0x4000 + 0x13c, stack - 0x3ffc, stack + 0xff8, stack + 0x1004}) {
        DailyPlan plan{};
        auto s = plan.input();
        s->wr<4>(4, sp);
        compare(*s, run, {.reply = plan, .fault = true});
    }
    std::set<Word> visited;
    auto interrupt = [&](DailyPlan plan, int state = 0) {
        auto s = plan.input();
        if (state == 1) s->wr<4>(16, 0);
        if (state == 2) s->memory.write<4>(staff + 0x14, 0);
        std::map<Word, unsigned> first;
        compare(*s, run,
                {.reply =
                     [&](State& st, Word t, unsigned n) {
                         first.emplace(st.r<4>(4128), n);
                         return plan(st, t, n);
                     },
                 .repeat_unobserved = true});
        for (auto [back, n] : first)
            if (visited.insert(back).second) compare(*s, run, {.reply = plan, .stop_at = n});
    };
    interrupt({}, 1);
    interrupt({}, 2);
    interrupt({.null_schedule = true});
    interrupt(
        {.weeks = 3, .skill = 19, .affiliation = 3, .row_count = 2, .progress = 60, .job = true, .per_draw = true});
    interrupt({.flags = 4, .row_count = 1, .proficiency = 1, .job = true, .seed = 0});
    interrupt({.row_count = 2, .progress = -3, .per_draw = true});
    interrupt({.row_count = 2, .progress = 100, .job = true, .seed = 0});
    for (int effort : {-30, 35})
        for (Word seed = 0; seed < 50; ++seed)
            interrupt({.weeks = 2,
                       .effort = effort,
                       .row_count = 2,
                       .progress = 62,
                       .job = true,
                       .per_draw = true,
                       .seed = seed});
    require(visited.size() == 55, "daily service boundary coverage");
    report(daily, 1015, {fill,        schedule_entry,  contract_entry,    manager_entry,  load,       injury,
                         find_entry,  direction_entry, intensity_query,   coaching_entry, 0x103d5d10, refill,
                         magnitude,   employed,        suitability_entry, stage_entry,    review,     publish,
                         apply_entry, prune_entry,     0x10739890,        0x10768810,     0x1077b720, 0x10769b60});
}
} // namespace cm::checks::training
