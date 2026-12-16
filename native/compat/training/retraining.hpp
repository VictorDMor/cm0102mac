#pragma once
#include "positions.hpp"

namespace cm::aot::training {

namespace detail {
// The two passes share the original count and the cell holding the first
// row. Re-read both the row base and the schedule after callback writes.
// Appending a new position does not lengthen the second pass.
template <bool Side> void sync_group(Call& call, Manager training, Person person, Word schedule, Word count) {
    auto& c = call.cpu;
    constexpr auto group = Side ? rules::sides : rules::positions;
    constexpr unsigned found = Side ? 26 : 27, cursor = Side ? 27 : 29;
    constexpr Word next = Side ? 0x103d513c : 0x103d5074;
    const auto wanted = group.target(ScheduleRecord{schedule}.request(c));
    c.set({{cursor, 0}, {23, 0}, {0, wanted}, {28, wanted}});
    call.record(wanted);
    bool present = false;
    for (Word i = 0;; ++i) {
        c.compare(0, std::int32_t(i), std::int32_t(count));
        if (std::int32_t(i) >= std::int32_t(count)) break;
        const auto base = c.u32(c.sp() + 0x38);
        const Position row{base + i * Position::size};
        c.set({{0, base}, {4, row.address}});
        const auto mask = row.requested(c);
        c.set(0, Word(mask));
        c.compare(0, wanted, mask);
        const bool same = mask == wanted;
        if (!same) {
            c.set(0, group.target(mask));
            call.record(c.r(0));
        }
        if (same || group.target(mask)) {
            const auto progress = row.progress(c);
            if (same) {
                present = true;
                c.set(found, 1);
            }
            c.set(0, Word(progress));
            call.record(c.r(0));
            if (rules::change_direction(same, progress)) {
                c.set({{3, training.address}, {5, Word(same)}});
                call.manager(0x103d51d0, same ? next : next + 0x24);
            }
        }
        c.set({{23, (i + 1) * Position::size}, {cursor, i + 1}});
    }
    c.set(0, present);
    call.record(present);
    if (present) return;
    c.set(0, wanted);
    call.record(wanted);
    if (wanted) c.compare(0, wanted, group.none);
    if (!group.can_add(wanted)) return;

    const Position fresh{c.sp() + 0x3c};
    const auto id = c.u32(person.address);
    c.set({{5, id}, {0, 1}, {3, training.address}, {4, fresh.address}});
    c.put32(fresh.address, id);
    c.set(5, 1);
    c.put16(fresh.address + 4, wanted);
    c.put8(fresh.address + 6, 1);
    // The direction routine initializes progress. It sees the old last
    // byte on the stack, including any result of the previous pass.
    call.manager(0x103d51d0, Side ? 0x103d51ac : 0x103d50e4);
    c.set({{3, training.address}, {4, fresh.address}});
    call.manager(0x103d5890, Side ? 0x103d51b8 : 0x103d50f0);
}
} // namespace detail

inline void sync_positions(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d4ff0, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Person person{c.r(4)};
    call.save<23>();
    c.set({{24, training.address}, {25, person.address}, {27, 0}, {26, 0}});
    call.push(0x70);
    c.set(5, c.sp() + 0x38);
    call.manager(0x103d5a20, 0x103d5018);
    const auto count = c.r(3);
    c.set({{30, count}, {3, training.address}, {4, person.address}});
    call.manager(0x103d4390, 0x103d5028);
    const auto schedule = c.r(3);
    c.set({{31, schedule}, {29, 0}});
    detail::sync_group<false>(call, training, person, schedule, count);
    detail::sync_group<true>(call, training, person, schedule, count);
    call.finish<23>(0x70, c.r(3));
}

} // namespace cm::aot::training
