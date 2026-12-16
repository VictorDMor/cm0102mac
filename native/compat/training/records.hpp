#pragma once

#include "engine/training/schedules.hpp"
#include "guest_abi.hpp"

namespace cm::aot::training {
using Word = std::uint32_t;
namespace rules = cm::engine::training;

namespace slot {
inline constexpr int construct_schedule = -0x621c, destroy_schedule = -0x6220, even_name = -0x4c74, odd_name = -0x4c70;
inline constexpr int divisors = -0x4c84, workloads = -0x4c80, coefficients = -0x4c7c;
inline constexpr int staff_table = -0x7be0;
inline constexpr int player_count = -0x74d4, players = -0x7b38, comparison = -0x4c88;
inline constexpr int people = -0x7be4, clubs = -0x7be8, contracts = -0x7b7c, last_contract = -0x7b78,
                     injuries = -0x7ba0, messages = -0x7ba8, running = -0x7bac, literals = -0x4c78;
} // namespace slot

struct ScheduleRecord {
    Word address;
    static constexpr Word size = 0x98, levels = 4, name = 9, type = 0x15, positions = 0x16, detail = 0x18;
    static constexpr Word header = 0x28, version = header + 4, filename = header + 5, saved = 0x94, named = 0x95;

    [[nodiscard]] Word index(guest::Cpu& c) const { return c.u32(address); }
    [[nodiscard]] std::uint8_t preset(guest::Cpu& c) const { return c.u8(address + type); }
    [[nodiscard]] std::int16_t request(guest::Cpu& c) const { return c.i16(address + positions); }
    [[nodiscard]] Word intensity_address(Word area) const { return address + levels + area; }
    [[nodiscard]] std::uint8_t intensity(guest::Cpu& c, Word area) const { return c.u8(intensity_address(area)); }
    void edited(guest::Cpu& c) const { c.put8(address + saved, 0); }
};

struct Manager {
    Word address;
    static constexpr Word schedule_size = ScheduleRecord::size, assignment_size = 8;
    static constexpr Word assignments = 0x6328, records = 0x6338, record_size = 0x48;
    static constexpr Word week = records + rules::manager_count * record_size;
    static constexpr Word positions = 0x632c, used = 0x6330, capacity = 0x6334;

    [[nodiscard]] constexpr Word schedule(rules::Schedule selected) const {
        return address + Word(selected.index) * schedule_size;
    }
    [[nodiscard]] constexpr Word record(rules::ManagerSlot owner) const {
        return address + records + owner.index * record_size;
    }
    [[nodiscard]] Word assignment_table(guest::Cpu& c) const { return c.u32(address + assignments); }
};

static_assert((rules::shared_schedules + rules::manager_count * rules::personal_schedules) * Manager::schedule_size ==
              Manager::assignments);

struct Player {
    Word address;
    static constexpr Word stride = 0x48;
    [[nodiscard]] Word id(guest::Cpu& c) const { return c.u32(address); }
    [[nodiscard]] std::int8_t goalkeeping(guest::Cpu& c) const { return c.i8(address + 0xf); }
};

inline void store_group(guest::Cpu& c, Manager training, Player player, std::uint8_t choice, bool immediate) {
    const auto current = player.id(c);
    c.set(0, current);
    if (immediate) c.set(4, choice);
    c.set(3, training.assignment_table(c));
    c.set(0, current * Manager::assignment_size);
    c.put8(c.r(3) + c.r(0), choice);
}
inline void reset_group(guest::Cpu& c, Manager training, Player player) {
    const auto rating = player.goalkeeping(c);
    c.set(0, Word(rating));
    c.compare(0, rating, 15);
    store_group(c, training, player, rules::starting_group(rating), true);
}

struct Person {
    static constexpr Word stride = 0x70;
    static constexpr Word lower = 0x67, upper = 0x64;
    [[nodiscard]] Word employer(guest::Cpu& c) const { return c.u32(address + 0x24); }
    [[nodiscard]] std::int8_t lower_trait(guest::Cpu& c) const { return c.i8(address + lower); }
    [[nodiscard]] std::int8_t upper_trait(guest::Cpu& c) const { return c.i8(address + upper); }
    Word address;
    [[nodiscard]] Word player(guest::Cpu& c) const { return c.u32(address + 0x14); }
};
struct Club {
    Word address;
    static constexpr Word stride = 0x248;
    [[nodiscard]] Word manager(guest::Cpu& c) const { return c.u32(address + 0x90); }
};

} // namespace cm::aot::training
