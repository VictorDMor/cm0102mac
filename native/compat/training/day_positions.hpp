#pragma once
#include "day_context.hpp"
#include "day_draw.hpp"
#include "engine/training/position_update.hpp"
#include "press_news_adapter.hpp"
#include "staff_contracts_adapter.hpp"

namespace cm::aot::training::detail {
class PositionWeek final : public DayDraw {
    Position row;
    Person person;
    Manager training;
    std::int16_t forced;
    Word prune;

    void lose(int progress) {
        const auto magnitude = absolute(progress, 0x103d1f14);
        cpu.set(21, magnitude);
        call.record(magnitude);
        const auto result = roll<22>(std::int32_t(magnitude), 0x103d1f44);
        cpu.compare(0, result, 5);
        if (result >= 5) return;
        cpu.set(3, cpu.u8(row.address + 6));
        cpu.set(0, cpu.r(3) - 2);
        cpu.put8(row.address + 6, cpu.r(0));
        const auto value = cpu.i8(row.address + 6);
        cpu.set(0, Word(value));
        cpu.compare(0, value, 1);
        if (!rules::forget_position(value)) return;
        cpu.set({{0, 0}, {3, 1}});
        cpu.put8(row.address + 7, 0);
        cpu.set(0, 1);
        cpu.put8(prune, 1);
        cpu.put8(row.address + 6, 1);
    }

    void gain() {
        const auto limit = row.progress(cpu);
        cpu.set(21, Word(limit));
        call.record(cpu.r(21));
        const auto result = roll<22>(limit, 0x103d18b4);
        cpu.compare(0, result, 5);
        if (result >= 5) return;
        cpu.set(4, cpu.u8(row.address + 6));
        cpu.set({{3, 20}, {0, cpu.r(4) + 2}});
        cpu.put8(row.address + 6, cpu.r(0));
        // The signed, wrapped byte is fetched again before the ceiling.
        const auto value = cpu.i8(row.address + 6);
        cpu.set(0, Word(value));
        cpu.compare(0, value, 20);
        cpu.set(3, Word(rules::gained_proficiency(value)));
        cpu.put8(row.address + 6, cpu.r(3));
    }

    void review(Word contract) {
        cpu.set({{3, contract}, {4, rules::review_condition}, {5, 0}});
        call.owned<try_modern_staff_contracts>(0x1037fa80, 0x103d1eb8);
        const auto previous = cpu.u8(contract + 0x4c);
        const auto change = std::int8_t(previous) - 5;
        cpu.set({{4, previous}, {3, Word(std::int8_t(previous))}});
        cpu.compare(0, change, change > 100 ? 100 : -100);
        const auto value = rules::review_adjustment(std::int8_t(previous));
        cpu.set(0, value == change ? previous - 5u : Word(value));
        cpu.put8(contract + 0x4c, std::uint8_t(value));
        cpu.set(3, person.address);
        call.owned<try_modern_press_news>(0x100eb270, 0x103d1efc);
    }

public:
    PositionWeek(Call& call, Position row, Person person, Manager training, std::int16_t forced, Word prune)
        : DayDraw(call), row(row), person(person), training(training), forced(forced), prune(prune) {}

    Word aptitude() {
        cpu.set(5, Word(row.requested(cpu)));
        cpu.set({{3, training.address}, {4, person.address}});
        call.manager(0x103d55a0, 0x103d1a30);
        return cpu.r(3);
    }
    std::int8_t progress() {
        const auto value = row.progress(cpu);
        cpu.set({{21, cpu.r(3)}, {0, Word(value)}});
        cpu.compare(0, value, 50);
        return value;
    }
    bool difficult(std::int8_t value) {
        const auto bound = 100 - value;
        cpu.s.wr<1>(guest::reg::xer_ca, value <= 100);
        cpu.set(22, Word(bound));
        cpu.compare(0, bound, 0);
        const auto result = roll<23>(bound, 0x103d1a78);
        cpu.compare(0, result, 10);
        return result < 10;
    }
    bool low_aptitude(std::int8_t value) {
        cpu.set({{0, Word(value)}, {21, Word(value)}});
        cpu.compare(0, value, 12);
        call.record(Word(value));
        const auto result = roll<22>(value, 0x103d1be4);
        cpu.compare(0, result, 2);
        return result < 2;
    }
    std::int8_t trait() {
        const auto raw = cpu.u8(person.address + 0x67);
        const auto value = std::int8_t(raw);
        cpu.set({{3, raw}, {0, Word(value)}});
        cpu.compare(0, value, 15);
        return value;
    }
    bool unwilling(std::int8_t value) {
        cpu.set(21, Word(value));
        call.record(cpu.r(21));
        const auto result = roll<22>(value, 0x103d1d54);
        cpu.compare(0, result, 10);
        return result < 10;
    }
    bool fit() {
        cpu.set(3, cpu.toc(slot::injuries));
        cpu.set(3, cpu.u32(cpu.r(3)));
        cpu.compare_logical(0, cpu.r(3), 0);
        if (!cpu.r(3)) return false;
        cpu.set(4, person.address);
        call.owned<try_modern_injury_unit>(0x10187680, 0x103d1e9c);
        cpu.set(0, Word(std::int8_t(cpu.r(3))));
        call.record(cpu.r(0));
        return !cpu.r(0);
    }

    // A matching forced position enters the positive path regardless
    // of the current direction. Other rows retain their ordinary update.
    Word run(Word contract) {
        cpu.set(0, Word(forced));
        call.record(cpu.r(0));
        bool selected = false;
        if (forced) {
            const auto mask = row.requested(cpu);
            cpu.set(3, Word(mask));
            cpu.compare(0, mask, forced);
            selected = mask == forced;
        }
        if (!selected) {
            const auto value = row.progress(cpu);
            cpu.set({{3, std::uint8_t(value)}, {0, Word(value)}});
            call.record(cpu.r(0));
            if (value < 0) lose(value);
            if (value <= 0) return contract;
        }
        gain();
        cpu.compare_logical(0, contract, 0);
        if (!contract) return 0;
        const auto flag = cpu.u32(contract + 0x50) & rules::review_condition;
        cpu.set(0, flag);
        call.record(flag);
        if (flag || !rules::should_review(*this)) return contract;
        review(contract);
        return 0;
    }
};

inline void Day::update_positions() {
    c.set(0, Word(forced));
    call.record(c.r(0));
    if (forced) {
        constexpr auto passes = rules::Weeks::forced_positions;
        c.set(0, passes);
        c.put16(local(elapsed), passes);
    }
    const auto pending = c.u16(local(elapsed));
    c.set(0, pending);
    call.record(pending);
    Word contract = 0;
    if (pending) {
        c.set(3, c.toc(slot::contracts));
        c.set(4, person.address);
        c.set(5, person.employer(c));
        c.set(3, c.u32(c.r(3)));
        call.owned<try_modern_contract_manager>(0x10082f90, 0x103d1840);
        contract = c.r(3);
        c.set(18, contract);
    }
    // Read even when find_positions left the old stack cell untouched.
    const auto first = saved(rows);
    c.set({{19, first}, {13, 0}});
    const auto weeks = c.u16(local(elapsed));
    c.set(20, weeks);
    for (Word i = 0;; ++i) {
        const auto size = std::int32_t(saved(count));
        const auto index = std::int8_t(i);
        c.set({{0, Word(size)}, {3, Word(index)}});
        c.compare(0, index, size);
        if (index >= size) break;
        if (index == -128) [[unlikely]]
            c.s.step(0x103d1854);
        const Position row{first + Position::size * i};
        PositionWeek update(call, row, person, training, forced, local(prune));
        for (Word j = 0;; ++j) {
            c.set({{14, j}, {0, j}});
            c.compare_logical(0, j, weeks);
            if (j == weeks) break;
            contract = update.run(contract);
            c.set(18, contract);
        }
        c.set({{13, i + 1}, {19, row.address + Position::size}});
    }
}
} // namespace cm::aot::training::detail
