#pragma once
#include "call.hpp"
#include "contract_manager_adapter.hpp"
#include "injury_unit_adapter.hpp"

namespace cm::aot::training {

// Slot zero belongs to the last manager in the people table. A malformed
// manager triggers the dialog. A malformed schedule selects group one.
inline void manager_schedule(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d42b0, services);
    auto& c = call.cpu;
    const Manager manager{c.r(3)};
    const auto person = c.r(4);
    const auto choice = std::int8_t(c.r(5));
    call.save<32>();
    call.spill(31);
    c.set(6, c.toc(slot::people));
    call.spill(30);
    c.set(30, c.toc(slot::messages));
    call.save_link();
    c.set(31, c.toc(slot::literals));
    call.allocate_frame(0x70);
    const auto id = c.u32(person);
    c.set(7, id);
    const auto people = c.u32(c.r(6));
    c.set(0, people - 1u);
    const auto owner = rules::manager_slot(people, id);
    c.set(4, owner.index);
    if (!call.valid(owner)) {
        call.report(c.r(31), c.r(30), {0x68d, 0x40, 0x38, 0x103d4304});
        c.set(4, c.toc(slot::running));
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(4), 0);
        return call.restore<30>(0x70, 0);
    }
    call.check_choice(choice);
    const auto schedule = rules::personal_schedule(owner, choice);
    if (!rules::valid_choice(choice)) c.set(5, 1);
    c.set(4, Word(schedule.index) - rules::shared_schedules);
    call.restore<30>(0x70, manager.schedule(schedule));
}

inline void manager_record(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d5d50, services);
    auto& c = call.cpu;
    const Manager manager{c.r(3)};
    const auto person = c.r(4);
    call.save<32>();
    call.spill(31);
    c.compare_logical(0, person, 0);
    c.set(31, c.toc(slot::literals));
    call.spill(30);
    c.set(5, manager.address);
    c.set(30, c.toc(slot::messages));
    call.spill(29);
    c.set(29, c.toc(slot::running));
    call.push(0xa0);
    if (person) {
        c.set(3, c.toc(slot::people));
        const auto id = c.u32(person);
        c.set(4, id);
        const auto people = c.u32(c.r(3));
        const auto owner = rules::manager_slot(people, id);
        c.set(3, people - id);
        c.set(0, owner.index);
        s.wr<1>(guest::reg::xer_ca, people != id);
        if (call.valid(owner)) return call.restore<29>(0xa0, manager.record(owner));
        call.report(c.r(31), c.r(30), {0xa28, 0x48, 0x38, 0x103d5e10});
    } else {
        call.report(c.r(31), c.r(30), {0xa1e, 0x68, 0x40, 0x103d5d98});
    }
    c.set({{0, 0}, {3, 0}});
    c.put8(c.r(29), 0);
    call.restore<29>(0xa0, 0);
}

} // namespace cm::aot::training
