#pragma once
#include "day_context.hpp"
#include "day_draw.hpp"
#include "engine/training/adjustments.hpp"

namespace cm::aot::training::detail {
class LevelTrials : public DayDraw {
    Word lower, upper;

    bool change(int level, Word back, Word refill) {
        const auto distance = absolute(level, back);
        const auto limit = rules::change_bound(distance);
        cpu.set({{0, distance + 7}, {20, limit}});
        call.record(limit);
        const auto result = roll<22>(std::int32_t(limit), refill);
        cpu.compare(0, result, 10);
        return result < 10;
    }

public:
    LevelTrials(Call& call, Word lower, Word upper) : DayDraw(call), lower(lower), upper(upper) {}
    bool improving(int limit) {
        cpu.set(25, Word(limit));
        cpu.s.wr<1>(guest::reg::xer_ca, 1);
        cpu.compare(0, limit, 0);
        const auto result = roll<22>(limit, 0x103d123c);
        cpu.compare(0, result, 20);
        return result < 20;
    }
    bool below_ceiling(int level) {
        const auto ceiling = cpu.i8(upper);
        cpu.set(0, Word(ceiling));
        cpu.compare(0, level, ceiling);
        return level < ceiling;
    }
    bool improve(int level) { return change(level, 0x103d1384, 0x103d13b8); }
    bool declining(int limit) {
        cpu.compare(0, limit - 60, 110);
        cpu.set(22, Word(limit));
        cpu.s.wr<1>(guest::reg::xer_ca, 0);
        call.record(Word(limit));
        const auto result = roll<22>(limit, 0x103d1530);
        cpu.compare(0, result, 20);
        if (result < 20) cpu.compare(0, std::int32_t(cpu.r(20)), -7);
        return result < 20;
    }
    bool above_floor(int level) {
        const auto floor = cpu.i8(lower);
        cpu.set(0, Word(floor));
        cpu.compare(0, level, floor);
        return level > floor;
    }
    bool decline(int level) { return change(level, 0x103d1680, 0x103d16b4); }
};

inline int Day::load_for(unsigned area) {
    c.set(3, saved(schedule));
    c.set(4, area);
    call.external(0x103d60d0, 0x103d0fcc);
    const auto intensity = std::int8_t(c.r(3));
    c.set(4, Word(intensity));
    c.set(3, c.toc(slot::contracts));
    const auto load = rules::training_load(intensity);
    c.set(0, Word(load));
    c.set(3, c.u32(c.r(3)));
    c.set({{4, person.address}, {20, Word(load)}});
    call.owned<try_modern_contract_manager>(0x10082f20, 0x103d0fec);
    contract_club(c.r(3), 4);
    c.set({{3, training.address}, {5, area}});
    call.manager(0x103d4e40, 0x103d1024);
    c.set(3, Word(std::int16_t(c.r(3))));

    // Normally (rating - 100) / 5. The multiplier is a live stack word.
    const auto product = Call::high(saved(reciprocal), c.r(3) - 100);
    call.carry(product, 1);
    const auto adjustment = std::int16_t((std::int32_t(product) >> 1) + int(product >> 31));
    const auto combined = load + adjustment;
    const auto value = rules::effective_load(load, adjustment);
    c.set({{20, Word(combined)}, {0, Word(std::int16_t(combined))}});
    call.record(c.r(0));
    if (std::int16_t(combined) >= 0) c.compare(0, std::int16_t(combined), 200);
    c.set({{23, Word(value)},
           {3, training.address},
           {4, person.address},
           {5, area},
           {8, Word(value)},
           {6, local(upper)},
           {7, local(lower)}});
    call.manager(0x103d5d10, 0x103d108c);
    return value;
}

inline std::int8_t Day::existing(unsigned area) {
    c.set(0, area);
    call.record(area);
    if (area) c.compare(0, area, area);
    load_row();
    const auto packed = c.u8(c.r(3) + 4 + area / 2);
    const bool high = area % 2 == 0;
    const auto level = rules::change(packed, high);
    call.carry((Word(packed) << (high ? 24 : 28)) & 0xf8000000u, 28);
    c.set(0, Word(level));
    return level;
}

inline bool Day::participate(unsigned area, std::int8_t keeper) {
    const auto limit = rules::participation(keeper, area);
    if (!limit) return true;
    c.compare(0, area, 4);
    call.advance<30>(limit == 2 ? 0x103d1180 : 0x103d11d0);
    c.set(3, c.u32(c.r(30)));
    c.set(0, c.u32(c.r(27)));
    const auto sum = c.u16(c.r(3)) + c.r(0);
    const auto value = engine::random::bounded(sum, limit);
    c.set({{3, sum >> 31}, {0, Word(value)}});
    call.record(c.r(0));
    return value == 0;
}

inline void Day::update_attributes() {
    c.set(3, 0x66660000);
    const auto weeks = c.u16(local(elapsed));
    c.set({{13, weeks}, {0, 0x66666667}, {24, local(changes)}});
    c.put32(local(reciprocal), 0x66666667);
    LevelTrials trials(call, local(lower), local(upper));
    for (Word area = 0;; ++area) {
        c.set({{14, area}, {0, area}});
        c.compare(0, area, rules::adjustment_count);
        if (area == rules::adjustment_count) break;
        const auto load = load_for(area);
        const auto baseline = existing(area);
        c.set({{19, Word(baseline)}, {31, area}});
        const auto cell = local(changes) + area;
        for (Word i = 0;; ++i) {
            c.set({{21, i}, {0, i}});
            c.compare_logical(0, i, weeks);
            if (i == weeks) break;
            c.set(3, person.player(c));
            c.set(4, c.u8(cell));
            const auto keeper = Player{c.r(3)}.goalkeeping(c);
            const auto level = std::int8_t(Word(baseline) + c.r(4));
            c.set({{3, Word(baseline) + c.r(4)}, {0, Word(keeper)}, {20, Word(level)}});
            c.compare(0, keeper, 18);
            if (!participate(area, keeper)) continue;
            c.compare(0, load, 100);
            const auto change = rules::WeeklyChange{load, level}.evaluate(trials);
            if (change) {
                c.set(3, c.u8(cell));
                c.set(0, c.r(3) + Word(change));
                c.put8(cell, c.r(0));
            }
        }
    }
}
} // namespace cm::aot::training::detail
