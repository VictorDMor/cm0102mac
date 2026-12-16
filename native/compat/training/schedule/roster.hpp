#pragma once
#include "../call.hpp"
#include "engine/training/workload.hpp"
#include "injury_unit_adapter.hpp"
#include "qsort4x_adapter.hpp"
#include "utility_object_adapter.hpp"

namespace cm::aot::training::schedule {
struct RosterRow {
    Word address;
    static constexpr Word size = 8;

    bool selected(Call& call, ScheduleRecord plan, Word injuries) const {
        auto& c = call.cpu;
        const auto player = c.u32(address);
        c.set(4, player);
        c.compare_logical(0, player, 0);
        if (!player) return false;
        c.set(3, c.u8(address + 4));
        const auto assigned = std::int8_t(c.r(3));
        const auto slot = std::int32_t(plan.index(c));
        c.set({{0, Word(slot)}, {3, Word(assigned)}});
        c.compare(0, assigned, slot);
        if (assigned == slot) return true;
        c.set(3, plan.preset(c));
        const auto type = std::int8_t(c.r(3));
        c.set(0, Word(type));
        c.compare(0, type, -1);
        const auto action = rules::other_group(rules::Preset(type));
        if (action == rules::Membership::include) return true;
        call.record(Word(type));
        if (action == rules::Membership::exclude) return false;
        c.set(3, c.u32(injuries));
        call.owned<try_modern_injury_unit>(0x10187680, 0x103d6298);
        const auto stage = std::int8_t(c.r(3));
        c.set(0, Word(stage));
        c.compare(0, stage, 2);
        return rules::unfit(stage);
    }
};

inline void list_players(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d6200, services);
    auto& c = call.cpu;
    const ScheduleRecord plan{c.r(3)};
    const auto list = c.r(4), rows = c.r(5), comparator = c.r(6);
    call.save<26>();
    c.compare_logical(0, comparator, 0);
    const auto injuries = c.toc(slot::injuries);
    c.set({{31, injuries}, {26, plan.address}, {27, list}, {28, rows}, {29, 0}});
    call.push(0x50);
    if (comparator) {
        c.set({{3, rows}, {4, rules::places}, {5, RosterRow::size}});
        call.owned<try_modern_qsort4x>(0x10768300, 0x103d623c);
    }
    c.compare_logical(0, list, 0);
    if (list) {
        c.set(3, list);
        call.owned<try_modern_utility_object>(0x10738ca0, 0x103d624c);
    }
    Word count = 0;
    // Neither a hole nor a failed append ends the scan. With no output
    // list the caller gets exactly the same count.
    for (Word i = 0;; ++i) {
        const RosterRow row{rows + i * RosterRow::size};
        c.set({{30, i}, {28, row.address}, {0, i}});
        c.compare(0, i, rules::places);
        if (i == rules::places) break;
        if (!row.selected(call, plan, injuries)) continue;
        c.compare_logical(0, list, 0);
        if (list) {
            c.set({{3, list}, {4, row.address}, {5, RosterRow::size}});
            call.external(0x10738d10, 0x103d62bc);
        }
        c.set(29, ++count);
    }
    call.finish<26>(0x50, count);
}
} // namespace cm::aot::training::schedule
