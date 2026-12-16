#pragma once
#include "record.hpp"

namespace cm::aot::training::edit {

inline void change_coaches(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cfba0, services);
    auto& c = call.cpu;
    const Session draft{c.r(3)};
    call.save<32>();
    call.spill(31);
    c.set({{31, draft.address}, {3, c.r(4)}});
    call.save_link();
    c.set({{5, Manager::record_size}, {4, draft.address + Session::coaches}});
    call.allocate_frame(0x40);
    call.external(0x1077fc28, 0x103cfbc4);
    c.set(2, c.u32(c.sp() + 0x14));
    c.set(0, 1);
    c.put8(draft.address + Session::unsaved, 1);
    call.restore<31>(0x40, c.r(3));
}

// The count-only form accepts an explicit slot. Only -1 selects the
// current slot. It forwards the entire result without updating the list.
inline void count(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cfbf0, services);
    auto& c = call.cpu;
    const Session draft{c.r(3)};
    const auto request = std::int8_t(c.r(4));
    call.save<32>();
    c.set(5, draft.address);
    call.save_link();
    c.set(0, Word(request));
    c.compare(0, request, -1);
    call.allocate_frame(0x40);
    const auto choice = request == -1 ? draft.selection(c) : request;
    c.set({{0, Word(choice)}, {3, draft.plan(choice).address}, {4, 0}, {6, 0}});
    call.schedule(0x103d6200, request == -1 ? 0x103cfc2c : 0x103cfc48);
    call.finish<32>(0x40, c.r(3));
}

inline void roster(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cfc60, services);
    auto& c = call.cpu;
    const Session draft{c.r(3)};
    const auto output = c.r(4);
    call.save<32>();
    call.spill(31);
    c.compare_logical(0, output, 0);
    c.set(31, draft.address);
    call.save_link();
    c.set(6, c.r(5));
    call.allocate_frame(0x40);

    if (output) {
        c.set(0, draft.address + Session::list);
        c.put32(output, c.r(0));
    }
    // The published pointer may alias the selection. Both it and the
    // byte count are read from their actual destinations after publication.
    c.compare_logical(0, output, 0);
    const auto choice = draft.selection(c);
    c.set({{0, std::uint8_t(choice)}, {5, draft.address}});
    if (output)
        c.set(4, c.u32(output));
    else
        c.set({{4, 0}, {6, 0}});
    c.set({{0, Word(choice)}, {3, draft.plan(choice).address}});
    call.schedule(0x103d6200, output ? 0x103cfcb0 : 0x103cfcdc);
    c.put8(draft.address + Session::count, c.r(3));
    call.restore<31>(0x40, c.u8(draft.address + Session::count));
}

struct SessionRows {
    guest::Cpu& c;
    Session draft;
    Word requested;

    void cursor(unsigned i) const {
        c.set({{6, draft.row(i)}, {7, i}, {0, i}});
        c.compare(0, i, rules::places);
    }
    Word player(unsigned i) const {
        cursor(i);
        const auto person = c.u32(draft.row(i));
        c.set(0, person);
        c.compare_logical(0, person, requested);
        return person;
    }
    void assign(unsigned i, std::uint8_t choice) const {
        c.set({{4, draft.row(i)}, {0, 1}});
        c.put8(draft.row(i) + Session::group, choice);
        c.put8(draft.address + Session::unsaved, 1);
    }
};

inline void reassign(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cfd00, services);
    auto& c = call.cpu;
    SessionRows rows{c, Session{c.r(3)}, c.r(4)};
    if (!policy::reassign(rows, rows.requested, std::uint8_t(c.r(5)))) rows.cursor(rules::places);
    c.finish();
}
} // namespace cm::aot::training::edit
