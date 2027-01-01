#pragma once
#include "auto_options.hpp"
#include "date_adapter.hpp"
#include "engine/random/draw.hpp"
#include "guest_fpu.hpp"
#include "human_manager_adapter.hpp"
#include "rng_core_adapter.hpp"

namespace cm::aot::setup_start {
struct AutoManager : AutoOptions {
    using AutoOptions::AutoOptions;
    Word salt{}, cursor{};

    void advance() {
        const auto last = load(3, -0x7b88);
        const auto previous = keep(4, c.u32(cursor));
        const auto end = c.u32(last);
        const auto next = keep(3, previous + 2);
        c.compare_logical(0, next, end);
        c.put32(cursor, next);
        if (next <= end) return;
        c.put32(cursor, c.toc(-0x7b8c));
        auto& s = c.s;
        service<0x1077b770, try_modern_rng_core, rng_core_entries>(
            0x10342ab8, s.rng_original, s.rng_entry_original, s.rng_original_resume, s.rng_observer);
        c.put32(salt, c.r(3) & 0xffff);
    }
    // The first sample is inline here. Its tenfold correction goes
    // through the ordinary draw routine, including for a wrapped zero.
    Word wideDraw(std::int32_t limit) {
        guest::Fpu fp(c);
        c.put32(at(0x84c), Word(limit) ^ 0x80000000);
        keep(6, 0x80008001);
        const auto coefficients = load(3, -0x4ee4);
        c.put32(at(0x848), 0x43300000);
        c.set_f(2, c.f64(coefficients + 0x10));
        const auto tenfold = Word(limit) * 10;
        c.set_f(1, c.f64(at(0x848)));
        keep(5, 65535);
        c.set_f(0, c.f64(coefficients + 0x18));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        const auto address = keep(7, c.u32(cursor));
        c.put32(at(0x840), 0x43300000);
        const auto sample = keep(8, c.u16(address));
        c.set_f(1, fp.fdiv(c.f(1), c.f(0)));
        const auto sum = keep(7, sample + c.u32(salt));
        const auto residue = Word(engine::random::residue(sum));
        carry(tenfold + high(c.r(6), tenfold), 15);
        keep(4, sum - residue);
        const auto correction = engine::random::correction_limit(limit);
        c.put32(at(0x844), residue ^ 0x80000000);
        c.set_f(0, fp.fsub(c.f64(at(0x840)), c.f(2)));
        c.put64(at(0x838), fp.fctiwz(0, fp.fmul(c.f(1), c.f(0))));
        const auto base = keep(15, c.u32(at(0x83c)));
        const auto extra = invoke<0x10342c80>(0x10342b84, {Word(correction)});
        const auto rounded = extra + 5;
        carry(high(0x66666667, rounded), 2);
        keep(4, rounded >> 31);
        const auto delta = keep(3, Word(std::int32_t(rounded) / 10));
        c.compare(0, std::int32_t(base + delta), std::int32_t(Word(limit) - 1));
        return Word(engine::random::corrected(limit, base, std::int32_t(extra)));
    }
    Word draw(Word count) {
        const auto limit = std::int32_t(count);
        c.compare(0, limit, 0);
        if (!limit) return 0;
        advance();
        c.compare(0, limit, limit > 65535 ? 65535 : -65535);
        if (engine::random::scaled(limit)) return wideDraw(limit);
        const auto address = keep(3, c.u32(cursor));
        c.compare(0, limit, 0);
        const auto bias = c.u32(salt);
        const auto sum = keep(3, c.u16(address) + bias);
        return Word(engine::random::bounded(sum, limit));
    }
    Word chooseClub() {
        for (;;) {
            const auto count = keep(13, c.u32(load(3, -0x7b50)));
            const auto index = keep(15, draw(count));
            const auto base = c.u32(c.toc(-0x7be8));
            const auto club = keep(13, base + index * 0x248);
            if (flag(database(0x100c7d00, 0x10342bfc, club))) continue;
            const auto nation = keep(3, c.u32(club + 0x2c));
            if (!present(nation)) continue;
            const auto foreground = LeagueNation{nation}.flags(c) & LeagueNation::playable;
            record(foreground);
            if (foreground && flag(database(0x100d3c40, 0x10342c24, club))) return club;
        }
    }
    void appoint(Word person) {
        const auto club = chooseClub();
        c.put32(person + 12, c.u32(club + 0x2c));
        c.put32(person + 0x28, database(0x100c4400, 0x10342c3c, c.u32(person + 12)));
        c.put32(person + 0x2c, database(0x100c4cf0, 0x10342c48, c.u32(person + 12)));
        invoke<0x103414d0>(0x10342c58, {person, club});
    }
    bool addManager() {
        invoke<0x1077dbf0>(0x103429a4, {config() + 0x10c, pool + 0x11b4});
        const auto selected = keep(13, c.toc(-0x7bb0) + 0x2c58);
        keep(7, 1);
        const auto started = load(6, -0x63c0);
        const auto today = load(3, -0x7b80);
        const auto index = Word(c.i16(selected));
        const auto year = keep(5, c.u16(today + 2));
        const auto screens = load(3, -0x7bb0);
        c.put8(started, 1);
        const auto staff = keep(15, screens + 4);
        const auto date = load(3, -0x7b80);
        const auto occupied = c.u32(staff + index * 0x2c0);
        const auto extra = keep(4, c.u8(date + 4));
        const auto initial = load(3, -0x63c8);
        c.compare_logical(0, occupied, 0);
        c.put16(initial + 2, year);
        const auto day = keep(5, Word(c.i16(load(3, -0x7b80))));
        const auto base = load(3, -0x63c8);
        c.put16(base, day);
        c.put8(base + 4, extra);
        if (occupied) return false;

        const auto person = keep(16, invoke<0x103554f0>(0x10342a04));
        c.put32(staff + Word(c.i16(selected)) * 0x2c0, person);
        c.set({{3, person + 0x34}, {4, 1}, {5, 0}, {6, 1966}, {7, Word(-1)}});
        c.put8(keep(8, c.u32(person + 0x30)), 0);
        owned<try_modern_date>(0x107158a0, 0x10342a38);
        c.put16(person + 0x5c, 1966);
        c.set({{3, 0}, {4, person}});
        c.put32(person + 0x20, 0);
        c.put32(person + 0x24, 0);
        const auto human = load(3, -0x7a54);
        c.put8(person + 0x6b, 1);
        c.set(3, c.u32(human));
        owned<try_modern_human_manager>(0x10145fd0, 0x10342a64);
        const auto current = load(3, -0x7a54);
        c.set({{5, 0}, {4, c.u8(holiday())}, {3, c.u32(current)}});
        owned<try_modern_human_manager>(0x10147fd0, 0x10342a78);
        appoint(person);
        return true;
    }
};
} // namespace cm::aot::setup_start
