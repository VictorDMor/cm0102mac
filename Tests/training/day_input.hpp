#pragma once
#include "fixture.hpp"
#include "grid_setup.hpp"

namespace cm::checks::training {
inline constexpr Word intensity_query = 0x103d60d0, magnitude = 0x10775540, employed = 0x10082f90, review = 0x1037fa80,
                      publish = 0x100eb270;
inline constexpr Word week_cell = task + 0x67b8, daily_changes = stack - 0x140 + 0x58,
                      daily_rows = stack - 0x140 + 0x3c;
inline constexpr Word file_contract = fixture + 0x17100;
struct DailyPlan {
    int weeks = 1, forced = 0, skill = 5, level = 0, effort = 15, coaching = 100, lower = -5, upper = 5;
    int affiliation = 0, group_types = 3, flags = 0;
    int row_count = 0, progress = 1, proficiency = 10, aptitude = 11, attitude = 8, injury_stage = 0, review_value = 4;
    bool job = false, blocked = false, disabled = false, null_schedule = false, per_draw = false;
    Word seed = 3, bias = 0, missing = 0;
    Word operator()(State& state, Word target, unsigned n) const {
        guest::Cpu c(state);
        const Word back = c.lr();
        switch (target) {
        case fill:
            require(c.r(3) == daily_changes && c.r(4) == 0 && c.r(5) == 5, "daily scratch");
            for (unsigned i = 0; i < 5; ++i) c.put8(c.r(3) + i, 0);
            return daily_changes;
        case schedule_entry:
            require(c.r(4) == staff && c.r(3) == task, "daily selection");
            return null_schedule ? 0 : schedule_at;
        case contract_entry:
            require(c.r(4) == staff && c.r(3) == fixture + 0x740, "club contract");
            if (back == missing) return 0;
            return affiliation ? contract : 0;
        case manager_entry:
            require(c.r(4) == coach && c.r(3) == task && c.r(5) < 10, "daily personal choice");
            return schedule_at + 152 * c.r(5);
        case load:
            return 36;
        case injury:
            require(c.r(4) == staff && c.r(3) == fixture + 0x700, "daily injury");
            return 0;
        case find_entry:
            require(c.r(3) == task && c.r(4) == staff && c.r(5) == daily_rows, "daily positions");
            if (row_count > 0) c.put32(c.r(5), table);
            return Word(row_count);
        case direction_entry:
            require(c.r(4) >= table && c.r(5) == 0, "daily retraining");
            c.put8(c.r(4) + 7, 0xf9);
            return 11;
        case intensity_query:
            require(c.r(3) == schedule_at && c.r(4) < 5, "schedule intensity");
            return 0xab120000u | std::uint8_t(effort);
        case coaching_entry:
            require(c.r(3) == task && c.r(5) < 5, "daily coaching");
            return 0x80000000u | std::uint16_t(coaching);
        case 0x103d5d10:
            require(c.r(3) == task && c.r(4) == staff && c.r(5) < 5, "daily boundaries");
            c.put8(c.r(7), lower);
            c.put8(c.r(6), upper);
            return Word(-3);
        case magnitude: {
            const auto value = std::int32_t(c.r(3));
            require(value >= -128 && value <= 127, "signed byte before abs");
            return Word(value < 0 ? -value : value);
        }
        case refill:
            return per_draw ? (n * 15485863u + seed) : bias;
        case employed:
            require(c.r(3) == fixture + 0x740 && c.r(4) == staff && c.r(5) == club, "daily employer");
            return job ? file_contract : 0;
        case suitability_entry:
            return 0xafc00000u | std::uint8_t(aptitude);
        case stage_entry:
            return Word(injury_stage);
        case review:
            require(c.r(3) == file_contract && c.r(4) == 0x8000 && !c.r(5), "contract review flag");
            c.put32(file_contract + 0x50, 0x8000);
            return 0;
        case publish:
            require(c.r(3) == staff, "review update");
            return 1;
        case apply_entry:
            require(c.r(5) == daily_changes && c.r(4) == staff && c.r(3) == task, "apply daily attributes");
            for (unsigned i = 0; i < 5; ++i) c.put8(out + i, c.u8(c.r(5) + i));
            return 0x407;
        case prune_entry:
            require(c.r(3) == task, "prune owner");
            return 0x431;
        case 0x10739890:
        case 0x10768810:
        case 0x1077b720:
        case 0x10769b60:
            return reply(state, target, n);
        default:
            throw std::logic_error("unexpected daily call " + hex_address(target));
        }
    }

    auto input() const {
        auto s = position_table(daily, row_count, 4);
        guest::Cpu c(*s);
        s->budget = 3'000'000;
        draw_input(c, bias, 0);
        c.set({{4, staff}, {5, 0xabcd0000 | std::uint16_t(forced)}});
        c.put32(staff + 0x24, club);
        c.put32(daily_rows, 0xa5c0ffee);
        c.put8(staff + 0x67, attitude);
        c.put8(player + 0xf, skill);
        c.put32(out, 0xddeeccbb);
        c.put8(out + 4, 0x99);
        c.put16(week_cell, 5);
        c.put16(selection + 2, 5 - weeks);
        const auto nibble = std::uint8_t(level) & 15;
        c.put8(selection + 4, nibble * 17);
        c.put8(selection + 5, nibble * 17);
        c.put8(selection + 6, (nibble << 4) | (flags & 15));
        if (affiliation == 1) c.put32(club + 0x90, 0);
        if (affiliation == 2) c.put32(coach, 73);
        if (disabled) c.put32(fixture + 8, 0);
        c.put32(file_contract + 0x50, blocked ? 0x8000 : 0);
        c.put8(file_contract + 0x4c, review_value);
        for (Word i = 0; i < 10; ++i)
            c.put8(schedule_at + 152 * i + 0x15, i == 4 || i == 9   ? group_types & 1 ? 6 : 2
                                                 : i == 3 || i == 7 ? group_types & 2 ? 1 : 3
                                                                    : 0);
        for (int i = 0; i < row_count; ++i) {
            c.put32(table + i * 8, staff_id);
            c.put16(table + i * 8 + 4, 1 << unsigned(i % 7));
            c.put8(table + i * 8 + 6, proficiency);
            c.put8(table + i * 8 + 7, progress);
        }
        c.put32(pool_end, draw_table + (per_draw ? 0 : 128));
        for (unsigned i = 0; i <= 64; ++i)
            c.put16(draw_table + 2 * i, per_draw ? (seed * 31 + i * 7919) & 65535 : seed);
        return s;
    }
};
} // namespace cm::checks::training
