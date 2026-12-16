#pragma once

#include <cstdint>

namespace cm::engine::training {

// The last sixteen people are human managers in reverse order. The
// threshold test and the subsequent slot check use different limits.
inline constexpr std::uint8_t personal_bit = 4;
inline constexpr unsigned manager_count = 16;
inline constexpr unsigned shared_schedules = 7;
inline constexpr unsigned personal_schedules = 10;

inline constexpr unsigned schedule_count = shared_schedules + manager_count * personal_schedules;

[[nodiscard]] constexpr int personal_template(unsigned index) {
    return index < 8 ? int(index) - 1 : 7;
}

struct ManagerSlot {
    std::uint32_t index;

    [[nodiscard]] constexpr bool valid() const { return index < manager_count; }
};

[[nodiscard]] constexpr ManagerSlot manager_slot(std::uint32_t people, std::uint32_t person) {
    return {people - 1u - person};
}

[[nodiscard]] constexpr bool uses_personal_schedules(std::uint32_t people, std::uint32_t manager) {
    return std::int32_t(manager) >= std::int32_t(people - manager_count);
}

struct Schedule {
    std::int32_t index;
    constexpr bool operator==(const Schedule&) const = default;
};

[[nodiscard]] constexpr bool unfit(std::int8_t stage) {
    return stage == 2;
}

[[nodiscard]] constexpr bool valid_choice(std::int8_t choice) {
    return choice >= 0 && unsigned(choice) < personal_schedules;
}

[[nodiscard]] constexpr Schedule personal_schedule(ManagerSlot manager, std::int8_t choice) {
    const auto group = valid_choice(choice) ? unsigned(choice) : 1u;
    return {std::int32_t(shared_schedules + manager.index * personal_schedules + group)};
}

// A shared assignment keeps the signed byte stored in the player row.
// Unfit players skip the row entirely, including the player-index lookup.
[[nodiscard]] constexpr Schedule shared_schedule(std::int8_t choice) {
    return {choice};
}
[[nodiscard]] constexpr Schedule recovery_schedule() {
    return {0};
}
[[nodiscard]] constexpr Schedule recovery_schedule(ManagerSlot owner) {
    return personal_schedule(owner, 1);
}

// The goalkeeper threshold uses a signed rating. The packed byte also
// holds a training delta, which survives initialization of this flag.
[[nodiscard]] constexpr std::uint8_t starting_group(std::int8_t goalkeeping) {
    return goalkeeping >= 15 ? 6 : 1;
}
[[nodiscard]] constexpr std::uint8_t clear_assignment_flag(std::uint8_t flags) {
    return std::uint8_t(flags & ~personal_bit);
}

// The last matching personal group wins. Without a keeper group
// even the goalkeeper uses the general group, falling back to one.
struct PersonalGroups {
    int keepers = -1, general = -1;

    [[nodiscard]] constexpr std::uint8_t for_player(std::int8_t skill) const {
        if (starting_group(skill) == 6 && keepers != -1) return std::uint8_t(keepers);
        return general != -1 ? std::uint8_t(general) : 1;
    }
};

inline constexpr unsigned coach_groups = 6, places = 50;

[[nodiscard]] constexpr bool listed_for(std::uint32_t employer, std::uint32_t club, std::uint32_t affiliate) {
    return employer == club || (affiliate && employer == affiliate);
}

} // namespace cm::engine::training
