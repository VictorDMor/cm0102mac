#pragma once
#include "records.hpp"
#include "comp_adapter.hpp"
#include "database_adapter.hpp"
#include "rule_fixes.hpp"

namespace cm::aot::staff_records {
struct Result : Method {
    using Method::Method;
    static constexpr Word played = 148, wins = 150, draws = 152, losses = 154, scored = 156, conceded = 160;
    static constexpr Word total = 192, clubYear = 196, nationYear = 200, month = 212, leagueMonth = 216;
    static constexpr Word home = 28, away = 32;
    Word match() const { return c.r(25); }
    Word row(bool visitor) const { return c.r(visitor ? 29 : 30); }
    static Word byte(Word x) { return Word(std::int8_t(x)); }

    void managers() {
        c.set(4, c.u32(match() + home));
        c.set(4, c.u32(c.r(4) + 144));
        c.compare_logical(0, c.r(4), 0);
        if (c.r(4)) {
            c.set(5, 1);
            owned<try_modern_staff_records>(0x103883d0, 0x10381684);
            c.set(30, c.r(3));
        }
        c.set(3, c.u32(match() + away));
        c.set(4, c.u32(c.r(3) + 144));
        c.compare_logical(0, c.r(4), 0);
        if (c.r(4)) {
            c.set({{3, records.address}, {5, 1}});
            owned<try_modern_staff_records>(0x103883d0, 0x103816a4);
            c.set(29, c.r(3));
        }
    }

    bool present(bool visitor) {
        c.compare_logical(0, row(visitor), 0);
        return row(visitor);
    }
    void count(bool visitor, Word field) {
        if (!present(visitor)) return;
        const Word at = row(visitor) + field;
        c.set(3, Word(c.i16(at)));
        c.set(0, c.r(3) + 1);
        c.put16(at, c.r(0));
    }
    void goals(Word from, Word at) {
        c.set(0, c.u8(from));
        c.set(3, c.u32(at));
        c.set(0, c.r(3) + byte(c.r(0)));
        c.put32(at, c.r(0));
    }
    void score() {
        count(false, played);
        count(true, played);
        c.set(0, c.u8(match() + 71));
        c.set(3, byte(c.r(0)));
        c.compare(0, Int(c.r(3)), -1);
        const bool alternate = c.r(3) != Word(-1);
        const auto pair = match() + (alternate ? 71 : 67);
        if (present(false)) {
            if (alternate) {
                c.set(0, c.u32(row(false) + scored));
                c.set(0, c.r(0) + c.r(3));
                c.put32(row(false) + scored, c.r(0));
            } else goals(pair, row(false) + scored);
            goals(pair + 1, row(false) + conceded);
        }
        if (present(true)) {
            goals(pair + 1, row(true) + scored);
            goals(pair, row(true) + conceded);
        }

        // Re-read the selected pair after the two goal totals.
        c.set(3, c.u8(pair));
        c.set(0, c.u8(pair + 1));
        c.set({{3, byte(c.r(3))}, {0, byte(c.r(0))}});
        c.compare(0, Int(c.r(3)), Int(c.r(0)));
        if (Int(c.r(3)) == Int(c.r(0))) {
            c.set({{28, 300}, {27, 300}});
            count(false, draws);
            count(true, draws);
        } else {
            const bool awayWin = Int(c.r(3)) < Int(c.r(0));
            c.set(awayWin ? 27 : 28, 900);
            count(awayWin, wins);
            count(!awayWin, losses);
        }
    }

    void stage(bool visitor) {
        c.set(0, c.u32(match()));
        c.set(4, match());
        c.set(3, c.u32(c.r(31)));
        c.set({{6, c.sp() + 0x38}, {0, c.r(0) * 4}, {5, Word(visitor)}});
        c.set(3, c.u32(c.r(3) + c.r(0)));
        owned<try_modern_comp>(0x10451ca0, visitor ? 0x10381a4c : 0x1038191c);
    }

    // The reputation factor is truncated before weighting. All products
    // wrap at 32 bits before the final signed division by 100000.
    Word weight(bool visitor) {
        const Word stats = c.r(26) + (visitor ? 0x664 : 0);
        c.set(10, c.u8(stats + 0x129));
        c.set(8, 0x10620000);
        c.set(5, c.u8(stats + 0x120));
        c.set(4, 0x14f90000);
        c.set(9, c.u32(match() + (visitor ? home : away)));
        c.set(0, byte(c.r(10)));
        c.set(7, c.u8(stats + 0x12a));
        c.set(5, byte(c.r(5)));
        c.set(6, c.u8(stats + 0x128));
        c.set({{5, c.r(5) + c.r(0)}, {7, byte(c.r(7))}});
        c.set(9, Word(c.i16(c.r(9) + 492)));
        c.set({{8, high(0x10624dd3, c.r(9))}, {0, c.r(6) - c.r(10)}});
        c.set(9, c.u32(match() + 20));
        c.set(6, byte(c.r(0)));
        c.set(0, c.u32(row(visitor) + total));
        c.set(9, Word(c.i16(c.r(9) + 24)));
        c.set(10, byte(c.r(3)));
        carry(c.r(8), 5);
        c.set({{3, Word(Int(c.r(8)) >> 5)}, {11, 0x14f8b589}});
        c.set({{8, c.r(3) >> 31}, {4, c.r(7) * 5}});
        c.set(7, c.r(3) + c.r(8));

        const Word base = c.r(visitor ? 27 : 28);
        const Word points = base + c.r(5) * 50 + c.r(4) + c.r(6) * 10;
        const Word weighted = points * 10 * c.r(7) * c.r(9) * 5 * c.r(10);
        const Word upper = high(c.r(11), weighted);
        carry(upper, 13);
        c.set(3, Word(Int(upper) >> 13));
        c.set(4, c.r(3) >> 31);
        const Word result = c.r(3) + c.r(4);
        c.set(visitor ? 5 : 28, result);
        return result;
    }
    void credit(Word at, Word value) {
        c.set(0, c.u32(at));
        c.set(0, c.r(0) + value);
        c.put32(at, c.r(0));
    }
    bool league() {
        c.set(4, c.u32(match() + 20));
        for (Word offset : {48, 56}) {
            c.set(0, c.u32(c.r(3) + offset));
            c.compare_logical(0, c.r(4), c.r(0));
            if (c.r(4) == c.r(0)) return true;
        }
        return false;
    }
    void account(bool visitor) {
        if (!present(visitor)) return;
        stage(visitor);
        const Word points = weight(visitor);
        c.set(0, c.r(0) + points);
        c.put32(row(visitor) + total, c.r(0));
        credit(row(visitor) + month, points);
        const auto club = match() + (visitor ? away : home);
        c.set(3, c.u32(club));
        if (league()) credit(row(visitor) + leagueMonth, points);
        c.set(3, c.u32(club));
        owned<try_modern_database>(0x100c7d00, visitor ? 0x10381b30 : 0x10381a00);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        // The original reuses r28 for both sides, even when the home
        // manager is absent and r28 holds only the unweighted result.
        const Word seasonPoints = visitor && rule_fixes_enabled() ? points : c.r(28);
        credit(row(visitor) + (c.r(0) ? nationYear : clubYear), seasonPoints);
    }
    void run() {
        save<24>();
        c.set(31, c.toc(-0x7b5c));
        c.set({{25, c.r(4)}, {24, records.address}, {26, c.r(5)}, {30, 0}, {29, 0}, {28, 0}, {27, 0}});
        push(0x60);
        c.set(0, c.u8(match() + 58));
        c.compare(0, Int(c.r(0)), 1);
        if (c.r(0) != 1) {
            managers();
            score();
            account(false);
            account(true);
        }
        finish<24>(0x60, c.r(3));
    }
};
inline void result(State& s, Port* port) { Result(s, 0x10381630, port).run(); }
} // namespace cm::aot::staff_records
