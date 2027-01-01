#pragma once
#include "lifecycle.hpp"
#include "guest_fpu.hpp"
#include "shortlist_manager_adapter.hpp"

namespace cm::aot::award_base {
struct Recognition : Call {
    using Call::Call;
    guest::Cpu& c = cpu;
    static constexpr Word player = 20, nonPlayer = 28;
    static constexpr Word home = 8, current = 10, world = 12;
    Word staff() const { return c.r(9); }
    Word localWeight() const { return Word(std::int16_t(c.r(5))); }
    Word globalWeight() const { return Word(std::int16_t(c.r(6))); }

    // A player's bonus is additive, followed by a floor. The signed
    // short is written and reloaded before applying the upper limit.
    // Keep both conversion slots because the caller can reuse the stack.
    void add(Word address, Word old, Word out) {
        guest::Fpu fp(c);
        c.set_f(0, fp.fsub(c.f(0), c.f(1)));
        c.set_f(0, fp.fmul(c.f(2), c.f(0)));
        c.put64(out, fp.fctiwz(0, c.f(0)));
        c.set(0, c.u32(out + 4));
        c.set(0, old + c.r(0));
        c.put16(address, c.r(0));
    }

    void cap(unsigned reg, Word field) {
        c.set(reg, c.u32(staff() + player));
        const auto at = c.r(reg) + field;
        c.set(0, Word(c.i16(at)));
        c.compare(0, Int(c.r(0)), 10000);
        if (Int(c.r(0)) > 10000) {
            c.set(0, 10000);
            c.put16(at, c.r(0));
        }
    }

    void worldwide() {
        const auto in = c.sp() + 0x40;
        c.set({{7, globalWeight() ^ 0x80000000u}, {0, 0x43300000}});
        c.put32(in, c.r(0));
        c.set_f(1, c.f64(c.r(3) + 24));
        c.put32(in + 4, c.r(7));
        c.set_f(2, c.f64(c.r(3)));
        c.set_f(0, c.f64(in));
        const auto at = c.r(10) + world;
        c.set(7, Word(c.i16(at)));
        add(at, c.r(7), c.sp() + 0x38);
        cap(7, world);
        c.set(7, c.u32(staff() + player));
        c.set({{0, globalWeight()}, {8, c.r(6)}});
        c.set(10, Word(c.i16(c.r(7) + world)));
        c.compare(0, Int(c.r(10)), Int(c.r(0)));
        if (Int(c.r(10)) > Int(c.r(0))) c.set(8, c.r(10));
        c.compare_logical(0, c.r(4), 0);
        c.put16(c.r(7) + world, c.r(8));
    }

    bool domestic(unsigned reg) {
        if (!c.r(4)) return false;
        c.set(reg, c.u32(c.r(4) + 44));
        c.set(0, c.u32(staff() + 12));
        c.compare_logical(0, c.r(reg), c.r(0));
        return c.r(reg) == c.r(0);
    }

    // Both other fields use the same pair of stack slots. Home abroad
    // uses a quarter of the usual rate on the sum of both weights.
    void increase(Word field, Word points, Word rate, unsigned reg) {
        const auto in = c.sp() + 0x38;
        c.set({{0, 0x43300000}, {4, points ^ 0x80000000u}});
        c.set(6, c.u32(staff() + player));
        c.put32(in + 4, c.r(4));
        c.set_f(1, c.f64(c.r(3) + 24));
        c.put32(in, c.r(0));
        c.set_f(2, c.f64(c.r(3) + rate));
        c.set_f(0, c.f64(in));
        const auto at = c.r(6) + field;
        c.set(reg, Word(c.i16(at)));
        add(at, c.r(reg), c.sp() + 0x40);
        cap(reg, field);
    }

    static Word rounded(Word value) { return value + (value >> 31); }
    Word half(Word value) {
        carry(value, 1);
        return Word(Int(value) >> 1);
    }
    void domesticFloor(unsigned profile, Word field) {
        c.set(0, localWeight());
        c.set(6, c.r(5));
        const auto at = c.r(profile) + field;
        c.set(7, Word(c.i16(at)));
        c.compare(0, Int(c.r(7)), Int(c.r(0)));
        if (Int(c.r(7)) > Int(c.r(0))) c.set(6, c.r(7));
        c.put16(at, c.r(6));
    }

    // The foreign floor is the sum of two separately truncated halves.
    // For odd weights this can differ from halving their sum.
    void foreignFloor(Word at, unsigned local) {
        c.set(0, c.r(local) + c.r(0));
        c.compare(0, Int(c.r(7)), Int(c.r(0)));
        if (Int(c.r(7)) > Int(c.r(0))) c.set(0, c.r(7));
        c.put16(at, c.r(0));
    }

    void playerAward() {
        worldwide();
        if (domestic(4)) {
            increase(home, localWeight(), 8, 4);
            c.set(4, c.u32(staff() + player));
            domesticFloor(4, home);
        } else {
            c.set({{8, localWeight()}, {7, globalWeight()}});
            increase(home, c.r(8) + c.r(7), 16, 4);
            c.set({{4, rounded(c.r(8))}, {0, c.r(7) >> 31}});
            c.set(6, c.u32(staff() + player));
            c.set(0, c.r(0) + c.r(7));
            c.set(4, half(c.r(4)));
            c.set(7, Word(c.i16(c.r(6) + home)));
            c.set(0, half(c.r(0)));
            foreignFloor(c.r(6) + home, 4);
        }
        increase(current, localWeight(), 8, 3);
        c.set(3, c.u32(staff() + player));
        c.set(0, localWeight());
        c.set(4, Word(c.i16(c.r(3) + current)));
        c.compare(0, Int(c.r(4)), Int(c.r(0)));
        if (Int(c.r(4)) > Int(c.r(0))) c.set(5, c.r(4));
        c.put16(c.r(3) + current, c.r(5));

        c.set(3, c.toc(-0x7b40));
        c.set(3, c.u32(c.r(3)));
        c.set(3, c.u32(c.r(3) + 0x988));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            c.set({{4, staff()}, {5, 1}});
            owned<try_modern_shortlist_manager>(0x10363ca0, 0x10435ebc);
        }
    }

    void boardRow(unsigned manager, unsigned result) {
        c.set(0, c.u32(c.r(4)));
        c.set(3, c.u32(c.r(manager)));
        c.set(0, c.r(0) * 76);
        c.set(result, c.r(3) + c.r(0));
    }

    // The board bonus is independent of prize weights and podium rank.
    // Recompute the row on each access, even after a capped write.
    void boardAward() {
        c.compare_logical(0, c.r(4), 0);
        c.set(6, c.u32(c.r(8)));
        if (c.r(4)) {
            boardRow(6, 5);
            c.set(3, Word(c.i16(c.r(5) + 6)));
            c.set(0, c.r(3) + 1000);
            c.put16(c.r(5) + 6, c.r(0));
            boardRow(6, 5);
            c.set(3, Word(c.i16(c.r(5) + 6)));
            c.compare(0, Int(c.r(3)), 1);
            if (Int(c.r(3)) < 1) c.set(0, 1);
            else {
                c.compare(0, Int(c.r(3)), 10000);
                c.set(0, Int(c.r(3)) > 10000 ? 10000 : c.r(3));
            }
            c.put16(c.r(5) + 6, c.r(0));
        }
        c.compare_logical(0, c.r(4), 0);
        c.set(5, c.u32(c.r(8)));
        if (c.r(4)) {
            boardRow(5, 3);
            c.set(0, Word(c.i16(c.r(3) + 6)));
        } else c.set(0, 0);
        c.compare(0, Int(c.r(0)), 6500);
        if (Int(c.r(0)) >= 6500) return;
        c.compare_logical(0, c.r(4), 0);
        if (c.r(4)) {
            c.set(0, c.u32(c.r(4)));
            c.set(4, 6500);
            c.set(3, c.u32(c.r(5)));
            c.set(0, c.r(0) * 76);
            c.set(3, c.r(3) + c.r(0));
            c.put16(c.r(3) + 6, 6500);
        }
    }

    // Non-players receive the same floors without the additive part.
    void managerAward() {
        c.set(7, Word(c.i16(c.r(10) + 44)));
        c.set({{0, globalWeight()}, {3, c.r(6)}});
        c.compare(0, Int(c.r(7)), Int(c.r(0)));
        if (Int(c.r(7)) > Int(c.r(0))) c.set(3, c.r(7));
        c.compare_logical(0, c.r(4), 0);
        c.put16(c.r(10) + 44, c.r(3));
        if (domestic(3)) {
            c.set(3, c.u32(staff() + nonPlayer));
            domesticFloor(3, 40);
        } else {
            c.set({{7, localWeight()}, {3, globalWeight()}});
            c.set(0, c.r(7) >> 31);
            c.set(10, c.u32(staff() + nonPlayer));
            c.set({{6, c.r(0) + c.r(7)}, {0, c.r(3) >> 31}});
            c.set(7, Word(c.i16(c.r(10) + 40)));
            c.set(6, half(c.r(6)));
            c.set(0, half(c.r(0) + c.r(3)));
            foreignFloor(c.r(10) + 40, 6);
        }
        c.set(3, c.u32(staff() + nonPlayer));
        c.set(0, localWeight());
        c.set(6, Word(c.i16(c.r(3) + 42)));
        c.compare(0, Int(c.r(6)), Int(c.r(0)));
        if (Int(c.r(6)) > Int(c.r(0))) c.set(5, c.r(6));
        c.put16(c.r(3) + 42, c.r(5));
        boardAward();
    }

    bool playerPrize() {
        c.set(0, Word(std::int8_t(c.r(7))));
        record(c.r(0));
        return c.r(0) != 0;
    }

    void run() {
        save<32>();
        c.set(9, c.r(3));
        save_link();
        c.set(8, c.toc(-0x79f0));
        allocate_frame(0x50);
        c.set(10, c.u32(staff() + player));
        c.set(3, c.toc(-0x4a88));
        c.compare_logical(0, c.r(10), 0);
        if (c.r(10) && playerPrize()) playerAward();
        else {
            c.set(10, c.u32(staff() + nonPlayer));
            c.compare_logical(0, c.r(10), 0);
            if (c.r(10) && !playerPrize()) managerAward();
        }
        restore<32>(0x50);
    }
};

inline void recognize(State& s, Port* port) { Recognition(s, 0x10435c50, port).run(); }
} // namespace cm::aot::award_base
