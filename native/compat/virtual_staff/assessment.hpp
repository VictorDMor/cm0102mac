#pragma once
#include "call.hpp"
#include "engine/virtual_staff/assessment.hpp"
#include "play_stretch.hpp"
#include "allocator_adapter.hpp"
#include "database_adapter.hpp"
#include "discipline_adapter.hpp"
#include "injury_unit_adapter.hpp"
#include "national_teams_adapter.hpp"

namespace cm::aot::virtual_staff {
struct Assessment {
    Call& call;
    guest::Cpu& c;
    Word team;

    template <Word Entry> void allocation(Word back) {
        auto& s = c.s;
        call.service<Entry, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
    }
    bool in_range(Word target, Word back) {
        c.set(3, team);
        call.owned<try_modern_database>(target, back);
        call.byte(3);
        return c.r(0) != 0;
    }
    void initialize() {
        const bool alternate = in_range(0x100c7d00, 0x10430968) && !in_range(0x100ce250, 0x10430978);
        c.set({{0, alternate}, {15, alternate}});
        c.put8(c.sp() + 0x38, alternate);
        c.set({{3, rules::position_count}, {4, 1}});
        allocation<0x10775200>(0x104309a8);
        c.set({{16, team + generated_squads::squad_list}, {21, c.r(3)}, {17, 0}});
    }
    Word person() const { return c.u32(c.r(16)); }
    bool empty() const { return !c.r(5); }
    bool withdraw_temporary() {
        if (!call.temporary(c.r(16), 27)) return false;
        call.detach(team, c.r(16), 0x104309f0, 26);
        c.set(0, 0);
        c.put32(c.r(16), 0);
        return true;
    }
    bool unavailable() {
        c.set(3, c.u32(c.r(25)));
        c.set({{4, c.r(5)}, {5, c.r(24)}, {6, team}, {7, 0}, {8, 0}, {19, c.r(19) + 1}});
        call.owned<try_modern_national_teams>(0x102b7c70, 0x10430a34);
        c.compare_logical(0, c.r(3), 0);
        return c.r(3) != 0;
    }
    bool belongs() {
        if (in_range(0x100c7d00, 0x10430a44)) return true;
        c.set(3, person());
        c.set(0, c.u32(c.r(3) + 0x24));
        c.compare_logical(0, c.r(0), team);
        return team == c.r(0);
    }
    void count_selection() {
        call.byte(15);
        const auto mask = c.r(0) ? 4u : 1u;
        c.set(3, person());
        c.set(0, c.u8(c.r(3) + 0x6a) & mask);
        call.record(c.r(0));
        if (c.r(0)) c.set(18, c.r(18) + 1);
    }
    bool injured() {
        c.set(3, c.u32(c.r(23)));
        c.set(4, person());
        call.owned<try_modern_injury_unit>(0x10187680, 0x10430a9c);
        const auto condition = std::int8_t(c.r(3));
        c.set(0, Word(condition));
        c.compare(0, condition, 2);
        return condition == 2;
    }
    bool suspended() {
        const auto game = c.r(30);
        c.compare_logical(0, game, 0);
        if (!game) return false;
        c.set(0, c.u32(game));
        c.compare(0, std::int32_t(c.r(0)), -2);
        if (c.r(0) == 0xfffffffeu) return false;
        c.set(3, c.u32(c.r(22)));
        c.set(6, 1);
        c.set(4, person());
        c.set(7, 0);
        c.set(5, c.u32(game + 0x14));
        call.owned<try_modern_discipline>(0x100e7920, 0x10430ad4);
        call.byte(3);
        return c.r(0) != 0;
    }
    void count_position() {
        c.set(4, person());
        c.set(3, c.r(28));
        call.staff(0x10431260, 0x10430ae8);
        const auto role = std::int8_t(c.r(3));
        c.set(4, Word(role));
        c.compare(0, role, -1);
        if (role != -1) {
            const auto at = c.r(21) + c.r(4);
            c.set(3, c.u8(at));
            c.set(0, c.r(3) + 1);
            c.put8(at, c.r(0));
        }
        c.set(20, c.r(20) + 1);
    }

    bool output(unsigned reg) {
        c.compare_logical(0, c.r(reg), 0);
        return c.r(reg) != 0;
    }
    void publish() {
        if (output(31)) c.put32(c.r(31), c.r(21));
        // A previous result may overwrite the saved destination.
        c.set(0, c.u32(c.sp() + 0xbc));
        if (output(0)) {
            c.set(3, c.r(0));
            c.put8(c.r(3), c.r(20));
        }
        if (output(14)) c.put8(c.r(14), c.r(19));
        if (output(13)) c.put8(c.r(13), c.r(18));
    }
    unsigned available() {
        c.set(0, c.r(20));
        c.compare(0, std::int32_t(c.r(0)), rules::minimum_available);
        return c.r(0);
    }
    bool enough_keepers() {
        c.set(0, c.u8(c.sp() + 0x38));
        c.set(3, c.u8(c.r(21)));
        c.set(0, Word(std::int8_t(c.r(0))) * 8);
        c.set(3, Word(std::int8_t(c.r(3))));
        c.set(0, Word(c.i8(c.r(28) + c.r(0))));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        return std::int32_t(c.r(3)) >= std::int32_t(c.r(0));
    }
    void finish() {
        publish();
        const bool complete = rules::complete(*this);
        if (!output(31)) {
            c.set(3, c.r(21));
            allocation<0x10775170>(complete ? 0x10430ba8 : 0x10430b90);
        }
        call.finish<13>(0x90, 1);
    }
};

inline void assess(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10430910, services);
    auto& c = call.cpu;
    call.save<13>();
    c.set({{29, c.r(4)}, {28, c.r(3)}});
    c.set(22, c.toc(slot::discipline));
    c.set(30, c.r(6));
    c.set(23, c.toc(slot::injuries));
    c.set(31, c.r(7));
    c.set(24, c.toc(slot::date));
    c.set(14, c.r(9));
    c.set(25, c.toc(slot::national));
    c.set(13, c.r(10));
    c.set(26, c.toc(slot::tactics));
    c.set(3, c.r(29));
    c.set(27, c.toc(slot::people));
    c.set({{20, 0}, {19, 0}, {18, 0}});
    call.push(0x90);
    c.put32(c.sp() + 0xbc, c.r(8));
    Assessment squad{call, c, c.r(29)};
    squad.initialize();
    for (Word i = 0;; ++i) {
        s.step(0x10430b0c);
        c.set(0, i);
        c.compare(0, std::int32_t(i), rules::squad_places);
        if (i == rules::squad_places) break;
        rules::assess_player(squad);
        c.set({{17, i + 1}, {16, c.r(16) + 4}});
    }
    squad.finish();
}
} // namespace cm::aot::virtual_staff
