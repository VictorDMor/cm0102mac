#pragma once
#include "create_database.hpp"
#include "date_adapter.hpp"
#include "engine/random/draw.hpp"
#include "guest_fpu.hpp"
#include "rng_core_adapter.hpp"
#include "time_runtime_adapter.hpp"

namespace cm::aot::setup_start {
// One 100-byte live row per 112-byte database record. The independent
// match factory enters here with its own teams and competition objects.
struct NewWorldStaff : NewWorldData {
    using NewWorldData::NewWorldData;
    Word person() const { return c.r(30); }
    Word row() const { return c.r(29); }
    Word cutoff() const { return c.r(19); }
    void advance(Word back) {
        const auto previous = keep(3, c.u32(c.r(21)));
        const auto end = c.u32(c.r(13));
        const auto next = keep(3, previous + 2);
        c.compare_logical(0, next, end);
        c.put32(c.r(21), next);
        if (next <= end) return;
        c.put32(c.r(21), c.r(14));
        auto& s = c.s;
        service<0x1077b770, try_modern_rng_core, rng_core_entries>(
            back, s.rng_original, s.rng_entry_original, s.rng_original_resume, s.rng_observer);
        c.put32(c.r(20), c.r(3) & 0xffff);
    }
    Word draw(std::int8_t limit, Word back) {
        keep(16, Word(limit));
        record(Word(limit));
        if (!limit) return keep(15, 0);
        advance(back);
        // The original general-purpose large draw cannot follow a
        // sign-extended byte, even after refreshing the pool.
        const auto address = keep(3, c.u32(c.r(21)));
        c.compare(0, limit, 0);
        const auto salt = c.u32(c.r(20));
        const auto sum = keep(3, c.u16(address) + salt);
        return keep(15, Word(engine::random::bounded(sum, limit)));
    }
    void bonus() {
        advance(0x10343ec4);
        const auto address = keep(5, c.u32(c.r(21)));
        const auto salt = keep(4, c.u32(c.r(20)));
        const auto sample = keep(5, c.u16(address));
        const auto current = c.u8(row() + 10);
        const auto sum = keep(5, sample + salt);
        const auto highPart = high(0x66666667, sum);
        carry(highPart, 1);
        keep(4, highPart >> 31);
        const auto extra = keep(3, Word(engine::random::bounded(sum, 5) + 5));
        c.put8(row() + 10, current + extra);
    }
    Word scaled(Word conversion, Word output) {
        guest::Fpu fp(c);
        c.set_f(0, fp.fsub(c.f64(at(conversion)), c.f(1)));
        c.put64(at(output), fp.fctiwz(0, fp.fmul(c.f(2), c.f(0))));
        return c.u32(at(output + 4));
    }
    bool eligible(int elapsed) {
        if (!present(c.u32(person() + 0x14)) || !present(c.u32(person() + 0x24))) return false;
        const auto rating = keep(3, Word(std::int8_t(c.u8(person() + 0x61))));
        c.s.wr<1>(guest::reg::xer_ca, rating * 10 <= 415);
        const auto limit = std::int32_t(415 - rating * 10);
        c.compare(0, elapsed, limit);
        return elapsed < limit;
    }
    void initializeValue(int elapsed) {
        if (!eligible(elapsed)) {
            c.put8(row() + 10, 0);
            return;
        }
        const auto rating = c.r(3);
        c.put32(at(0xc34), rating ^ 0x80000000);
        c.compare(0, elapsed, 215);
        c.set_f(1, c.f64(c.r(22) + 0x10));
        c.put32(at(0xc30), 0x43300000);
        c.set_f(2, c.f64(c.r(22) + 0x20));
        const auto bound = std::int8_t(scaled(0xc30, 0xc28));
        const auto sample = keep(3, Word(std::int8_t(draw(bound, elapsed < 215 ? 0x10343bb8 : 0x10343d24))));
        const Word base = elapsed < 215 ? 26 : 21;
        c.s.wr<1>(guest::reg::xer_ca, Word(bound) <= base);
        c.put8(row() + 10, base - Word(bound) - sample);
        if (!present(c.u32(person() + 12))) {
            const auto index = value(-0x7a10);
            const auto nations = keep(3, value(-0x7b98));
            c.put32(person() + 12, nations + index * 0x128);
        }
        c.compare(0, elapsed, 275);
        if (elapsed < 275) {
            c.set({{4, c.u32(person() + 12)}, {3, person()}, {5, 1}});
            owned<try_modern_database>(0x100cab10, 0x10343e9c);
            if (flag(c.r(3))) bonus();
        }
        const auto player = keep(3, c.u32(person() + 0x14));
        c.put32(at(0xc20), 0x43300000);
        const auto ability = Word(std::int16_t(c.u16(player + 4)));
        c.set_f(1, c.f64(c.r(22) + 0x10));
        c.set_f(2, c.f64(c.r(22) + 0x28));
        c.put32(at(0xc24), ability ^ 0x80000000);
        const auto amount = keep(3, c.u8(row() + 10));
        const auto cap = scaled(0xc20, 0xc28);
        c.compare(0, amount, std::int8_t(cap));
        if (int(amount) > std::int8_t(cap)) {
            c.put64(at(0xc20), c.s.r<8>(guest::reg::fpr(0)));
            c.put8(row() + 10, c.u32(at(0xc24)));
        }
    }
    // Clamp two dates against the start of preseason. Equal years use
    // signed ordinal days. Preserve the temporary eight-byte date copies.
    void clampDate(Word offset, Word scratch) {
        const auto date = person() + offset;
        const auto first = c.u32(cutoff());
        const auto last = c.u32(cutoff() + 4);
        c.put32(at(scratch), first);
        const auto year = keep(3, c.u16(date + 2));
        const auto limit = keep(offset == 0x4c ? 5 : 4, c.u16(at(scratch + 2)));
        c.put32(at(scratch + 4), last);
        c.compare_logical(0, limit, year);
        bool later = limit < year;
        if (limit == year) {
            const auto day = std::int16_t(c.u16(at(scratch)));
            const auto other = std::int16_t(c.u16(date));
            const auto bits = Word(day ^ other);
            keep(4, Word(other));
            keep(3, Word(std::int32_t(bits) >> 1));
            carry(bits, 1);
            later = day < other;
        }
        if (offset == 0x4c) keep(4, later);
        record(later);
        if (!later) return;
        c.put16(date + 2, c.u16(c.r(18)));
        c.put16(date, c.u16(cutoff()));
        c.put8(date + 4, c.u8(c.r(17)));
    }
    void initializeRow() {
        c.put32(row(), Word(-1));
        c.put32(row() + 4, Word(-1));
        keep(4, 0);
        c.put8(row() + 8, 0);
        for (Word mask : {0x0c, 0xf0, 0xf0, 0x02}) c.put8(row() + 12, c.u8(row() + 12) & ~mask);
        clampDate(0x4c, 0x44);
        keep(4, c.u32(person() + 0x4c));
        load(3, -0x7b80);
        keep(5, c.u32(person() + 0x50));
        owned<try_modern_date>(0x10718130, 0x10343b1c);
        initializeValue(std::int32_t(keep(28, c.r(3))));
        clampDate(0x3c, 0x3c);
        keep(3, c.u8(row() + 13) & ~0x40u);
        keep(4, 0);
        c.put8(row() + 13, c.r(3));
        keep(31, c.r(31) + 1);
        keep(30, person() + 0x70);
        c.put32(row() + 16, 0);
        for (unsigned i = 0x14; i < 0x3c; i += 8) {
            c.put32(row() + i, Word(-1));
            c.put8(row() + i + 4, 0);
        }
        for (Word i : {0x48, 0x40, 0x44, 0x3c, 0x4c, 0x5c, 0x54, 0x58, 0x50, 0x60})
            c.put32(row() + i, Word(-1));
        keep(29, row() + 100);
    }
    Word prepareStaff() {
        c.set({{4, cutoff()}, {3, at(0x4c)}, {5, 4}});
        owned<try_modern_date>(0x10717cb0, 0x103439a0);
        keep(4, c.u16(at(0x4e)));
        keep(18, cutoff() + 2);
        const auto cell = load(3, -0x7be4);
        keep(17, cutoff() + 4);
        c.put16(c.r(18), c.r(4));
        const auto count = c.u32(cell);
        keep(5, Word(std::int16_t(c.u16(at(0x4c)))));
        keep(4, c.u8(at(0x50)));
        c.put16(cutoff(), c.r(5));
        c.put8(c.r(17), c.r(4));
        c.put32(c.r(30), count);
        const auto rows = heap<0x10775130>(0x103439d4, count * 100);
        const auto table = load(4, -0x7b9c);
        const bool ready = present(rows);
        c.put32(table, rows);
        if (!ready) allocationFailure({0x19f6, 0x70c, 0x1a4, 0x103439fc});
        const auto people = load(4, -0x7be0);
        keep(31, 0);
        const auto caches = load(3, -0x7b9c);
        keep(30, c.u32(people));
        keep(29, c.u32(caches));
        for (;;) {
            const auto size = c.u32(load(3, -0x7be4));
            c.compare(0, std::int32_t(c.r(31)), std::int32_t(size));
            if (std::int32_t(c.r(31)) >= std::int32_t(size)) break;
            initializeRow();
        }
        const auto clubs = c.u32(load(3, -0x7b50));
        c.put32(load(3, -0x62dc), clubs);
        return clubs;
    }
};
} // namespace cm::aot::setup_start
