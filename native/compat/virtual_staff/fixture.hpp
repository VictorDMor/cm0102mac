#pragma once
#include "release.hpp"
#include "database_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "engine/virtual_staff/matches.hpp"
#include <bit>

namespace cm::aot::virtual_staff {
struct MatchSetup {
    Call& call;
    guest::Cpu& c;
    Fixture fixture;
    using Side = rules::Side;

    bool registered() {
        call.rewind(c.r(26));
        for (;;) {
            c.s.step(0x104300d4);
            call.next(c.r(26), 0x104300dc);
            c.compare_logical(0, c.r(3), 0);
            if (!c.r(3)) return false;
            c.set(0, c.u32(c.r(3)));
            c.compare_logical(0, fixture.address, c.r(0));
            if (c.r(0) == fixture.address) return true;
        }
    }
    void reserve_slot() {
        const auto given = std::int16_t(c.r(28));
        c.set(0, Word(given));
        c.compare(0, given, -1);
        const auto managed = [&](Side side) {
            const bool home = side == Side::home;
            c.set(3, fixture.team(c, home));
            c.set({{4, 0}, {5, 1}, {6, 0}, {7, 0}});
            call.owned<try_modern_human_manager>(0x1014c2e0, home ? 0x10430108 : 0x10430148);
            call.byte(3);
            return c.r(0) != 0;
        };
        const auto reservation = [&](Side side) {
            const bool home = side == Side::home;
            c.set(3, fixture.team(c, home));
            call.owned<try_modern_database>(0x100c96e0, home ? 0x10430118 : 0x10430158);
            c.set(3, c.u32(c.r(3)));
            c.set(0, c.u32(c.r(25)));
            const auto slot = rules::reservation_index(c.r(0), c.r(3));
            c.set(3, c.r(0) - c.r(3));
            c.set(0, c.r(3) - 1);
            return slot;
        };
        const auto chosen = rules::choose_slot(given, managed, reservation);
        // Leave the high half of an explicit argument live for the
        // two child calls. The list record stores only its signed half.
        if (given == -1) c.set(28, Word(chosen));
    }
    void fill(Side side) {
        const bool home = side == Side::home;
        c.set({{3, c.r(26)}, {4, c.r(28)}, {5, 1}, {6, home}});
        call.bases(home ? 0x10430190 : 0x104301d8);
        c.set(0, fixture.status(c, home));
        c.set(3, c.r(26));
        c.set(4, fixture.team(c, home));
        c.set(7, fixture.address);
        c.set(0, Word(std::int8_t(c.r(0))));
        c.set(5, c.u32(c.sp() + 0x3c));
        c.set(0, Word(std::countl_zero(c.r(0))));
        c.set(6, c.u32(c.sp() + 0x38));
        c.set(0, c.r(0) >> 5);
        c.set(8, c.r(0));
        call.staff(0x10430bc0, home ? 0x104301bc : 0x10430204);
    }
    void publish() {
        // The eight-byte record carries two unwritten bytes from this
        // frame. Allocation failure does not suppress the squad check.
        c.put32(c.sp() + 0x48, fixture.address);
        c.set({{3, c.r(26) + Manager::matches}, {4, c.sp() + 0x48}, {5, 8}});
        c.put16(c.sp() + 0x4c, c.r(28));
        call.list(0x10738d10, 0x1043021c);
    }
    bool retry() {
        call.byte(29);
        c.set({{6, 0}, {7, 0}});
        return c.r(0) != 0;
    }
    void count(bool home) {
        c.set(3, fixture.team(c, home));
        c.set(0, c.r(4) + generated_squads::squad_list);
        c.set(0, c.u32(c.r(3) + c.r(0)));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) {
            const auto reg = home ? 6u : 7u;
            c.set(0, c.r(reg) + 1);
            c.set(reg, c.r(0));
        }
    }
    bool enough() {
        c.set({{5, 0}, {4, 0}});
        for (Word i = 0;; ++i) {
            c.s.step(0x10430278);
            c.set(0, i);
            c.compare(0, std::int32_t(i), rules::squad_places);
            if (i == rules::squad_places) break;
            count(true);
            count(false);
            c.set({{4, c.r(4) + 4}, {5, i + 1}});
        }
        for (auto reg : {6, 7}) {
            c.set(0, c.r(reg));
            c.compare(0, std::int32_t(c.r(0)), rules::minimum_squad);
            if (c.r(0) < rules::minimum_squad) return false;
        }
        return true;
    }
    void report() {
        call.alert({0xc3, 0x50, 0x40, 0x104302b4});
        c.set(5, c.toc(slot::running));
        c.set({{0, 0}, {3, c.r(26)}, {4, fixture.address}});
        c.put8(c.r(5), 0);
    }
    void discard() { call.staff(0x10430550, 0x104302fc); }
    void rebuild() {
        c.set({{3, c.r(26)}, {4, fixture.address}, {5, c.r(28)}, {6, 1}});
        call.staff(0x10430090, 0x10430310);
    }
};

inline void prepare_match(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10430090, services);
    auto& c = call.cpu;
    call.save<25>();
    c.set(30, c.toc(slot::messages));
    c.set(26, c.r(3));
    c.set(25, c.toc(slot::people));
    c.set(27, c.r(4));
    c.set(31, c.toc(slot::texts));
    c.set({{28, c.r(5)}, {29, c.r(6)}});
    call.push(0x90);
    MatchSetup match{call, c, Fixture{c.r(27)}};
    rules::prepare_match(match);
    call.finish<25>(0x90, c.r(3));
}
} // namespace cm::aot::virtual_staff
