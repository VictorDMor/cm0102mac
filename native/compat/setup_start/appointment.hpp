#pragma once
#include "launch.hpp"
#include "database_adapter.hpp"
#include "guest_fpu.hpp"
#include "human_manager_adapter.hpp"
#include "manager_manager_adapter.hpp"

namespace cm::aot::setup_start {
struct Appointment : Launch {
    using Launch::Launch;
    Word staff{}, club{}, managers{}, constants{};
    void dismiss(Word team, Word back) {
        c.set({{3, c.u32(managers)}, {4, team}, {5, 3}, {6, 0}, {7, 1}});
        owned<try_modern_manager_manager>(0x101aa680, back);
    }
    void clearPosition() {
        if (present(c.u32(club + 0x90))) {
            dismiss(club, 0x10341580);
        } else {
            c.set({{3, club}, {4, 0}, {5, 1}});
            owned<try_modern_database>(0x100ce320, 0x10341594);
            const auto related = keep(4, c.r(3));
            record(related);
            if (related && present(c.u32(related + 0x90))) dismiss(related, 0x103415bc);
        }
        c.set(3, club);
        owned<try_modern_database>(0x100c7d00, 0x103415c4);
        if (!flag(c.r(3))) return;
        c.set(3, club);
        owned<try_modern_database>(0x100ce250, 0x103415d4);
        if (flag(c.r(3))) return;
        c.set(3, c.u32(club + 0x2c));
        owned<try_modern_database>(0x100c7860, 0x103415e4);
        const auto other = keep(26, c.r(3));
        if (!present(c.u32(other + 0x90))) return;
        c.set({{4, 1}, {5, 1}, {6, 0}, {7, 0}});
        owned<try_modern_human_manager>(0x1014c2e0, 0x10341608);
        if (!flag(c.r(3))) dismiss(other, 0x10341628);
    }
    void seedReputation() {
        // The first two scores use signed integer division. Reload the
        // record after each write, then use the original doubles for world.
        const auto rating = [&] { return c.i16(club + 0x1ec); };
        const auto role = [&] { return c.u32(staff + 0x1c); };
        const auto first = rating();
        c.put32(c.sp() + 0x68, 0x43300000);
        const auto job = role();
        c.set_f(2, c.f64(constants + 16));
        c.set_f(0, c.f64(constants + 8));
        c.set_f(3, c.f64(constants));
        const auto database = c.toc(-0x7b54);
        c.put16(job + 0x2a, 3000 + first / 10);
        const auto second = rating();
        const auto secondJob = role();
        // The division leaves the sign correction and shift carry at
        // the next call boundary, including for negative signed ratings.
        const auto high = Word((std::int64_t(second) * 0x66666667) >> 32);
        carry(high, 2);
        c.set(7, high >> 31);
        c.put16(secondJob + 0x28, 3000 + second / 10);
        const auto third = rating();
        const auto thirdJob = role();
        c.put32(c.sp() + 0x6c, Word(third) ^ 0x80000000);
        guest::Fpu fp(c);
        c.set_f(1, fp.fsub(c.f64(c.sp() + 0x68), c.f(2)));
        const auto world = fp.fadd(c.f(3), fp.fdiv(c.f(1), c.f(0)));
        c.put64(c.sp() + 0x60, fp.fctiwz(0, world));
        c.set({{4, club}, {5, thirdJob}, {6, c.u32(c.sp() + 0x64)}});
        c.put16(thirdJob + 0x2c, c.r(6));
        c.put8(staff + 0x65, 20);
        invoke<0x10494ab0>(0x103416cc, {c.u32(database)});
    }
    Word run() {
        save<26>();
        staff = keep(28, c.r(3));
        record(staff);
        constants = load(30, -0x4ee4);
        managers = load(31, -0x79f0);
        club = keep(29, c.r(4));
        message = load(26, -0x7ba8);
        pool = load(27, -0x4e18);
        push(0x90);
        if (!staff || !present(club)) {
            compat::source_alert(*this, pool, message, {0x1611, 0x40, 0x38, 0x1034151c}, {13, 23, 36});
            c.put8(load(4, -0x7bac), 0);
            return 0;
        }
        clearPosition();
        seedReputation();
        c.set({{3, c.u32(managers)}, {4, club}, {5, staff}});
        owned<try_modern_manager_manager>(0x101b0100, 0x103416dc);
        if (!flag(c.u8(load(3, -0x745c)))) {
            present(club);
            const auto table = keep(4, c.u32(c.u32(managers)));
            const auto offset = keep(3, c.u32(club) * 0x4c + 2);
            c.set(5, 0);
            c.put8(table + offset, c.u8(table + offset) & 0x7f);
        }
        return 1;
    }
};
inline void appointManager(State& s, Port* port) {
    Appointment call(s, 0x103414d0, port);
    call.finish<26>(0x90, call.run());
}
} // namespace cm::aot::setup_start
