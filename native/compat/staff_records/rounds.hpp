#pragma once
#include "event.hpp"
#include "comp_util_adapter.hpp"
#include "database_adapter.hpp"
#include "guest_fpu.hpp"
#include "national_teams_adapter.hpp"

namespace cm::aot::staff_records {
struct CompetitionEvent : Event {
    using Event::Event;
    static Word half(Word n) { return Word(std::int16_t(n)); }
    static Word byte(Word n) { return Word(std::int8_t(n)); }
    void manager(Word clubAddress, Word back, unsigned row = 31) {
        c.set(4, c.u32(clubAddress + 144));
        c.set({{3, records.address}, {5, 1}});
        owned<try_modern_staff_records>(0x103883d0, back);
        c.set(row, c.r(3));
        record(c.r(row));
    }
    void points(Word offset, unsigned amount, unsigned row = 31) {
        const Word dest = c.r(row) + offset;
        c.set(0, c.u32(dest));
        addPoints(dest, amount);
    }
    void addPoints(Word dest, unsigned amount) {
        c.set(0, c.r(0) + c.r(amount));
        c.put32(dest, c.r(0));
    }
    void category(Word back, unsigned amount, unsigned row = 31) {
        owned<try_modern_database>(0x100c7d00, back);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        points(c.r(0) ? 200 : 196, amount, row);
    }
    void power(Word back) {
        external(0x10780fc0, back);
        c.set(2, c.u32(c.sp() + 20));
    }
};

// A knockout exit and a failed group stage both retire the team's
// international assignment, even in the absence of a manager. Only
// qualification awards points, in proportion to the signed stage weight.
template<unsigned Kind> struct Round : CompetitionEvent {
    using CompetitionEvent::CompetitionEvent;
    static constexpr bool success = Kind == 3, group = Kind == 7;
    static constexpr unsigned side = success ? 28 : group ? 25 : 30;
    static constexpr unsigned comp = success ? 29 : group ? 26 : 31;
    static constexpr unsigned date = success ? 25 : group ? 29 : 26;
    static constexpr unsigned pool = success ? 27 : group ? 31 : 28;
    static constexpr unsigned queue = group ? 28 : 25;
    static constexpr Word frame = success ? 0xe0 : 0xc0, offset = 0x60;
    static constexpr unsigned first = group ? 24 : 23;

    void start() {
        save<first>();
        c.set(side, c.r(4));
        record(c.r(side));
        if constexpr (!success) c.set(queue, c.toc(-0x7a64));
        c.set(date, c.toc(-0x7b80));
        if constexpr (success) {
            c.set(26, c.toc(-0x7ba8));
            c.set(31, records.address);
            c.set(27, c.toc(-0x4d94));
            c.set({{29, c.r(5)}, {23, c.r(6)}, {24, c.r(7)}, {30, c.r(8)}});
        } else {
            c.set(group ? 24 : 29, records.address);
            c.set(pool - 1, c.toc(-0x7ba8));
            c.set(comp, c.r(5));
            c.set(pool, c.toc(-0x4d94));
            c.set(group ? 27 : 23, c.r(6));
            if constexpr (!group) c.set(24, c.r(7));
        }
        push(frame);
    }
    void note() {
        initialize(success ? 0x10384598 : group ? 0x103848b4 : 0x10384778, offset);
        header(c.r(date), Kind, offset, comp);
        indirect(c.r(side), at(offset) + club);
        c.set(3, c.r(comp) ? c.u32(c.r(comp)) : Word(-1));
        c.set(0, half(c.r(group ? 27 : 23)));
        c.put32(at(offset) + data, c.r(3));
        if constexpr (!group) c.set(3, c.r(24));
        c.put32(at(offset) + data + 4, c.r(0));
        if constexpr (!group) {
            owned<try_modern_comp_util>(0x104648c0, success ? 0x103845e8 : 0x103847c8);
            c.set(0, half(c.r(3)));
            c.put32(at(offset) + data + 8, c.r(0));
        }
        c.set(4, c.u32(c.r(side) + 144));
        c.compare_logical(0, c.r(4), 0);
        if (c.r(4)) {
            c.set({{3, records.address}, {5, at(offset)}});
            append(success ? 0x10384608 : group ? 0x10384914 : 0x103847e8);
            if constexpr (success) reward();
        }
    }
    void reward() {
        manager(c.r(side), 0x10384618);
        if (!c.r(31)) return;
        // The history can encode a missing competition as -1. The
        // original still reads its reputation when a manager row exists.
        c.set(3, Word(c.i16(c.r(comp) + 24)));
        c.set(0, 0x43300000);
        c.set(4, c.toc(-0x4d98));
        c.set(3, c.r(3) ^ 0x80000000);
        c.put32(at(0xa8), c.r(0));
        c.set_f(1, c.f64(c.r(4) + 24));
        c.put32(at(0xac), c.r(3));
        c.set_f(2, c.f64(c.r(4) + 64));
        c.set_f(0, c.f64(at(0xa8)));
        guest::Fpu fp(c);
        c.set_f(1, fp.fsub(c.f(0), c.f(1)));
        power(0x1038464c);
        c.set(3, byte(c.r(30)) ^ 0x80000000);
        c.set(0, 0x43300000);
        c.set(4, c.toc(-0x4d98));
        c.put32(at(0xa4), c.r(3));
        c.set(3, c.r(side));
        c.set_f(2, c.f64(c.r(4) + 24));
        c.put32(at(0xa0), c.r(0));
        c.set(0, c.u32(c.r(31) + 192));
        c.set_f(0, c.f64(at(0xa0)));
        c.set_f(0, fp.fsub(c.f(0), c.f(2)));
        c.set_f(0, fp.fmul(c.f(0), c.f(1)));
        c.put64(at(0x98), fp.fctiwz(0, c.f(0)));
        c.set(25, c.u32(at(0x9c)));
        addPoints(c.r(31) + 192, 25);
        points(212, 25);
        category(0x103846a4, 25);
    }
    void retire() {
        c.set(3, c.u32(c.r(queue)));
        c.set(4, c.r(comp));
        owned<try_modern_national_teams>(0x102aed80, group ? 0x10384920 : 0x103847f4);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        if (c.r(0)) {
            c.set(3, c.u32(c.r(queue)));
            c.set({{4, c.r(side)}, {5, c.r(comp)}});
            owned<try_modern_national_teams>(0x102b7140, group ? 0x10384938 : 0x1038480c);
        }
    }
    void run() {
        start();
        if (!c.r(side)) {
            alert(pool, pool - 1, {success ? 0x703u : group ? 0x768u : 0x73bu, 0x40, 0x38,
                                   success ? 0x10384550u : group ? 0x1038486cu : 0x10384730u});
            stop(3, false);
        } else {
            note();
            if constexpr (!success) retire();
        }
        finish<first>(frame, c.r(3));
    }
};
inline void qualify(State& s, Port* p) { Round<3>(s, 0x10384500, p).run(); }
inline void knockedOut(State& s, Port* p) { Round<4>(s, 0x103846e0, p).run(); }
inline void groupExit(State& s, Port* p) { Round<7>(s, 0x10384820, p).run(); }
} // namespace cm::aot::staff_records
