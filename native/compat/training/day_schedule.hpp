#pragma once
#include "day_context.hpp"

namespace cm::aot::training::detail {
inline bool Day::select() {
    c.put8(local(prune), 0);
    if (!person.address) return error({0x18a, 0xa0, 0x50, 0x103d0a00});
    c.set(3, c.u32(person.address));
    c.set(0, c.u32(c.r(21)));
    c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
    if (std::int32_t(c.r(3)) >= std::int32_t(c.r(0))) return false;
    c.set(0, person.player(c));
    c.compare_logical(0, c.r(0), 0);
    if (!c.r(0)) return error({0x195, 0x80, 0x48, 0x103d0a74});

    c.set({{3, local(changes)}, {4, 0}, {5, rules::coaching_areas}});
    auto& s = c.s;
    call.service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
        0x103d0ac0, s.memory_primitives_original, s.memory_primitives_entry_original,
        s.memory_primitives_original_resume, s.memory_primitives_observer);
    c.set(5, person.player(c));
    c.set(3, training.address);
    c.set(6, training.assignment_table(c));
    c.set(4, person.address);
    const auto id = c.u32(c.r(5));
    c.set(0, c.r(6) + id * Manager::assignment_size);
    c.put32(local(assignment), c.r(0));
    call.manager(0x103d4390, 0x103d0ae4);
    c.set(0, c.r(3));
    call.record(c.r(0));
    c.put32(local(schedule), c.r(3));
    if (!c.r(0)) return error({0x1a3, 0x60, 0x40, 0x103d0b08});
    return true;
}

inline Club Day::club_at(Word back, unsigned output) {
    c.set(3, c.toc(slot::contracts));
    c.set(4, person.address);
    c.set(3, c.u32(c.r(3)));
    call.owned<try_modern_contract_manager>(0x10082f20, back);
    return contract_club(c.r(3), output);
}

inline Club Day::contract_club(Word contract, unsigned output) {
    c.set(4, c.toc(slot::last_contract));
    c.compare_logical(0, contract, 0);
    c.put32(c.r(4), contract);
    Word address = 0;
    if (contract) {
        const auto id = c.u32(contract + 4);
        c.set(0, id);
        c.set(3, c.toc(slot::clubs));
        c.set(0, id * Club::stride);
        c.set(3, c.u32(c.r(3)));
        address = c.r(3) + id * Club::stride;
    }
    c.set(output, address);
    return {address};
}

inline bool Day::human_club(bool joining) {
    const auto initial = club_at(joining ? 0x103d0b6c : 0x103d0dbc, 0);
    c.compare_logical(0, initial.address, 0);
    if (!initial.address) return false;
    const auto confirmed = club_at(joining ? 0x103d0bb0 : 0x103d0e00, 3);
    c.set(0, confirmed.manager(c));
    c.compare_logical(0, c.r(0), 0);
    if (!c.r(0)) return false;
    const auto current = club_at(joining ? 0x103d0bf8 : 0x103d0e48, 3);
    c.set(4, current.manager(c));
    const auto people = c.u32(c.r(21));
    c.set(3, people);
    const auto id = c.u32(c.r(4));
    c.set({{4, id}, {0, people - rules::manager_count}});
    c.compare(0, std::int32_t(id), std::int32_t(c.r(0)));
    return rules::uses_personal_schedules(people, id);
}

inline bool Day::personal() {
    load_row();
    const auto flags = c.u8(c.r(3) + 6);
    call.carry((Word(flags) << 29) & 0xc0000000u, 31);
    c.set(0, Word(-int(rules::personal(flags))));
    call.record(c.r(0));
    return rules::personal(flags);
}

inline void Day::switch_to_personal() {
    const auto club = club_at(0x103d0c4c, 3);
    const Person manager{club.manager(c)};
    c.set({{14, manager.address}, {4, 1}});
    load_row();
    c.set(13, 0);
    c.set(0, rules::mark_personal(c.u8(c.r(3) + 6)));
    c.put8(c.r(3) + 6, c.r(0));
    const auto groups = personal_groups<13, 23, 22>(call, training, manager, 0x103d0ca8);
    c.set(3, person.player(c));
    const auto skill = Player{c.r(3)}.goalkeeping(c);
    c.compare(0, skill, 15);
    const bool keeper = rules::starting_group(skill) == 6 && groups.keepers != -1;
    const auto active = keeper ? groups.keepers : groups.general;
    c.set(0, Word(active));
    c.compare(0, active, -1);
    load_row();
    if (active == -1) c.set(0, 1);
    c.put8(c.r(3), groups.for_player(skill));

    load_row();
    c.set(4, manager.address);
    c.set(5, c.u8(c.r(3)));
    c.set(3, training.address);
    call.manager(0x103d42b0, 0x103d0d50);
    call.external(0x103d60e0, 0x103d0d54);
    c.set(5, c.r(3));
    c.set(3, c.toc(slot::injuries));
    c.set(4, person.address);
    c.set(3, c.u32(c.r(3)));
    call.owned<try_modern_injury_unit>(0x10187a20, 0x103d0d68);
}

inline void Day::leave_personal() {
    load_row();
    c.set({{4, person.address}, {5, 50}});
    const auto flags = c.u8(c.r(3) + 6);
    c.set({{3, 0}, {0, rules::clear_assignment_flag(flags)}});
    load_row();
    c.put8(c.r(3) + 6, c.r(0));
    c.set(3, c.toc(slot::injuries));
    c.set(3, c.u32(c.r(3)));
    call.owned<try_modern_injury_unit>(0x10187a20, 0x103d0eb8);
    c.set(3, person.player(c));
    reset_group(c, training, Player{c.r(3)});
    c.set({{3, training.address}, {4, person.address}, {5, local(rows)}});
    call.manager(0x103d5a20, 0x103d0f08);
    const auto size = std::int32_t(c.r(3));
    c.set(13, Word(size));
    for (Word i = 0;; ++i) {
        const auto index = std::int8_t(i);
        c.set({{20, i}, {14, i * Position::size}, {0, Word(index)}});
        c.compare(0, index, size);
        if (index >= size) break;
        if (index == -128) [[unlikely]]
            c.s.step(0x103d0f18);
        const auto base = saved(rows);
        c.set({{0, base}, {3, training.address}, {5, 0}, {4, base + i * Position::size}});
        call.manager(0x103d51d0, 0x103d0f2c);
    }
}

inline bool Day::begin() {
    if (!personal() && human_club(true)) switch_to_personal();
    load_row();
    const auto week = c.u16(training.address + Manager::week);
    c.set(0, week);
    const auto previous = c.u16(c.r(3) + 2);
    const auto gap = rules::since(week, previous, forced);
    c.set({{3, previous}, {0, gap.elapsed}});
    c.put16(local(elapsed), gap.elapsed);
    const rules::Weeks pending{c.u16(local(elapsed)), forced != 0};
    c.set(0, pending.elapsed);
    c.compare_logical(0, pending.elapsed, 0);
    if (!pending.elapsed) {
        c.set(0, Word(forced));
        call.record(c.r(0));
    }
    if (!pending.due()) return false;
    if (personal() && !human_club(false)) leave_personal();
    const rules::Weeks weeks{c.u16(local(elapsed)), forced != 0};
    c.set(0, weeks.elapsed);
    c.compare_logical(0, weeks.elapsed, rules::Weeks::maximum);
    if (weeks.attributes() != weeks.elapsed) {
        c.set(0, weeks.attributes());
        c.put16(local(elapsed), weeks.attributes());
    }
    c.set(0, c.u16(training.address + Manager::week));
    c.set(3, training.address);
    c.set(6, saved(assignment));
    c.set({{4, person.address}, {5, local(rows)}});
    c.put16(c.r(6) + 2, c.r(0));
    call.manager(0x103d5a20, 0x103d0f70);

    c.set(4, saved(assignment));
    c.put32(local(count), c.r(3));
    const auto flags = c.u8(c.r(4) + 6);
    c.set(4, flags);
    call.carry((Word(flags) << 28) & 0xc0000000u, 31);
    c.set(0, Word(-int(rules::has_positions(flags))));
    call.record(c.r(0));
    if (rules::has_positions(flags)) {
        c.set(0, c.r(3));
        call.record(c.r(0));
        if (!c.r(0)) {
            load_row();
            c.set(4, rules::clear_positions(flags));
            c.put8(c.r(3) + 6, c.r(4));
        }
    }
    return true;
}
} // namespace cm::aot::training::detail
