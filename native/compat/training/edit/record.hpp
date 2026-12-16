#pragma once
#include "compat/training/call.hpp"
#include "engine/training/edit_session.hpp"

namespace cm::aot::training::edit {
namespace policy = rules::edit;
inline constexpr int manager_cell = -0x7a7c, human_cell = -0x7a54, literals = -0x4c8c;

struct Session {
    Word address;
    static constexpr Word row_size = 8, group = 4;
    static constexpr Word plans = row_size * rules::places;
    static constexpr Word coaches = plans + ScheduleRecord::size * policy::constructed_slots;
    static constexpr Word selected = coaches + Manager::record_size, changed = selected + 1;
    static constexpr Word unsaved = changed + rules::personal_schedules;
    static constexpr Word club = unsaved + 1, list = club + 4, count = list + 16;

    [[nodiscard]] constexpr Word row(unsigned i) const { return address + row_size * i; }
    // Only explicit selection validates the index. Other operations use
    // the signed byte as stored, including after a call into another owner.
    [[nodiscard]] constexpr ScheduleRecord plan(std::int8_t choice) const {
        return {address + plans + Word(choice) * ScheduleRecord::size};
    }
    [[nodiscard]] std::int8_t selection(guest::Cpu& c) const { return c.i8(address + selected); }
};
static_assert(Session::plans == 0x190 && Session::coaches == 0x818 && Session::count == 0x880);

} // namespace cm::aot::training::edit
