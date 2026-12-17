#pragma once
#include "call.hpp"
#include "engine/virtual_staff/fill.hpp"
#include "database_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "national_teams_adapter.hpp"
#include "allocator_adapter.hpp"

namespace cm::aot::virtual_staff {
// These are live slots in the caller's frame, including when a
// service changes a tally or redirects the position table.
struct SquadFrame {
    Call& call;
    guest::Cpu& c;
    Word selected() const { return c.sp() + 0x39; }
    Word members() const { return c.sp() + 0x3a; }
    Word available() const { return c.sp() + 0x3b; }
    Word counts() const { return c.sp() + 0x3c; }
    Word added() const { return c.sp() + 0x40; }
    Word team() const { return c.r(18); }
    Word manager() const { return c.r(17); }
    void compare_byte(unsigned reg, Word value, int limit) {
        const auto b = std::int8_t(value);
        c.set(reg, Word(b));
        c.compare(0, b, limit);
    }
    bool flag(unsigned reg) {
        call.byte(reg);
        return c.r(0) != 0;
    }
    bool database(Word query, Word back) {
        c.set(3, team());
        call.owned<try_modern_database>(query, back);
        return flag(3);
    }
    template <Word Entry> void random(Word back) {
        auto& s = c.s;
        call.service<Entry, try_modern_rng_core, rng_core_entries>(back, s.rng_original, s.rng_entry_original,
                                                                   s.rng_original_resume, s.rng_observer);
    }
    void release(Word back) {
        auto& s = c.s;
        call.service<0x10775170, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
    }
    bool active_league() {
        c.set(3, c.u32(team() + club::league));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return false;
        c.set(0, c.u32(c.r(3)));
        c.set(3, c.u32(c.r(31)));
        c.set(0, c.r(0) * 4);
        c.set(0, c.u32(c.r(3) + c.r(0)));
        c.compare_logical(0, c.r(0), 0);
        return c.r(0) != 0;
    }

    // Here the pool base is read through the TOC only on rollover.
    // Tally stores straddle the comparison with the last valid word.
    void draw() {
        c.set(3, c.u32(c.r(22)));
        c.set(0, c.u32(c.r(9)));
        c.set(3, c.r(3) + 2);
        c.put32(counts(), 0);
        c.compare_logical(0, c.r(3), c.r(0));
        for (Word at : {available(), members(), selected()}) c.put8(at, 0);
        c.put32(c.r(22), c.r(3));
        if (c.r(3) > c.r(0)) {
            c.set(0, c.toc(-0x7b8c));
            c.put32(c.r(22), c.r(0));
            random<0x1077b770>(0x10430c4c);
            c.set(0, c.r(3) & 0xffff);
            c.put32(c.r(25), c.r(0));
        }
        c.set(4, c.u32(c.r(22)));
        c.set(3, 0x45e80000);
        c.set(5, c.u32(c.r(25)));
        c.set(0, 0x45e7b273);
        c.set(6, c.u16(c.r(4)));
        c.set({{3, manager()}, {4, team()}, {6, c.r(6) + c.r(5)}});
        const auto product = Call::high(c.r(0), c.r(6));
        call.carry(product, 13);
        const auto quotient = Word(std::int32_t(product) >> 13) + (product >> 31);
        c.set(0, quotient * 30000);
        c.set(5, c.r(6) - c.r(0));
        c.set(22, c.r(5) + 1);
    }
    bool eligible() {
        draw();
        call.staff(0x10432450, 0x10430c94);
        return flag(3);
    }
    bool assess() {
        c.set({{3, manager()},
               {4, team()},
               {5, c.r(21)},
               {6, c.r(14)},
               {7, counts()},
               {8, available()},
               {9, members()},
               {10, selected()}});
        call.staff(0x10430910, 0x10430cc0);
        return flag(3);
    }
    void release_unused() {
        c.set(3, c.u32(counts()));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) release(0x10430cd8);
    }

    bool national_league() {
        c.set(3, c.u32(team() + club::nation));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return false;
        c.set(0, c.u8(c.r(3) + 0x120));
        return flag(0) && active_league();
    }
    void choose_targets() {
        c.set({{3, added()}, {4, 0}, {5, rules::position_count}});
        call.clear(0x10430cec);
        const auto plan = rules::targets(
            database(0x100c7d00, 0x10430cf4), [&] { return database(0x100ce250, 0x10430d04); },
            [&] { return national_league(); },
            [&] {
                c.set(3, team());
                call.staff(0x104324a0, 0x10430d64);
                return flag(3);
            });
        c.set(30, plan.young);
        if (plan.alternate) c.set(24, 1);
    }

    bool managed(Word back, bool secondary = false) {
        c.set({{4, !secondary}, {5, 1}, {6, 0}, {7, 0}});
        call.owned<try_modern_human_manager>(0x1014c2e0, back);
        return flag(3);
    }
    void quota(Word entry, Word back, Word side) {
        c.set(3, c.u32(c.r(16)));
        c.set({{4, team()}, {5, side}});
        call.owned<try_modern_national_teams>(entry, back);
    }
    bool managed_parent() {
        c.set(3, c.u32(team() + club::nation));
        call.owned<try_modern_database>(0x100c76c0, 0x10430e1c);
        return managed(0x10430e30, true);
    }
    bool busy() {
        c.set(3, c.toc(-0x7a54));
        c.set({{5, c.sp() + 0x38}, {4, 0}});
        c.set(3, c.u32(c.r(3)));
        call.owned<try_modern_human_manager>(0x101484b0, 0x10430e4c);
        return flag(3);
    }
    bool present() {
        c.set(0, c.u8(c.sp() + 0x38));
        return flag(0);
    }
    bool requested() { return flag(21); }
    bool permitted() { return database(0x100ce250, 0x10430e70); }
    bool has_capacity() {
        quota(0x102b7900, 0x10430e8c, 0);
        return flag(3);
    }
    bool over_capacity() {
        quota(0x102b7900, 0x10430ea4, 0);
        c.set(0, c.u8(available()));
        c.set(3, Word(std::int8_t(c.r(3))));
        compare_byte(0, c.r(0), std::int32_t(c.r(3)));
        return std::int32_t(c.r(0)) > std::int32_t(c.r(3));
    }
    std::int32_t pool_size() {
        c.set(3, c.u32(team() + club::nation));
        c.set(0, c.u32(c.r(3) + 0x6c));
        c.compare(0, std::int32_t(c.r(0)), rules::pool_threshold);
        return std::int32_t(c.r(0));
    }
    void clear_quotas() { c.set({{27, 0}, {26, 0}, {25, 0}}); }
    bool national_side() {
        const bool nation = database(0x100c7d00, 0x10430d80);
        c.set(3, team());
        return nation;
    }
    void capacity(Word size) { c.set(25, size); }
    void prefer_until(Word size) { c.set(23, size); }
    bool managed_club() { return managed(0x10430ef8); }
    bool managed_nation() { return managed(0x10430da0); }
    void read_quotas() {
        quota(0x102b7830, 0x10430db8, 0);
        c.set({{0, c.r(3)}, {27, c.r(3)}});
        quota(0x102b7830, 0x10430dd0, 1);
        c.set({{0, c.r(3)}, {26, c.r(3)}, {3, team()}});
        c.set(0, c.r(27) + c.r(26));
        capacity(Word(std::int8_t(c.r(0))));
    }
    bool shared() {
        call.owned<try_modern_database>(0x100ce250, 0x10430de8);
        return flag(3);
    }
    bool has_secondary() {
        quota(0x102b7900, 0x10430e00, 1);
        return flag(3);
    }
    void only_primary() { c.set({{25, c.r(27)}, {26, 0}}); }
};
} // namespace cm::aot::virtual_staff
