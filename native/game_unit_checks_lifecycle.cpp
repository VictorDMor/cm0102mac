// GAME.CPP block `lifecycle`: cases for the application's run, start-up and shut-down, the day loop, the daily schedule and the pooled
// generator's draw. Callees the original reaches through the dispatcher are answered on both sides (the scripts of the cases) or
// poked to write the date they would compute; the unit's own rewritten routines the day loop and the schedule call directly run for
// real (their generated bodies on the original's side). Each case may carry an independent expectation (Case::verify).
#include "game_unit_checks.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace cm::aot::game_unit_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90;
std::uint32_t reg3(State& s) { return std::uint32_t(s.r<4>(guest::reg::gpr(3))); }
// The compiler's `sample % limit` with the sign of the limit, as the draw's small arm takes it.
std::int32_t remainder_of(std::uint32_t sum, std::int32_t limit) {
    const auto quotient = std::int32_t(std::int64_t(std::int32_t(sum)) / limit);
    const auto rest = sum - std::uint32_t(quotient) * std::uint32_t(limit);
    return std::int32_t(limit > 0 ? rest : 0u - rest);
}
// Distinct leftovers in r4-r10 so a path that leaves them as the caller had them is compared too.
const std::vector<std::pair<unsigned, std::uint32_t>> leftovers = {{4, 0x44444444}, {5, 0x55555555}, {6, 0x66666666}, {7, 0x77777777},
                                                                    {8, 0x88888888}, {9, 0x99999999}, {10, 0xaaaaaaaa}};
std::vector<std::pair<unsigned, std::uint32_t>> with_leftovers(std::vector<std::pair<unsigned, std::uint32_t>> registers) {
    registers.insert(registers.end(), leftovers.begin(), leftovers.end());
    return registers;
}
}

// 0x10118ec0: the step: 0x107474a0 (answered), then the game driver 0x10119530. The driver is a routine of this unit under check too (block `middle`), so it is
// not answered: the run ends where it is entered (Case::exits), with the link register the call leaves (the address after the original's `bl`).
GAME_UNIT_CASES("lifecycle_run") {
    const auto at_the_driver = [](State& s) { return std::uint32_t(s.r<4>(guest::reg::lr)) == 0x10118ed8; };
    cases.push_back({.entry = 0x10118ec0, .registers = with_leftovers({{2, program_toc}}), .label = "run, the driver entered",
                     .answers = {{0x107474a0, 0x1234}}, .exits = {{0x10119530, 1}}, .verify = at_the_driver});
    cases.push_back({.entry = 0x10118ec0, .registers = with_leftovers({{2, program_toc}, {3, 99}}), .label = "run, the first callee answers zero",
                     .answers = {{0x107474a0, 0}}, .exits = {{0x10119530, 1}}, .verify = at_the_driver});
}

// 0x10118ef0: start-up: the argument text or the pool's empty string, two allocations (each may fail), the cells they fill and the
// answer of the check on the text.
GAME_UNIT_CASES("lifecycle_start") {
    const auto buffer = scenario.toc(-0x7410), config = scenario.toc(-0x7ac8), hall = scenario.toc(-0x7414), started = scenario.toc(-0x7418),
               flag = scenario.toc(-0x741c);
    const auto objects = std::array<std::uint32_t, 2>{scratch_base + 0x100, scratch_base + 0x200};
    const auto push = [&](const std::string& label, std::uint32_t arguments, std::uint32_t first, std::uint32_t second, std::uint32_t first_byte,
                          std::uint32_t text_check, bool buffer_is_null = false) {
        std::vector<Write> memory{w8(buffer, first_byte), w8(flag, 1), w8(started, 0), w32(config, 0xdeadbeef), w32(hall, 0xdeadbeef)};
        if (buffer_is_null) memory.push_back(w8(buffer, 0));
        const auto expected_flag = first_byte != 0 && text_check == 0 ? 0u : 1u;
        cases.push_back({.entry = 0x10118ef0, .registers = with_leftovers({{2, program_toc}, {3, arguments}}), .memory = std::move(memory), .label = "start " + label,
                         .answers = {{0x1077dbf0, 0}, {0x10739640, 0}, {0x10773520, first}, {0x10773520, second}, {0x1013f030, 0}, {0x10140730, 0}, {0x1077dda0, text_check}},
                         .verify = [=](State& s) {
                             return reg3(s) == 1 && s.memory.read<4>(config) == first && s.memory.read<4>(hall) == second && s.memory.read<1>(started) == 1 &&
                                    s.memory.read<1>(flag) == expected_flag;
                         }});
    };
    push("no argument, both objects, empty buffer", 0, objects[0], objects[1], 0, 1);
    push("an argument, both objects, text accepted", scratch_base + 0x400, objects[0], objects[1], 'x', 1);
    push("an argument, both objects, text refused", scratch_base + 0x400, objects[0], objects[1], 'x', 0);
    push("an argument, text refused with the high bits set", scratch_base + 0x400, objects[0], objects[1], 'x', 0x100);
    push("the configuration object is not built", 0, 0, objects[1], 0, 1);
    push("the hall of fame is not built", 0, objects[0], 0, 'y', 1);
    push("neither is built, text refused", scratch_base + 0x400, 0, 0, 'z', 0);
    push("a buffer byte of 0x80 (a negative byte is text)", 0, objects[0], objects[1], 0x80, 0);
}

// 0x10118fe0: shut-down: the hall of fame is freed when its cell is set, the configuration destroyed, both cleared.
GAME_UNIT_CASES("lifecycle_end") {
    const auto config = scenario.toc(-0x7ac8), hall = scenario.toc(-0x7414), started = scenario.toc(-0x7418);
    for (const auto hall_value : {0u, scratch_base + 0x300})
        for (const auto config_value : {0u, scratch_base + 0x500})
            cases.push_back({.entry = 0x10118fe0, .registers = with_leftovers({{2, program_toc}, {3, 1}}),
                             .memory = {w32(config, config_value), w32(hall, hall_value), w8(started, 1)},
                             .label = std::string("end, hall of fame ") + (hall_value ? "set" : "empty") + ", configuration " + (config_value ? "set" : "empty"),
                             .answers = {{0x1034dea0, 0}, {0x107735a0, 0}, {0x1013f4d0, 0}},
                             .verify = [=](State& s) { return s.memory.read<4>(config) == 0 && s.memory.read<4>(hall) == 0 && s.memory.read<1>(started) == 0; }});
}

// 0x10119e90: the pooled generator's draw. The pool's cursor and salt are the career's own unless a case moves them; the refill is
// answered (its answer's low halfword becomes the salt).
GAME_UNIT_CASES("lifecycle_draw") {
    const auto cursor_cell = scenario.toc(-0x7b84), salt_cell = scenario.toc(-0x7b90);
    const auto end = scenario.global(-0x7b88), start = scenario.toc(-0x7b8c);
    const auto here = scenario.r32(cursor_cell);
    struct Draw { std::int32_t limit; std::uint32_t cursor = 0 /* 0: the career's */, salt = 0xffffffffu /* none */; std::vector<std::uint32_t> reseeds = {0x12345}; };
    const auto push = [&](const std::string& label, const Draw& draw) {
        std::vector<Write> memory;
        if (draw.cursor) memory.push_back(w32(cursor_cell, draw.cursor));
        if (draw.salt != 0xffffffffu) memory.push_back(w32(salt_cell, draw.salt));
        std::vector<std::pair<std::uint32_t, std::uint32_t>> answers;
        for (const auto value : draw.reseeds) answers.emplace_back(0x1077b770, value);
        const bool small = draw.limit >= -0xffff && draw.limit <= 0xffff;
        std::function<bool(State&)> verify = nullptr;
        // The small arm's expectation, from the final cursor and salt: the remainder of the sample the draw used.
        if (small && draw.limit != 0)
            verify = [=](State& s) {
                const auto at = std::uint32_t(s.memory.read<4>(cursor_cell));
                return reg3(s) == std::uint32_t(remainder_of(std::uint32_t(s.memory.read<2>(at)) + std::uint32_t(s.memory.read<4>(salt_cell)), draw.limit));
            };
        else if (draw.limit == 0)
            verify = [](State& s) { return reg3(s) == 0; };
        else if (draw.limit > 0)
            verify = [=](State& s) { return std::int32_t(reg3(s)) <= draw.limit - 1; };
        // The prologue's bytes the import glue reads (the stack contract): the caller's r23-r31 (distinct values here), the link register in the
        // caller's frame and the back chain, whatever path the draw takes.
        const auto sp0 = scenario.sp();
        auto registers = with_leftovers({{2, program_toc}, {3, std::uint32_t(draw.limit)}});
        for (unsigned n = 23; n <= 31; ++n) registers.emplace_back(n, 0x0a1b2c00u + n);
        auto frame_verify = [=, inner = std::move(verify)](State& s) {
            if (inner && !inner(s)) return false;
            for (unsigned n = 23; n <= 31; ++n)
                if (s.memory.read<4>(sp0 - 0x24 + 4 * (n - 23)) != 0x0a1b2c00u + n) return false;
            return s.memory.read<4>(sp0 - 0x80) == sp0 && s.memory.read<4>(sp0 + 8) == std::uint32_t(s.r<4>(guest::reg::lr));
        };
        cases.push_back({.entry = 0x10119e90, .registers = std::move(registers), .memory = std::move(memory),
                         .label = "draw " + label + " limit " + hex(std::uint32_t(draw.limit)), .answers = std::move(answers), .verify = std::move(frame_verify), .clear_fpscr = !small});
    };
    for (const std::int32_t limit : {0, 1, -1, 2, 3, 7, 20, 100, 0x7fff, 0x8000, 0xfffe, 0xffff, -2, -100, -0xfffe, -0xffff})
        push("small", {limit});
    for (const std::int32_t limit : {0x10000, 0x10001, -0x10000, -0x10001, 0x12345, 0x20000, -0x20000, 100000, -100000, 1000000, 0x1000000, 0x7fffffff, -0x7fffffff,
                                      std::int32_t(0x80000000u), 429496729, 429496730, 429496731, -429496730, 214748365, 1717993472, -1717993472, 0x19999999, 0x66666666, 0xfffff, 0x3fffffff})
        push("large", {limit});
    // The salt and the sample under the cursor: large and small salts, a salt with the high bit set (a negative sum).
    for (const std::uint32_t salt : {0u, 1u, 0xfffeu, 0xffffu, 0x10000u, 0x7fffffffu, 0xfffffff0u, 0x80000000u})
        for (const std::int32_t limit : {7, -7, 0x20000, -0x20000, 1717993472})
            push("salt " + hex(salt), {limit, 0, salt});
    // Refills: the cursor on the last sample (the advance wraps, the salt comes from the answer), one sample before it (the second
    // draw of a large limit wraps) and on the first.
    for (const std::int32_t limit : {7, -7, 0x20000, -0x20000, 1717993472, 429496730})
        for (const std::uint32_t reseed : {0u, 0x1234u, 0xabcdffffu, 0xffffffffu}) {
            push("wrap, reseed " + hex(reseed), {limit, end, 0xffffffffu, {reseed, reseed}});
            push("one before the end, reseed " + hex(reseed), {limit, end - 2, 0xffffffffu, {reseed, reseed}});
        }
    push("the first sample", {7, start});
    push("past the end by a byte (an odd cursor)", {0x20000, end - 1, 0xffffffffu, {5, 6}});
    push("the cursor here", {0x20000, here});
}

namespace {
// The date struct: signed day, unsigned year, one byte.
struct DateAt { std::uint32_t at; };
std::vector<Write> put_date(std::uint32_t at, std::int32_t day, std::uint32_t year, std::uint32_t extra = 0) {
    return {w16(at, std::uint32_t(day)), w16(at + 2, year), w8(at + 4, extra)};
}
}

// 0x10119070: the day loop. The date moves on once per three passes: a poke on the date routine writes the date its result buffer
// holds (the original's frame is the case's stack pointer less 0xc0). Every other generated callee is answered; the rewritten ones
// of the unit (notify, schedule, ranking history) run for real on the original's generated bodies and the C++.
GAME_UNIT_CASES("lifecycle_days") {
    const auto date = scenario.toc(-0x7b80), target = scenario.toc(-0x7a9c), second = scenario.toc(-0x79e8), flag22 = scenario.toc(-0x7a68),
               flag23 = scenario.toc(-0x7430), phase = scenario.toc(-0x79ec), state_byte = scenario.toc(-0x7990), next_date = scenario.toc(-0x7434),
               next_state = scenario.toc(-0x7438), people_count = scenario.toc(-0x7be4);
    const auto year = scenario.u16(date + 2);
    const auto frame = scenario.sp() - 0xc0;
    const auto people_count_value = people_count;
    const auto answers = std::vector<std::pair<std::uint32_t, std::uint32_t>>{
        {0x102d5b30, 0}, {0x10488590, 0}, {0x10773520, scratch_base + 0x1000}, {0x101cb060, 0}, {0x101cb9d0, 0}, {0x10489280, 0}, {0x103868c0, 0},
        {0x101cb780, 0}, {0x10079050, 0}, {0x100c6a10, 3}, {0x10433080, 0}, {0x10727890, 0}, {0x10743120, 0}, {0x100df2d0, 0}, {0x10185410, 0},
        {0x104b3b60, 0}, {0x104364e0, 0}, {0x1049d430, 0}, {0x102abbc0, 0}, {0x100fa6e0, 0}, {0x102d15d0, 0}, {0x10196390, 0}, {0x104af1d0, 0},
        {0x10013650, 0}, {0x100edaf0, 0}, {0x1076fe80, 0}, {0x103573c0, 0}, {0x101843d0, 0}, {0x10717890, 0}, {0x10717b20, 0},
        // The schedule's callees (the original's generated body runs it).
        {0x10715880, 0}, {0x107156f0, 0}, {0x10781320, 0}, {0x100df260, 0}, {0x10370db0, 0}, {0x1036ff60, 0}, {0x10011bd0, 0}, {0x10302b20, 0},
        {0x100fcfd0, 0}, {0x103861e0, 0}, {0x10459db0, 0},
    };
    struct Day {
        std::int32_t target_day_delta = 1;       // the target relative to today (0: reached at once)
        std::uint32_t phase = 0;
        std::uint32_t flag22 = 0, flag23 = 0, state = 0;
        std::int32_t second_delta = 100;         // the milestone date relative to the date after the day
        std::int32_t buffer_delta = 1;           // the date the date routine's result holds, relative to today
        std::int32_t later_delta = 1;            // the 25-day date, relative to today
        std::uint32_t objects = 0xffffffffu;     // the allocation's answer (default: scratch)
        std::uint32_t people = 0xffffffffu;      // 0xffffffff: the career's count
        std::int32_t target_years = 0, buffer_years = 0;  // the target's year and the date routine's year, relative to this year
        std::int32_t now = 0;                    // today's day, relative to the snapshot's
        bool saved_registers = false;            // check the r15, r17 and r19 the schedule's prologue left on the stack (the stack contract)
        bool national_real = false;              // NATIONAL_TEAMS' 0x102abbc0 runs for real: it reads the stale bytes 0x10131070 leaves
    };
    const auto push = [&](const std::string& label, const Day& d) {
        std::vector<Write> memory;
        const std::int32_t day = std::int16_t(scenario.u16(date)) + d.now;
        append(memory, put_date(date, day, year));
        append(memory, put_date(target, day + d.target_day_delta, year + d.target_years));
        append(memory, put_date(second, day + d.buffer_delta + d.second_delta, year));
        memory.push_back(w8(phase, d.phase));
        memory.push_back(w8(flag22, d.flag22));
        memory.push_back(w8(flag23, d.flag23));
        memory.push_back(w8(state_byte, d.state));
        if (d.people != 0xffffffffu) memory.push_back(w32(people_count, d.people));
        auto script = answers;
        if (d.national_real) std::erase_if(script, [](const auto& answer) { return answer.first == 0x102abbc0 || answer.first == 0x107156f0; });
        if (d.objects != 0xffffffffu)
            for (auto& answer : script) if (answer.first == 0x10773520) answer.second = d.objects;
        std::vector<Case::Poke> pokes;
        // The date after a day (frame + 0x60), the date 25 days on (+ 0x58) and the one after the loop (+ 0x50).
        std::vector<Write> writes = put_date(frame + 0x60, day + d.buffer_delta, year + d.buffer_years, 3);
        append(writes, put_date(frame + 0x58, day + d.later_delta, year, 4));
        append(writes, put_date(frame + 0x50, day + 10, year, 5));
        pokes.push_back({0x10717890, writes});
        pokes.push_back({0x10717b20, writes});
        // The import glue (answered) would store the caller's TOC at +0x14 of its caller's frame at every call (the notification's and the
        // schedule's frames, which the schedule's own saves overwrite between passes), where `lwz r2,0x14(r1)` reads it.
        pokes.push_back({0x10781320, {w32(frame - 0x50 + 0x14, program_toc), w32(frame - 0x180 + 0x14, program_toc)}});
        cases.push_back({.entry = 0x10119070, .registers = with_leftovers({{2, program_toc}}), .memory = std::move(memory), .label = "days " + label,
                         .answers = std::move(script), .pokes = std::move(pokes),
                         .verify = [=](State& s) {
                             if (s.memory.read<1>(next_state) != 2 || s.memory.read<2>(next_date) != std::uint32_t((day + 10) & 0xffff) || s.memory.read<2>(next_date + 2) != year ||
                                 s.memory.read<1>(next_date + 4) != 5)
                                 return false;
                             if (!d.saved_registers) return true;
                             // NATIONAL_TEAMS reads three stale bytes beside the dates it makes: they are the words 0x10131070's prologue saved of the
                             // day loop's r15 (the people counted), r17 (the progress step, one after the first human pass) and r19 (the year).
                             const auto count = std::int32_t(s.memory.read<4>(people_count_value));
                             return s.memory.read<4>(frame - 0x44) == std::uint32_t(count > 0 ? count : 0) && s.memory.read<4>(frame - 0x3c) == 1 &&
                                    s.memory.read<4>(frame - 0x34) == year;
                         }});
    };
    push("the target reached at once", {.target_day_delta = 0});

    push("the target in the next year (the days to go count 365 a year)", {.phase = 2, .target_years = 1, .buffer_years = 1});
    push("the target two years on, the date reaching it", {.target_day_delta = -5, .phase = 2, .target_years = 2, .buffer_years = 2});
    push("the target a year before", {.target_years = -1});
    push("the target in the same year, an earlier day", {.target_day_delta = -1});
    push("the target an earlier day of the next year (days to go 65)", {.target_day_delta = -300, .phase = 2, .buffer_delta = -300, .target_years = 1, .buffer_years = 1});
    push("the target already passed", {.target_day_delta = -3});
    push("a day: three passes, the human pass in the third", {.phase = 0});
    push("a day from phase 1", {.phase = 1});
    push("a day from phase 2: the human pass first", {.phase = 2, .saved_registers = true});
    push("a day from phase 2, NATIONAL_TEAMS runs for real (it reads the schedule's saved registers)", {.phase = 2, .national_real = true});
    push("a day, the allocation fails", {.objects = 0});
    push("a day, no people", {.phase = 2, .people = 0});
    push("a day, three people", {.phase = 2, .people = 3});
    push("milestone: the flags set, the second date passed", {.flag23 = 1, .second_delta = -1});
    push("milestone: the second date is today's", {.flag23 = 1, .second_delta = 0});
    push("milestone: the flag already raised", {.flag22 = 1, .flag23 = 1, .second_delta = -1});
    push("milestone: the notices off", {.flag23 = 0, .second_delta = -1});
    push("the 25-day date is today's", {.flag23 = 1, .second_delta = 5, .later_delta = 1});
    push("the 25-day date is another day", {.flag23 = 1, .second_delta = 5, .later_delta = 2});
    push("the 25-day date is another year", {.flag23 = 1, .second_delta = 5, .later_delta = 1 + 365});
    push("the date after the day is a later day", {.target_day_delta = 1, .buffer_delta = 5});
    push("the date after the day is before the target", {.target_day_delta = 1, .buffer_delta = 1});
}

// 0x10131070: the daily schedule: 34 rows of 0x4c bytes. A case sets every row's due day away from today's and then chooses rows due
// today (rolled forward, their lists walked) or tomorrow (four services). The date routine is poked to write tomorrow's day into
// each of its result buffers; the date maker 0x107156f0 writes a known date.
GAME_UNIT_CASES("lifecycle_schedule") {
    const auto date = scenario.toc(-0x7b80), rows = scenario.toc(-0x7b44), last = scenario.toc(-0x5500), notice = scenario.toc(-0x745c);
    const std::int32_t day = std::int16_t(scenario.u16(date));
    const auto year = scenario.u16(date + 2);
    const auto frame = scenario.sp() - 0x180;
    const auto competitions = scenario.global(-0x7b5c);
    std::vector<std::uint32_t> items;
    for (unsigned id = 0; id < scenario.global(-0x7b60) && items.size() < 4; ++id)
        if (const auto object = scenario.r32(competitions + 4 * id); object != 0 && scenario.r32(object + 4) != 0 && scenario.u8(object + 0x43) == 2) items.push_back(object);
    constexpr std::uint32_t row_size = 0x4c;
    const auto answers = [](std::vector<std::uint32_t> glue) {
        std::vector<std::pair<std::uint32_t, std::uint32_t>> script{{0x10715880, 0}, {0x10727890, 0}, {0x10743120, 0}, {0x107156f0, 0}, {0x100df260, 0}, {0x10370db0, 0},
                                                                    {0x10773520, scratch_base + 0x2000}, {0x1036ff60, 0}, {0x10011bd0, 0}, {0x10302b20, 0}, {0x100fcfd0, 0},
                                                                    {0x103861e0, 0}, {0x10459db0, 0}, {0x10717890, 0}};
        for (const auto value : glue) script.emplace_back(0x10781320, value);
        script.emplace_back(0x10781320, 0);
        return script;
    };
    struct Rows {
        std::vector<unsigned> today = {}, tomorrow = {};
        unsigned items = 0;                        // items in each of today's rows' lists
        std::vector<std::uint32_t> glue = {};      // the import glue's successive answers (a flag, a flag, the ignored call)
        std::uint32_t notice = 1, holder = 0, holder_byte = 0, year_of_row = 0 /* 0: the year before */;
        bool remembered_date = false;              // the remembered date is today's
        bool statics_ready = true;
        std::int32_t step = 1;
        std::uint32_t people = 0xffffffffu;        // 0xffffffff: the career's count
    };
    const auto push = [&](const std::string& label, const Rows& r) {
        std::vector<Write> memory;
        for (unsigned k = 0; k < 0x22; ++k) {
            const auto row = rows + k * row_size;
            const bool is_today = std::ranges::find(r.today, k) != r.today.end(), is_tomorrow = std::ranges::find(r.tomorrow, k) != r.tomorrow.end();
            memory.push_back(w16(row + 0x16, is_today ? std::uint32_t(day) : is_tomorrow ? std::uint32_t(day + 1) : 0x7ff0u));
            if (!is_today) continue;
            memory.push_back(w32(row, r.holder));
            if (r.holder) memory.push_back(w8(r.holder + 0x120, r.holder_byte));
            memory.push_back(w16(row + 0x38, r.year_of_row ? r.year_of_row : year - 1));
            memory.push_back(w16(row + 0x48, 2000));
            memory.push_back(w8(row + 0x1c, std::uint32_t(r.step)));
            memory.push_back(w16(row + 0x34, 5));
            memory.push_back(w8(row + 0x36, 6));
            memory.push_back(w16(row + 0x3a, 7));
            memory.push_back(w16(row + 0x44, 8));
            memory.push_back(w8(row + 0x46, 9));
            memory.push_back(w16(row + 0x4a, 10));
            memory.push_back(w32(row + 0xc, r.items));
            memory.push_back(w32(row + 0x10, scratch_base + 0x4000 + k * 0x40));
            for (unsigned i = 0; i < r.items; ++i) memory.push_back(w32(scratch_base + 0x4000 + k * 0x40 + 4 * i, items[(i + k) % items.size()]));
        }
        if (r.people != 0xffffffffu) memory.push_back(w32(scenario.toc(-0x7be4), r.people));
        memory.push_back(w8(notice, r.notice));
        memory.push_back(w8(program_toc - 0x3954, r.statics_ready ? 1 : 0));
        append(memory, put_date(last, r.remembered_date ? day : day - 1, year, 0));
        std::vector<Write> writes;
        for (const auto at : {0x58u, 0x40u}) append(writes, put_date(frame + at, day + 1, year, 1));
        // The date maker's two results (+0x50 and +0x48): a known date.
        std::vector<Write> made = put_date(frame + 0x50, 77, 1999, 11);
        append(made, put_date(frame + 0x48, 78, 2001, 12));
        cases.push_back({.entry = 0x10131070, .registers = with_leftovers({{2, program_toc}}), .memory = std::move(memory), .label = "schedule " + label,
                         .answers = answers(r.glue), .pokes = {{0x10717890, writes}, {0x107156f0, made},
                                   // The answered import glue would store the caller's TOC at +0x14 of the frame, where `lwz r2,0x14(r1)` reads it.
                                   {0x10781320, {w32(frame + 0x14, program_toc)}}}});
    };
    if (items.empty()) return;
    push("no row due", {});
    push("no row due, statics not ready", {.statics_ready = false});
    push("tomorrow's row only", {.tomorrow = {5}});
    push("tomorrow's rows with the notice (ten steps)", {.tomorrow = {1, 2, 3}});
    push("a row due today, no items", {.today = {7}});
    push("a row due today, rolled by 1", {.today = {7}, .step = 1});
    push("a row due today, rolled by -3 (a negative step)", {.today = {7}, .step = -3});
    push("a row due today with a holder whose byte is set", {.today = {7}, .holder = scratch_base + 0x3000, .holder_byte = 1});
    push("a row due today with a holder whose byte is clear (no roll)", {.today = {7}, .holder = scratch_base + 0x3000, .holder_byte = 0});
    push("a row due today in this year (no roll)", {.today = {7}, .year_of_row = year});
    push("the fourth row due today (people's byte cleared)", {.today = {3}});
    push("the fourth row due today, no people", {.today = {3}, .people = 0});
    push("the fourth row due today, one person", {.today = {3}, .people = 1});
    push("the fourth row due today, a negative count", {.today = {3}, .people = 0xfffffffeu});
    push("one item, accepted by both questions", {.today = {2}, .items = 1, .glue = {1, 0, 0}});
    push("one item, remembered date today's", {.today = {2}, .items = 1, .glue = {1, 0, 0}, .remembered_date = true});
    push("one item, first question no", {.today = {2}, .items = 1, .glue = {0}});
    push("one item, second question yes", {.today = {2}, .items = 1, .glue = {1, 1}});
    push("one item, first answer with a clear low byte", {.today = {2}, .items = 1, .glue = {0x100}});
    push("one item, second answer with a clear low byte", {.today = {2}, .items = 1, .glue = {0x101, 0x100, 0}});
    push("three items, mixed answers", {.today = {2}, .items = 3, .glue = {1, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0}});
    push("two rows with items", {.today = {2, 4}, .items = 2, .glue = {1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0}});
    push("today's and tomorrow's rows", {.today = {1, 8}, .tomorrow = {3, 9}, .items = 1, .glue = {1, 0, 0, 1, 0, 0}});
    push("ten steps due: the notice shown", {.today = {0, 1, 2, 3, 4}, .items = 1, .glue = {1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0}});
    push("ten steps due, the notice byte clear", {.today = {0, 1, 2, 3, 4}, .items = 1, .notice = 0});
    push("nine steps due (four today's and a tomorrow's: 8 + 4 = 12)", {.today = {0, 1, 2}, .tomorrow = {5}});
    push("every row due today", {.today = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33}});
    push("every row due tomorrow", {.tomorrow = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33}});
}
}
