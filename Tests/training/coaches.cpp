#include "fixture.hpp"
#include "cases.hpp"
#include "compat/training/coaching.hpp"
#include "grid_setup.hpp"
#include "compat/training/staff.hpp"
#include "compat/training/defaults.hpp"

namespace cm::checks::training {
void check_coaching() {
    const auto run = owner::coaching_rating;
    const auto grid = [](State& st, Word target, unsigned) -> Word {
        require(target == info_entry && st.r<4>(16) == coach, "coaching manager");
        return coaches;
    };
    for (unsigned mask = 0; mask < 64; ++mask)
        for (int score : {-128, -1, 0, 8, 9, 15, 20, 127}) {
            const int area = int(mask % 5);
            auto s = coach_grid(area);
            guest::Cpu c(*s);
            int total = 0;
            unsigned used = 0;
            for (unsigned i = 0; i < 6; ++i) {
                const auto id = (mask & (1u << i)) ? i : 0xffffffffu;
                c.put32(coaches + 12 * i, id);
                const auto value = std::int8_t(i == 4 ? 0 : score);
                c.put8(coaches + 12 * i + 4 + area, value);
                if (id != 0xffffffffu && value) {
                    ++used;
                    total += value;
                }
            }
            const int points = used ? int(float(total) / coaching_weights[used - 1]) : 0;
            const auto result = compare(*s, run, {.reply = grid, .mutation = true});
            require(result->r<4>(12) == Word(std::max(50, int(points * (40.0 / 7.0)))), "coach weighting and floor");
        }
    for (int area : {-128, -1, 0, 4, 127}) {
        auto s = coach_grid(area);
        guest::Cpu c(*s);
        for (unsigned i = 0; i < 6; ++i) c.put8(coaches + 12 * i + 4 + area, 18);
        compare(*s, run, {.reply = grid, .mutation = true, .repeat_unobserved = true});
    }
    // The complete source is live before any store, including unaligned
    // overlaps in either direction. Exercise the unobserved copy too.
    for (int offset = -24; offset <= 24; ++offset) {
        auto s = coach_grid(1);
        guest::Cpu c(*s);
        const auto source = stack - 0x48 + offset;
        c.put32(toc - 0x4c84, source);
        for (unsigned i = 0; i < 6; ++i) {
            c.put_f32(source + 4 * i, coaching_weights[i]);
            c.put8(coaches + 12 * i + 5, 17);
        }
        compare(*s, run, {.reply = grid, .mutation = true, .repeat_unobserved = true});
    }
    for (unsigned words = 0; words < 6; ++words) {
        auto source_fault = coach_grid(0);
        guest::Cpu(*source_fault).put32(toc - 0x4c84, fixture + 0x20000 - words * 4);
        compare(*source_fault, run, {.fault = true, .repeat_unobserved = true});
        auto store_fault = coach_grid(0);
        constexpr Word frame = fixture + 0x30000;
        store_fault->memory.map(frame, 0x38 + words * 4);
        store_fault->memory.map(frame + 0x70, 0x20);
        guest::Cpu(*store_fault).set(1, frame + 0x80);
        compare(*store_fault, run, {.fault = true, .repeat_unobserved = true});
    }
    auto s = coach_grid(0);
    guest::Cpu c(*s);
    for (unsigned i = 0; i < 6; ++i) c.put8(coaches + 12 * i + 4, 20);
    compare(*s, run, {.reply = grid, .stop_at = 1});
    compare(*s, run, {.reply = grid, .change = [](State& st, Effects& e, Word at, unsigned) {
                          if (at == stack - 0x34 && !e.mutated) {
                              e.mutated = true;
                              guest::Cpu(st).put_f32(at, 1.1f);
                          }
                      }});
    s->wr<1>(1308, 1);
    compare(*s, run, {.reply = grid, .trap = Trap::inexact});
    s->wr<1>(1308, 0);
    c.put_f32(divisors + 20, 0.0f);
    compare(*s, run, {.reply = grid, .mutation = true});
    s->wr<1>(1304, 1);
    compare(*s, run, {.reply = grid, .trap = Trap::invalid});
    s->wr<1>(1304, 0);
    c.put_f32(divisors + 20, 1.0f);
    c.put_f64(factors + 16, -600.0);
    compare(*s, run, {.reply = grid, .mutation = true});
    c.put32(toc - 0x4c7c, 0);
    compare(*s, run, {.reply = grid, .fault = true});
    c.put32(coach, 73);
    require(compare(*s, run)->r<4>(12) == 100, "AI coaching");
    c.put32(club + 0x90, 0);
    require(compare(*s, run)->r<4>(12) == 100, "unmanaged club");
    c.set(4, 0);
    require(compare(*s, run)->r<4>(12) == 0, "no club");
    c.put32(toc - 0x4c84, fixture + 0x1fffc);
    compare(*s, run, {.fault = true});
    s = coach_grid(0);
    for (Word record : {0u, fixture + 0x1fffc, fixture + 0x1fff4}) {
        compare(*s, run, {.reply = [=](State&, Word, unsigned) { return record; }, .fault = true});
    }
    report(coaching_entry, 106, {info_entry});
}

void check_staff() {
    const auto run = owner::refresh_coaches;
    auto s = staff_list(false, 0, -1, 0);
    compare(*s, run, {.reply = ClubStaff{.human = 0}});
    compare(*s, run, {.reply = ClubStaff{.type = 128}});
    compare(*s, run, {.reply = ClubStaff{.lead = 0}});
    for (int value : {-128, -127, -32, -11, 0, 8, 16, 42, 96, 127})
        for (unsigned mask = 0; mask < 32; ++mask) {
            s = staff_list(mask & 1, mask, 0, value);
            auto result = compare(*s, run, {.reply = ClubStaff{}, .mutation = true});
            const int used = std::popcount(mask);
            for (unsigned i = 0; i < 5; ++i) {
                const int actual = result->memory.read<1>(coaches + 4 + i);
                if (!(mask & (1u << i))) {
                    require(!actual, "assigned a disabled area");
                    continue;
                }
                const auto r = [value](int a) { return int(std::int8_t(value + a - 48)); };
                const auto field = [value](int a) { return int(std::int8_t(value + a)); };
                const int raw[] = {(21 - field(0x32) + r(0x30)) / 2, (r(0x41) + r(0x30) + field(0x32)) / 3,
                                   (r(0x30) + field(0x2e) + field(0x32)) / 3, (r(0x30) + field(0x32)) / 2, r(0x31)};
                const auto divided = int(std::int8_t(float(std::int8_t(raw[i])) / penalties[used - 1]));
                require(actual == std::clamp(divided, 1, 20), "area score");
            }
        }
    const ClubStaff six{.assistants = {trainers + 112, trainers + 224, trainers + 336, trainers + 448, trainers + 560}};
    for (int old : {-1, 0, 1, 3, 5, 6, 7}) {
        s = staff_list(false, 31, old, 8);
        auto result = compare(*s, run, {.reply = six, .mutation = true, .repeat_unobserved = true});
        std::set<Word> ids;
        for (unsigned i = 0; i < 6; ++i) {
            ids.insert(result->memory.read<4>(coaches + 12 * i));
            require(result->memory.read<2>(coaches + 12 * i + 9) == 0xaa55 &&
                        result->memory.read<1>(coaches + 12 * i + 11) == 0xf1,
                    "coach row padding");
        }
        require(ids == std::set<Word>{0, 1, 2, 3, 4, 5}, "six coaches");
    }
    s = staff_list(false, 31, 6, 15);
    for (unsigned n = 1; n <= 48; ++n) compare(*s, run, {.reply = six, .stop_at = n});
    auto changed = compare(*s, run, {.reply = ClubStaff{.remove = true}});
    require(!changed->memory.read<1>(running) && changed->memory.read<4>(coaches) == 0xffffffffu, "lost coach");
    for (unsigned n = 8; n <= 12; ++n) compare(*s, run, {.reply = ClubStaff{.remove = true}, .stop_at = n});
    compare(*s, run, {.reply = ClubStaff{.assistants = {trainers + 784, 0, trainers, 0, 0}}});
    compare(*s, run, {.reply = ClubStaff{.grid = 0}, .fault = true});
    compare(*s, run, {.reply = ClubStaff{.lead = 0x133333}, .fault = true});
    guest::Cpu c(*s);
    for (unsigned i = 0; i < 6; ++i) c.put32(coaches + 12 * i, 0);
    compare(*s, run, {.reply = six});
    compare(*s, run, {.reply = six, .change = [](State& st, Effects& e, Word at, unsigned) {
                          if (at == coaches + 8 && !e.mutated) {
                              e.mutated = true;
                              guest::Cpu(st).put8(coaches + 4, 0);
                          }
                      }});
    c.put32(toc - 0x4c7c, 0);
    compare(*s, run, {.reply = six, .fault = true});
    c.put32(toc - 0x4c80, 0);
    compare(*s, run, {.fault = true});
    s = staff_list(false, 3, 0, 11);
    s->wr<1>(1308, 1);
    compare(*s, run, {.reply = ClubStaff{}, .trap = Trap::inexact});
    s->wr<1>(1308, 0);
    s->wr<1>(1304, 1);
    guest::Cpu(*s).put_f32(workloads + 4, 0);
    compare(*s, run, {.reply = ClubStaff{}, .trap = Trap::invalid});
    report(update_club, 352,
           {human_control, club_type, info_entry, lead_query, assistant_query, fill, coach_query, 0x10739890,
            0x10768810, 0x1077b720, 0x10769b60});
}

void check_defaults() {
    const auto run = owner::default_schedules;
    const auto answer = [](State& st, Word t, unsigned n) {
        guest::Cpu c(st);
        if (t == configure_entry) {
            if (c.r(3)) {
                c.put8(c.r(3) + 0x15, c.r(5));
                c.put8(c.r(3) + 0x14, c.r(4));
            }
        } else if (t == finish_schedule) {
            c.put8(c.r(3) + 0x12, 0xff);
        }
        return reply(st, t, n);
    };
    for (int change : {-1, 0, 1, 7, 15, 16}) {
        auto s = managers_input(defaults_entry);
        guest::Cpu c(*s);
        c.put32(trainers + 112 * 12, 89 - change);
        auto result = compare(*s, run, {.reply = answer, .mutation = true});
        guest::Cpu actual(*result);
        require(actual.u8(running) == (change >= 0 && change < 16), "default manager rejection");
        for (Word i = 0; i < 167; ++i) {
            const auto address = task + 152 * i;
            require(actual.u8(address + 0x12) == 255, "unfinished default");
            if (i >= 37 && i < 47) continue;
            const auto index = i < 7 ? i : (i - 7) % 10;
            const auto type = i < 7 ? i : index >= 8 ? 7 : index - 1;
            require(actual.u8(address + 0x14) == index && actual.u8(address + 0x15) == (type & 255),
                    "schedule template");
        }
    }
    auto s = managers_input(defaults_entry);
    guest::Cpu c(*s);
    c.put32(trainers + 15 * 112, 91);
    for (unsigned n = 1; n <= 57; ++n) compare(*s, run, {.reply = answer, .stop_at = n});
    compare(*s, run, {.reply = answer, .stop_at = 208});
    compare(*s, run, {.reply = answer, .stop_at = 374});
    c.put32(trainers + 15 * 112, 89);
    compare(*s, run, {.reply = answer, .repeat_unobserved = true});
    compare(*s, run, {.reply = answer, .change = [](State& st, Effects& e, Word at, unsigned) {
                          if (at == trainers + 12 * 112 && !e.mutated) {
                              e.mutated = true;
                              guest::Cpu(st).put32(at, 89);
                          }
                      }});
    c.put32(people_cell, 0);
    compare(*s, run, {.reply = answer, .fault = true});
    report(defaults_entry, 391, {configure_entry, finish_schedule, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
}
} // namespace cm::checks::training
