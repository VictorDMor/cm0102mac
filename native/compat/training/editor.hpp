#pragma once
#include "call.hpp"
#include "database_adapter.hpp"
#include "injury_unit_adapter.hpp"

namespace cm::aot::training {

// Copy the coach grid to a session, or apply the edited grid and
// recalculate the club's assignments. BlockMoveData takes source first.
inline void read_coaches(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d3eb0, services);
    auto& c = call.cpu;
    const auto output = c.r(5);
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(slot::literals));
    call.spill(30);
    c.set(30, c.toc(slot::messages));
    call.spill(29);
    c.set(29, output);
    call.push(0x70);
    call.manager(0x103d5d50, 0x103d3ed8);
    c.compare_logical(0, c.r(3), 0);
    if (!c.r(3)) {
        call.report(c.r(31), c.r(30), {0x602, 0x40, 0x38, 0x103d3ef8});
        call.stop();
    } else {
        c.set({{4, output}, {5, Manager::record_size}});
        call.external(0x1077fc28, 0x103d3f44);
        c.set(2, c.u32(c.sp() + 0x14));
    }
    call.restore<29>(0x70, c.r(3));
}

inline void apply_coaches(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d27a0, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Person manager{c.r(4)};
    const auto input = c.r(5);
    call.save<27>();
    c.set(30, c.toc(slot::messages));
    c.set(27, training.address);
    c.set(31, c.toc(slot::literals));
    c.set({{28, manager.address}, {29, input}});
    call.push(0x80);
    call.manager(0x103d5d50, 0x103d27c8);
    c.set(4, c.r(3));
    call.record(c.r(4));
    if (!c.r(4)) {
        call.report(c.r(31), c.r(30), {0x31a, 0x40, 0x38, 0x103d27e8});
        call.stop();
    } else {
        c.set({{3, input}, {5, Manager::record_size}});
        call.external(0x1077fc28, 0x103d2834);
        c.set(2, c.u32(c.sp() + 0x14));
        c.set(4, manager.employer(c));
        c.set({{3, training.address}, {5, manager.address}});
        call.manager(0x103d2b30, 0x103d2848);
    }
    call.finish<27>(0x80, c.r(3));
}

// The editor keeps the 50 source slots. For a missing or ineligible
// member it clears just the pointer, preserving the old choice and padding.
inline void read_squad(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d3ce0, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Club club{c.r(4)};
    const Word output = c.r(5);
    call.save<20>();
    c.set(23, club.address);
    call.record(club.address);
    c.set(27, c.toc(slot::people));
    c.set(28, c.toc(slot::running));
    c.set(22, training.address);
    c.set(29, c.toc(slot::messages));
    c.set(24, output);
    c.set(30, c.toc(slot::literals));
    call.push(0x180);
    if (!club.address) {
        call.report(c.r(30), c.r(29), {0x5c7, 0x68, 0x40, 0x103d3d28});
        c.set(0, 0);
        c.put8(c.r(28), 0);
        return call.finish<20>(0x180, c.r(3));
    }

    c.set({{3, club.address}, {4, 0}, {5, 1}});
    call.owned<try_modern_database>(0x100ce320, 0x103d3d74);
    const auto affiliate = c.r(3);
    const auto members = c.sp() + 0x88;
    c.set({{31, affiliate}, {3, club.address}, {4, members}, {5, 0}});
    call.owned<try_modern_database>(0x100d06f0, 0x103d3d88);
    c.set({{20, output}, {21, members}, {25, 0}, {26, 0}});
    const auto include = [&](Person member) {
        c.compare_logical(0, member.address, 0);
        if (!member.address) return false;
        c.set(3, c.u32(member.address));
        c.set(0, c.u32(c.r(27)));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        if (std::int32_t(c.r(3)) >= std::int32_t(c.r(0))) return false;
        c.set(0, member.player(c));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) {
            call.report(c.r(30), c.r(29), {0x5dd, 0x48, 0x38, 0x103d3de4});
            c.set(0, 0);
            c.put8(c.r(28), 0);
            return false;
        }
        const auto employer = member.employer(c);
        c.set(0, employer);
        c.compare_logical(0, employer, club.address);
        if (employer != club.address) {
            c.compare_logical(0, affiliate, 0);
            if (affiliate) c.compare_logical(0, affiliate, employer);
        }
        return rules::listed_for(employer, club.address, affiliate);
    };
    for (Word i = 0;; ++i) {
        c.set(0, i);
        c.compare(0, i, rules::places);
        if (i == rules::places) break;
        const Person member{c.u32(members + 4 * i)};
        c.set(4, member.address);
        const auto row = output + 8 * i;
        if (include(member)) {
            c.set(5, row);
            c.put32(row, member.address);
            c.set(3, member.player(c));
            c.set(4, training.assignment_table(c));
            c.set(0, c.u32(c.r(3)) * Manager::assignment_size);
            c.set(0, c.u8(c.r(4) + c.r(0)));
            c.put8(row + 4, c.r(0));
        } else {
            c.set(0, 0);
            c.put32(row, 0);
        }
        c.set({{21, members + 4 * (i + 1)}, {26, 8 * (i + 1)}, {20, row + 8}, {25, i + 1}});
    }
    call.finish<20>(0x180, c.r(3));
}

inline void assign_player(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d2690, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Person person{c.r(4)};
    const Word choice = c.r(5);
    call.save<27>();
    c.set(28, person.address);
    call.record(person.address);
    c.set(31, c.toc(slot::messages));
    c.set(30, c.toc(slot::literals));
    c.set({{27, training.address}, {29, choice}});
    call.push(0x80);
    if (person.address) {
        c.set(5, person.player(c));
        c.compare_logical(0, c.r(5), 0);
    }
    if (!person.address || !c.r(5)) {
        call.report(c.r(30), c.r(31), {0x2eb, 0x40, 0x38, 0x103d26dc});
        call.stop();
        return call.finish<27>(0x80, c.r(3));
    }

    const auto player = c.u32(c.r(5));
    c.set({{0, player}, {5, Word(std::int8_t(choice))}});
    const auto table = training.assignment_table(c);
    const auto offset = player * Manager::assignment_size;
    c.set({{30, table}, {31, offset}});
    const auto previous = c.i8(table + offset);
    c.set(0, Word(previous));
    c.compare(0, std::int8_t(choice), previous);
    // Finish the old programme first. The subsequent write still targets
    // the original row, even if the daily update changed the table.
    if (previous != std::int8_t(choice)) {
        c.set(5, 0);
        call.manager(0x103d0990, 0x103d2744);
        c.put8(table + offset, choice);
    }
    c.set({{3, training.address}, {4, person.address}});
    call.manager(0x103d4390, 0x103d2754);
    call.external(0x103d60e0, 0x103d2758);
    c.set(6, c.toc(slot::injuries));
    c.set({{5, c.r(3)}, {4, person.address}});
    c.set(3, c.u32(c.r(6)));
    call.owned<try_modern_injury_unit>(0x10187a20, 0x103d276c);
    c.set({{3, training.address}, {4, person.address}});
    call.manager(0x103d4ff0, 0x103d2778);
    c.set(3, training.address);
    call.manager(0x103d5c60, 0x103d2780);
    call.finish<27>(0x80, c.r(3));
}

} // namespace cm::aot::training
