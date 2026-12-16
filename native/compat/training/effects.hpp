#pragma once
#include "positions.hpp"
#include "engine/training/effects.hpp"

namespace cm::aot::training {

// Every group applies to specific attributes, in the original store order.
// The intermediate sums also survive in argument registers at the call to
// find_positions. Preserve them even when a rating saturates.
class PlayerEffects {
    Call& call;
    guest::Cpu& c;
    Player player;
    Word assignment, input;

    template <unsigned Sum, unsigned Value> void alter(Word field, rules::Scale kind, int levels) {
        const auto previous = c.i8(player.address + field);
        const auto scale = rules::scale(kind);
        const auto sum = previous + levels * scale.multiplier;
        c.set(Sum, Word(sum));
        c.compare(0, sum, sum < scale.minimum ? scale.minimum : scale.maximum);
        const auto result = scale.apply(previous, levels);
        c.set(Value, Word(result));
        c.put8(player.address + field, Word(result));
    }

    void change_attributes(rules::Area area, int levels) {
        using enum rules::Scale;
        using enum rules::Area;
        const auto scaled = Word(levels * rules::scale(underlying).multiplier);
        switch (area) {
        case skill:
            alter<8, 0>(0x22, rating, levels);
            c.set(0, scaled);
            alter<9, 8>(0x23, underlying, levels);
            alter<9, 8>(0x26, underlying, levels);
            alter<9, 8>(0x29, rating, levels);
            for (auto field : {0x2b, 0x37, 0x3e}) alter<9, 8>(field, underlying, levels);
            alter<8, 7>(0x40, rating, levels);
            alter<7, 0>(0x41, underlying, levels);
            break;
        case fitness:
            for (auto field : {0x1b, 0x1d, 0x2e, 0x34, 0x36}) alter<8, 7>(field, rating, levels);
            c.set(7, scaled);
            alter<8, 7>(0x3a, underlying, levels);
            alter<8, 7>(0x3c, rating, levels);
            alter<7, 0>(0x3d, rating, levels);
            break;
        case shooting:
            alter<7, 0>(0x27, underlying, levels);
            c.set(8, scaled);
            alter<7, 0>(0x31, underlying, levels);
            alter<7, 0>(0x38, underlying, levels);
            break;
        case tactics:
            alter<7, 0>(0x24, underlying, levels);
            c.set(8, scaled);
            alter<7, 0>(0x32, underlying, levels);
            alter<7, 0>(0x33, underlying, levels);
            alter<7, 0>(0x3f, rating, levels);
            alter<7, 0>(0x39, underlying, levels);
            break;
        case goalkeeping:
            alter<7, 0>(0x2a, underlying, levels);
            c.set(8, scaled);
            alter<7, 0>(0x35, underlying, levels);
            break;
        }
    }

    void apply(rules::Area area, std::uint8_t raw) {
        using enum rules::Area;
        const auto delta = std::int8_t(raw);
        if (!delta) return;
        const Word i = Word(area);
        const auto field = assignment + 4 + i / 2;
        const bool first = i % 2 == 0;
        const rules::Adjustment change{rules::change(c.u8(field), first), delta};
        const auto levels = change.levels();
        const auto shifted = change.sum() + (change.sum() < 0);
        call.carry(Word(shifted), 1);
        c.set({{9, Word(change.previous)},
               {8, Word(change.previous / 2)},
               {7, Word(change.previous / 2)},
               {0, Word(levels)}});
        if (area == tactics)
            c.set(9, Word(levels));
        else if (area != fitness)
            c.set(7, Word(levels));
        call.record(Word(levels));
        if (levels) change_attributes(area, levels);

        // An overlapping rating or a write observer may have changed
        // either source. Use their current values for the packed result.
        const auto packed = c.u8(field);
        c.set(area == goalkeeping ? 7 : 8, packed);
        const auto prior = rules::change(packed, first);
        const auto sum = prior + c.i8(input + i);
        const auto result = rules::replace_change(packed, first, sum);
        call.carry((Word(packed) << (first ? 24 : 28)) & 0xf8000000u, 28);
        c.set({{0, Word(sum)}, {area == goalkeeping ? 5u : 7u, Word(prior)}, {area == goalkeeping ? 7u : 8u, result}});
        c.put8(field, result);
    }

public:
    PlayerEffects(Call& call, Player player, Word row, Word input)
        : call(call), c(call.cpu), player(player), assignment(row), input(input) {}

    void apply_all(std::uint8_t initial) {
        using enum rules::Area;
        apply(skill, initial);
        for (const auto area : {fitness, shooting, tactics, goalkeeping}) {
            const auto raw = c.u8(input + Word(area));
            c.set({{8, raw}, {0, Word(std::int8_t(raw))}});
            call.record(c.r(0));
            apply(area, raw);
        }
    }
};

// The last comparison in the sparse position switch leaves CR0 live,
// including for a composite or unsupported position mask.
inline void record_position_test(guest::Cpu& c, std::int16_t mask) {
    int threshold;
    if (mask < 4)
        threshold = mask < 2 ? 1 : 2;
    else if (mask < 32)
        threshold = mask == 4 ? 4 : mask < 16 ? 8 : 16;
    else if (mask < 512)
        threshold = mask == 32 ? 32 : mask < 128 ? 64 : 128;
    else
        threshold = mask == 512 ? 512 : 2048;
    c.compare(0, mask, threshold);
}

inline void apply_position_changes(guest::Cpu& c, Player player, Word count) {
    constexpr std::array<Word, 10> fields{0xf, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x18, 0x19, 0x17};
    rules::Proficiencies known;
    c.compare(0, std::int32_t(count), 0);
    if (std::int32_t(count) > 0) {
        for (unsigned i = 0; i < fields.size(); ++i) {
            const auto value = c.i8(player.address + fields[i]);
            c.set(0, Word(value));
            c.compare(0, value, 15);
            if (rules::proficient(value)) {
                auto& total = known.count(i < 7 ? rules::Kind::position : rules::Kind::side);
                ++total;
                if (i != 0 && i != 7 && i != 9) c.set(0, total);
                c.set(i < 7 ? 30 : 29, total);
            }
        }
    }
    c.set(4, 0);
    c.s.wr<4>(guest::reg::ctr, count);
    c.compare(0, std::int32_t(count), 0);
    for (Word i = 0; std::int32_t(i) < std::int32_t(count); ++i) {
        const auto base = c.u32(c.sp() + 0x38);
        const Position position{base + i * Position::size};
        c.set({{0, base}, {3, position.address}});
        const auto level = c.i8(position.address + 6);
        c.set(0, Word(level));
        c.compare(0, level, 15);
        const auto mask = position.requested(c);
        c.set(0, Word(mask));
        record_position_test(c, mask);
        if (const auto target = rules::proficiency(mask)) {
            if (!rules::proficient(level)) {
                const auto left = known.count(target->kind);
                c.set(0, left);
                c.compare(0, left, 1);
            }
            if (const auto value = known.update(target->kind, level)) {
                c.set(0, Word(*value));
                c.set(target->kind == rules::Kind::position ? 30 : 29, known.count(target->kind));
                c.put8(player.address + fields[target->index], c.r(0));
            }
        }
        c.set(4, (i + 1) * Position::size);
        c.s.wr<4>(guest::reg::ctr, count - i - 1);
    }
}

inline void apply_adjustments(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d30d0, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Person person{c.r(4)};
    const auto changes = c.r(5);
    call.save<26>();
    c.compare_logical(0, person.address, 0);
    c.set(26, c.toc(slot::running));
    c.set(27, c.toc(slot::messages));
    c.set(30, 0);
    c.set(28, c.toc(slot::literals));
    c.set(29, 0);
    call.push(0xb0);

    if (person.address) {
        c.set(31, person.player(c));
        c.compare_logical(0, c.r(31), 0);
    }
    if (!person.address || !c.r(31)) {
        const Alert site = person.address ? Alert{0x4b8, 0x4c, 0x3c, 0x103d3174} : Alert{0x4b1, 0x6c, 0x44, 0x103d3114};
        call.report(c.r(28), c.r(27), site);
        c.set(0, 0);
        c.put8(c.r(26), 0);
        return call.finish<26>(0xb0, c.r(3));
    }
    c.compare_logical(0, person.address, 0);
    c.set(6, c.toc(slot::people));
    const auto id = c.i32(person.address);
    c.set(7, Word(id));
    const auto people = c.i32(c.r(6));
    c.set(0, Word(people));
    c.compare(0, id, people);
    if (id >= people) return call.finish<26>(0xb0, training.address);

    const Player player{c.r(31)};
    const auto first = c.u8(changes + Word(rules::Area::skill));
    c.set(8, first);
    const auto key = player.id(c);
    c.set({{6, key}, {0, Word(std::int8_t(first))}});
    call.record(c.r(0));
    const auto table = training.assignment_table(c);
    const auto offset = key * Manager::assignment_size;
    c.set({{7, table}, {0, offset}, {6, table + offset}});
    PlayerEffects(call, player, table + offset, changes).apply_all(first);
    c.set(5, c.sp() + 0x38);
    call.manager(0x103d5a20, 0x103d3924);
    apply_position_changes(c, player, c.r(3));
    call.finish<26>(0xb0, c.r(3));
}
} // namespace cm::aot::training
