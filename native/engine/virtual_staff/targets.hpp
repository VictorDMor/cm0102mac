#pragma once
#include "positions.hpp"

namespace cm::engine::virtual_staff {
inline constexpr int preferred_squad = 20;
inline constexpr int pool_threshold = 500;

struct Targets {
    bool young;
    bool alternate;
};

constexpr Targets targets(bool national, auto regular, auto active, auto additional) {
    if (national) {
        const bool standard = regular();
        return {standard, !standard};
    }
    return {active() || additional(), false};
}

// A managed national side stops immediately. The linked club's
// manager is a separate check, only for the shared squad.
constexpr bool set_quotas(auto& team) {
    if (!team.national_side()) {
        team.capacity(squad_places);
        if (!team.managed_club()) team.prefer_until(preferred_squad);
        return true;
    }
    if (team.managed_nation()) return false;
    team.read_quotas();
    if (!team.shared()) {
        if (!team.has_secondary()) team.only_primary();
        return true;
    }
    if (team.managed_parent() && (team.busy() || !team.present() || !(team.requested() || team.permitted())))
        return false;
    // The second capacity query is a fresh read and can change the
    // available count. Consult the pool only if that limit is exceeded
    // or if no limit was available.
    if ((!team.has_capacity() || team.over_capacity()) && team.pool_size() > pool_threshold) team.clear_quotas();
    return true;
}

constexpr bool prefer_regular(auto& side) {
    return !side.active_league() && (side.short_of_regulars() || side.under_twenty());
}
constexpr bool has_secondary_place(auto& side) {
    return !side.shares_selection() && side.secondary_enabled() && side.below_secondary_quota();
}
} // namespace cm::engine::virtual_staff
