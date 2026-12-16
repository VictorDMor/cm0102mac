#pragma once
#include "call.hpp"
#include "database_adapter.hpp"
#include "injury_unit_adapter.hpp"

namespace cm::aot::training {
namespace detail {

// Both a club change and a player joining a human manager use this
// two-step lookup. The callee may modify the group between queries.
template <unsigned Cursor, unsigned Keepers, unsigned General>
inline rules::PersonalGroups personal_groups(Call& call, Manager training, Person manager, Word first_return) {
    auto& c = call.cpu;
    const auto kind = [&](Word index, Word back) {
        c.set({{3, training.address}, {4, manager.address}, {5, index}});
        call.manager(0x103d42b0, back);
        c.set(0, ScheduleRecord{c.r(3)}.preset(c));
        return c.r(0);
    };
    rules::PersonalGroups selected;
    for (Word i = 0;; ++i) {
        c.set({{Cursor, i}, {0, i}});
        c.compare(0, i, rules::personal_schedules);
        if (i == rules::personal_schedules) break;
        const auto first = kind(i, first_return);
        c.compare(0, first, 6);
        if (first == 6) {
            selected.keepers = i;
            c.set(Keepers, i);
            continue;
        }
        const auto second = kind(i, first_return + 0x24);
        c.compare(0, second, 1);
        if (second == 1) {
            selected.general = i;
            c.set(General, i);
        }
    }
    return selected;
}

class ManagerMove {
    Call& call;
    guest::Cpu& c;
    Manager training;
    Person manager;
    Word members;

    bool recorded(Person member) {
        c.set(3, c.u32(member.address));
        c.set(0, c.u32(c.r(28)));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        return std::int32_t(c.r(3)) < std::int32_t(c.r(0));
    }
    void roster(Club club, Word back) {
        c.set({{3, club.address}, {4, members}, {5, 0}});
        call.owned<try_modern_database>(0x100d06f0, back);
    }

    void release(Person member) {
        c.compare_logical(0, member.address, 0);
        if (!member.address || !recorded(member)) return;
        // Notify the injury manager even if the player link turns out
        // to be missing. It can replace that link before the next read.
        c.set(3, c.u32(c.r(27)));
        c.set({{4, member.address}, {5, 50}});
        call.owned<try_modern_injury_unit>(0x10187a20, 0x103d28ec);
        const Player player{member.player(c)};
        c.set(3, player.address);
        c.compare_logical(0, player.address, 0);
        if (!player.address) {
            call.report(c.r(31), c.r(30), {0x34c, 0x40, 0x38, 0x103d2910});
            c.set(0, 0);
            c.put8(c.r(29), 0);
            return;
        }
        reset_group(c, training, player);
    }

    void join(Person member, rules::PersonalGroups selected) {
        c.compare_logical(0, member.address, 0);
        if (!member.address) return;
        const Player player{member.player(c)};
        c.set(4, player.address);
        c.compare_logical(0, player.address, 0);
        if (!player.address) return;
        c.compare_logical(0, member.address, 0);
        if (!recorded(member)) return;
        const auto skill = player.goalkeeping(c);
        c.compare(0, skill, 15);
        const bool keeper = rules::starting_group(skill) == 6 && selected.keepers != -1;
        c.set(0, Word(keeper ? selected.keepers : selected.general));
        c.compare(0, std::int32_t(c.r(0)), -1);
        const auto choice = selected.for_player(skill);
        store_group(c, training, player, choice, !keeper && selected.general == -1);

        // Re-fetch the link and selection, since the store can alias either.
        const Player current{member.player(c)};
        c.set({{5, current.address}, {3, training.address}});
        c.set(6, training.assignment_table(c));
        c.set(4, manager.address);
        c.set(0, current.id(c) * Manager::assignment_size);
        c.set(5, c.u8(c.r(6) + c.r(0)));
        call.manager(0x103d42b0, 0x103d2ad8);
        call.schedule(0x103d60e0, 0x103d2adc);
        c.set(5, c.r(3));
        c.set(3, c.u32(c.r(27)));
        c.set(4, member.address);
        call.owned<try_modern_injury_unit>(0x10187a20, 0x103d2aec);
    }

public:
    ManagerMove(Call& call, Manager training, Person manager)
        : call(call), c(call.cpu), training(training), manager(manager), members(c.sp() + 0x60) {}

    void leave(Club club) {
        roster(club, 0x103d28b0);
        for (Word i = 0;; ++i) {
            c.set({{20, members + 4 * i}, {26, i}, {0, i}});
            c.compare(0, i, rules::places);
            if (i == rules::places) break;
            const Person member{c.u32(c.r(20))};
            c.set(19, member.address);
            release(member);
        }
    }
    void arrive(Club club) {
        const auto selected = personal_groups<20, 24, 25>(call, training, manager, 0x103d29c0);
        roster(club, 0x103d2a14);
        for (Word i = 0;; ++i) {
            c.set({{26, members + 4 * i}, {29, i}, {0, i}});
            c.compare(0, i, rules::places);
            if (i == rules::places) break;
            const Person member{c.u32(c.r(26))};
            c.set(30, member.address);
            join(member, selected);
        }
        c.set({{3, training.address}, {4, club.address}, {5, manager.address}});
        call.manager(0x103d2b30, 0x103d2b10);
    }
};
} // namespace detail

inline void change_club(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d2860, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Person manager{c.r(4)};
    const Club previous{c.r(5)}, next{c.r(6)};
    call.save<19>();
    c.compare_logical(0, previous.address, 0);
    c.set(27, c.toc(slot::injuries));
    c.set(28, c.toc(slot::people));
    c.set(21, training.address);
    c.set(29, c.toc(slot::running));
    c.set(22, manager.address);
    c.set(30, c.toc(slot::messages));
    c.set(23, next.address);
    c.set(31, c.toc(slot::literals));
    c.set({{25, 0xffffffff}, {24, 0xffffffff}});
    call.push(0x160);
    detail::ManagerMove move(call, training, manager);
    if (previous.address) move.leave(previous);
    c.compare_logical(0, next.address, 0);
    if (next.address) move.arrive(next);
    call.finish<19>(0x160, c.r(3));
}

} // namespace cm::aot::training
