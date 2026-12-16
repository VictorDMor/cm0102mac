#pragma once
#include "record.hpp"
#include "compat/training/object_storage.hpp"

namespace cm::aot::training::edit {

// A schedule is also destroyed from the manager's array, through the
// shared element descriptor. Only the owning session destroys the array.
template <bool WholeSession> void destroy(State& s, SemanticDependencyDispatch* services) {
    Call call(s, WholeSession ? 0x103cf7f0 : 0x103cf850, services);
    auto& c = call.cpu;
    const auto object = c.r(3);
    const auto deletion = std::int16_t(c.r(4));
    if constexpr (!WholeSession) {
        // Array cleanup calls this once per schedule. With no delete and
        // no observable stack access, the saves are still visible afterwards
        // but the restores can only return the values we just stored.
        if (!object || deletion <= 0) {
            constexpr Word frame = 0x40;
            if (auto* bytes = GuestRegisterFrame::unobserved_scratch(s.memory, c.sp() - frame, frame + 12)) {
                write_be<4>(bytes + frame - 4, c.r(31));
                write_be<4>(bytes + frame + 8, c.lr());
                write_be<4>(bytes, c.sp());
                call.record(object ? Word(deletion) : 0);
                c.set(0, c.lr());
                return c.finish();
            }
        }
    }
    constexpr unsigned saved = WholeSession ? 30 : 31;
    call.save<32>();
    call.spill(31);
    if constexpr (WholeSession) {
        c.set(31, c.r(4));
        call.spill(30);
    }
    c.set(saved, object);
    call.record(object);
    call.push(0x40);
    if (object) {
        if constexpr (WholeSession) {
            c.set(4, c.toc(slot::destroy_schedule));
            c.set({{3, object + Session::plans}, {5, ScheduleRecord::size}, {6, policy::constructed_slots}});
            detail::storage<0x10773420>(call, 0x103cf824);
        }
        c.set(0, Word(deletion));
        call.record(Word(deletion));
        if (deletion > 0) {
            c.set(3, object);
            detail::storage<0x107735a0>(call, WholeSession ? 0x103cf834 : 0x103cf874);
        }
    }
    call.restore<saved>(0x40, object);
}

inline void select(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cf9f0, services);
    auto& c = call.cpu;
    const Session draft{c.r(3)};
    const auto choice = std::int8_t(c.r(4));
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(literals));
    call.spill(30);
    c.set(30, c.toc(slot::messages));
    call.push(0x70, 4);
    if (choice >= 0) c.compare(0, choice, rules::personal_schedules - 1);
    if (rules::valid_choice(choice)) {
        c.put8(draft.address + Session::selected, choice);
        return call.restore<30>(0x70, 1);
    }
    call.report(c.r(31), c.r(30), {0x67, 0x40, 0x38, 0x103cfa38}, {0, 0x1a, 0x27});
    c.set(4, c.toc(slot::running));
    c.set({{0, 0}, {3, 0}});
    c.put8(c.r(4), 0);
    call.restore<30>(0x70, 0);
}

} // namespace cm::aot::training::edit
