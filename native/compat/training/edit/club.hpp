#pragma once
#include "plan_copy.hpp"
#include "compat/training/object_storage.hpp"
#include "utility_object_adapter.hpp"

namespace cm::aot::training::edit {
inline void plan_cursor(guest::Cpu& c, unsigned i) {
    c.set(0, i);
    c.compare(0, i, rules::personal_schedules);
}

struct Opening {
    Call& call;
    DraftCell cell;
    Word manager;

    void load_players() const {
        auto& c = call.cpu;
        const Session draft{cell.reload(5)};
        c.set(3, c.u32(manager));
        c.set(4, c.u32(draft.address + Session::club));
        call.manager(0x103d3ce0, 0x103cf64c);
        c.set({{28, 0}, {29, 0}});
    }
    void load_plan(unsigned i) const {
        auto& c = call.cpu;
        plan_cursor(c, i);
        const Session draft{cell.reload(4)};
        c.set(5, i);
        c.set(3, c.u32(manager));
        c.set(4, c.u32(draft.address + Session::club));
        c.set(4, Club{c.r(4)}.manager(c));
        call.manager(0x103d42b0, 0x103cf674);
        const ScheduleRecord source{c.r(3)};
        c.set(31, source.address);
        PlanCopy{call, source}.load(i);
    }
    void load_coaches() const {
        auto& c = call.cpu;
        plan_cursor(c, rules::personal_schedules);
        const Session draft{cell.reload(5)};
        c.set(3, c.u32(manager));
        c.set(4, c.u32(draft.address + Session::club));
        c.set(5, draft.address + Session::coaches);
        c.set(4, Club{c.r(4)}.manager(c));
        call.manager(0x103d3eb0, 0x103cf7c0);
    }
    void reset_selection() const {
        auto& c = call.cpu;
        const auto current = cell.reload(3);
        c.set(0, 0);
        c.put8(current + Session::unsaved, 0);
        c.put8(cell.reload(3) + Session::selected, 0);
    }
};

inline void open(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cf5f0, services);
    auto& c = call.cpu;
    const Club club{c.r(4)};
    call.save<27>();
    c.set(27, club.address);
    c.set(30, c.toc(manager_cell));
    Opening operation{call, DraftCell{c}, c.r(30)};
    c.set(4, c.toc(slot::construct_schedule));
    c.set(6, ScheduleRecord::size);
    c.set(5, c.toc(slot::destroy_schedule));
    c.set(7, policy::constructed_slots);
    call.push(0x50);

    const auto& cell = operation.cell;
    c.put32(cell.location(), c.r(3));
    c.set(3, cell.reload(3) + Session::plans);
    detail::storage<0x10773320>(call, 0x103cf628);
    c.set(3, cell.reload(3) + Session::list);
    call.owned<try_modern_utility_object>(0x10738c00, 0x103cf634);
    c.put32(cell.reload(3) + Session::club, club.address);
    policy::open(operation);
    call.finish<27>(0x50, cell.reload(3));
}

struct Applying {
    Call& call;
    Session draft;
    Word manager;

    void for_manager(Word argument, Word target, Word back) const {
        auto& c = call.cpu;
        c.set(4, c.u32(draft.address + Session::club));
        c.set(5, argument);
        c.set(3, c.u32(manager));
        c.set(4, Club{c.r(4)}.manager(c));
        call.manager(target, back);
    }
    void save_plan(unsigned i) const {
        auto& c = call.cpu;
        plan_cursor(c, i);
        for_manager(i, 0x103d42b0, 0x103cf8cc);
        const ScheduleRecord dest{c.r(3)};
        c.set({{26, draft.address + ScheduleRecord::size * i}, {28, dest.address}});
        PlanCopy{call, draft.plan(std::int8_t(i))}.store<true>(dest, i);
    }
    void cursor(unsigned i) const {
        auto& c = call.cpu;
        c.set({{26, i}, {27, Session::row_size * i}, {0, i}});
        c.compare(0, i, rules::places);
    }
    Word player(unsigned i) const {
        auto& c = call.cpu;
        cursor(i);
        c.set(5, draft.row(i));
        const auto person = c.u32(draft.row(i));
        c.set(4, person);
        c.compare_logical(0, person, 0);
        return person;
    }
    void assign(unsigned i, Word person) const {
        auto& c = call.cpu;
        c.set(4, person);
        c.set(3, c.u32(manager));
        c.set(5, c.u8(draft.row(i) + Session::group));
        call.manager(0x103d2690, 0x103cf9a4);
    }
    void save_coaches() const {
        cursor(rules::places);
        for_manager(draft.address + Session::coaches, 0x103d27a0, 0x103cf9cc);
    }
};

inline void apply(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cf890, services);
    auto& c = call.cpu;
    const Session draft{c.r(3)};
    call.save<26>();
    c.set(31, c.toc(manager_cell));
    c.set({{29, draft.address}, {30, 0}, {27, 0}});
    call.push(0x50);
    Applying operation{call, draft, c.r(31)};
    policy::apply(operation);
    call.finish<26>(0x50, 1);
}
} // namespace cm::aot::training::edit
