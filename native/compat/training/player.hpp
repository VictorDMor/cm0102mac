#pragma once
#include "call.hpp"
#include "contract_manager_adapter.hpp"
#include "injury_unit_adapter.hpp"

namespace cm::aot::training {

// The contract service can update both the contract and the employee. A
// non-null club from the first query only authorises the second query.
// The second result is dereferenced even if it has become null.
inline Club query_club(Call& call, bool confirm) {
    auto& c = call.cpu;
    c.set(3, c.u32(c.r(22)));
    if (confirm) c.set(4, c.r(26));
    call.owned<try_modern_contract_manager>(0x10082f20, confirm ? 0x103d4470 : 0x103d4438);
    const auto contract = c.r(3);
    c.compare_logical(0, contract, 0);
    c.put32(c.r(23), contract);
    Word address = 0;
    if (contract) {
        const Word id = c.u32(contract + 4);
        c.set(0, id);
        const Word clubs = c.u32(c.r(24));
        c.set(3, clubs);
        c.set(0, id * Club::stride);
        address = clubs + id * Club::stride;
    }
    c.set(confirm ? 3 : 0, address);
    return {address};
}

inline bool has_personal_schedules(Call& call) {
    auto& c = call.cpu;
    const auto first = query_club(call, false);
    c.compare_logical(0, first.address, 0);
    if (!first.address) return false;
    const auto club = query_club(call, true);
    const auto manager = club.manager(c);
    c.set(22, manager);
    c.compare_logical(0, manager, 0);
    if (!manager) return false;

    const auto count = c.u32(c.r(28));
    c.set(3, count);
    const auto id = c.u32(manager);
    c.set(4, id);
    c.set(0, count - rules::manager_count);
    c.compare(0, std::int32_t(id), std::int32_t(c.r(0)));
    return rules::uses_personal_schedules(count, id);
}

inline void player_schedule(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d4390, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Person person{c.r(4)};
    call.save<22>();
    c.set(26, person.address);
    call.record(person.address);
    c.set(27, c.toc(slot::injuries));
    c.set(22, c.toc(slot::contracts));
    c.set(25, training.address);
    c.set(23, c.toc(slot::last_contract));
    c.set(24, c.toc(slot::clubs));
    c.set(28, c.toc(slot::people));
    c.set(29, c.toc(slot::running));
    c.set(30, c.toc(slot::messages));
    c.set(31, c.toc(slot::literals));
    call.push(0xe0);

    if (person.address) {
        c.set(0, person.player(c));
        c.compare_logical(0, c.r(0), 0);
    }
    if (!person.address || !c.r(0)) {
        call.report(c.r(31), c.r(30), {0x6ab, 0x90, 0x48, 0x103d43f0});
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(29), 0);
        return call.finish<22>(0xe0, 0);
    }

    const bool personal = has_personal_schedules(call);
    c.set(3, c.u32(c.r(27)));
    c.set(4, person.address);
    call.owned<try_modern_injury_unit>(0x10187680, personal ? 0x103d44c0 : 0x103d4614);
    const auto stage = std::int8_t(c.r(3));
    c.set(0, Word(stage));
    c.compare(0, stage, 2);
    const bool resting = rules::unfit(stage);

    if (!personal) {
        if (resting) return call.finish<22>(0xe0, training.schedule(rules::recovery_schedule()));
        const auto player = person.player(c);
        c.set(3, player);
        const auto assignments = training.assignment_table(c);
        c.set(4, assignments);
        // The lookup uses the low 32 bits of the offset. An invalid player
        // number can fault here even when the person was valid at entry.
        const auto offset = c.u32(player) * Manager::assignment_size;
        c.set(0, offset);
        const auto choice = c.i8(assignments + offset);
        const auto schedule = rules::shared_schedule(choice);
        c.set(0, Word(schedule.index) * Manager::schedule_size);
        return call.finish<22>(0xe0, training.schedule(schedule));
    }

    // Both the manager slot and the player pointer are live across the
    // injury query. The regular path reads the assignment before validation.
    if (!resting) c.set(4, person.player(c));
    const auto count = c.u32(c.r(28));
    c.set(3, count);
    if (!resting) c.set(5, c.u32(c.r(4)));
    const auto id = c.u32(c.r(22));
    c.set(4, id);
    c.set(0, count - 1);
    const auto owner = rules::manager_slot(count, id);
    if (resting) {
        c.set(0, owner.index);
    } else {
        c.set(6, training.assignment_table(c));
        const auto offset = c.r(5) * Manager::assignment_size;
        c.set({{3, offset}, {4, owner.index}});
        call.record(owner.index);
        c.set(3, c.u8(c.r(6) + offset));
    }
    if (!call.valid(owner)) {
        call.report(c.r(31), c.r(30),
                    resting ? Alert{0x68d, 0x70, 0x40, 0x103d4500} : Alert{0x68d, 0x50, 0x38, 0x103d4598});
        c.set(3, 0);
        c.put8(c.r(29), 0);
        return call.finish<22>(0xe0, 0);
    }

    const auto choice = std::int8_t(c.r(3));
    if (!resting) call.check_choice(choice);
    const auto schedule = resting ? rules::recovery_schedule(owner) : rules::personal_schedule(owner, choice);
    c.set(0, Word(schedule.index) * Manager::schedule_size);
    call.finish<22>(0xe0, training.schedule(schedule));
}
} // namespace cm::aot::training
