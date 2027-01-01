#pragma once
#include "launch.hpp"
#include "compat/runtime/pool_call.hpp"
#include "database_adapter.hpp"
#include "engine/random/draw.hpp"
#include "engine/setup/club_defaults.hpp"

namespace cm::aot::setup_start {
struct ClubDefaults : compat::PoolCall {
    using PoolCall::PoolCall;
    guest::Cpu& c = cpu;
    Word club{}, pool{};

    bool matches(Word key, Word back) {
        c.set({{3, club + 0x1ee}, {4, pool + key}, {5, 6}});
        auto& s = c.s;
        service<0x1077dcd0, try_modern_string_core, string_core_entries>(
            back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        c.compare(0, std::int32_t(c.r(3)), 0);
        return c.r(3) == 0;
    }

    int sample(int limit, Word back) {
        advance<29>(back);
        const auto pointer = c.u32(c.r(29));
        c.set(5, pointer);
        const auto salt = c.u32(c.r(26));
        const auto sum = c.u16(pointer) + salt;
        c.set(4, sum);
        const bool rating = limit == 4000;
        const auto quotient = high(rating ? 0x10624dd3 : 0x45e7b273, sum);
        carry(quotient, rating ? 8 : 11);
        return engine::random::bounded(sum, limit);
    }

    // Each missing field performs a fresh database range test. The lookup
    // can change the rating and the caller rereads it after the return.
    engine::setup::AttendanceDefaults attendance(Word back) {
        c.set(3, club);
        owned<try_modern_database>(0x100c7d00, back);
        const auto national = std::int8_t(c.r(3));
        record(Word(national));
        const auto rating = c.i16(club + 0x1ec);
        c.set(3, 0); // sign adjustment of the nonnegative squared rating
        carry(0, 5);
        return {rating, national != 0};
    }
    void fill() {
        const bool excluded = matches(0x1e09, 0x1034e598) || matches(0x1e12, 0x1034e5b0);
        c.put8(club + 0x23e, !excluded);
        if (c.i16(club + 0x1ec) <= 0) {
            const auto draw = sample(4000, 0x1034e5f8);
            c.put16(club + 0x1ec, engine::setup::missingReputation(draw));
        }
        if (c.i32(club + 8) <= 0) c.put32(club + 8, attendance(0x1034e650).average());
        if (c.i32(club + 12) <= 0) c.put32(club + 12, attendance(0x1034e6cc).minimum());
        if (c.i32(club + 16) <= 0) {
            const auto base = attendance(0x1034e748).maximumBase();
            c.set(25, base);
            c.put32(club + 16, base + sample(7500, 0x1034e7cc));
        }
        const auto level = c.i8(club + 0x240);
        if (level < 1 || level > 20) {
            const auto rating = c.i16(club + 0x1ec);
            carry(high(0x10624dd3, Word(rating)), 5);
            c.put8(club + 0x240, rating / 500);
            const auto adjusted = c.i8(club + 0x240);
            if (adjusted < 1) c.put8(club + 0x240, 1);
            else if (adjusted > 20) c.put8(club + 0x240, 20);
        }
    }
    void run() {
        save<23>();
        c.set(3, c.toc(-0x7be8));
        c.set(23, 0);
        c.set(26, c.toc(-0x7b90));
        c.set(27, c.toc(-0x7b8c));
        c.set(28, c.toc(-0x7b88));
        c.set(29, c.toc(-0x7b84));
        c.set(30, c.toc(-0x7b50));
        pool = c.toc(-0x4e18);
        c.set(31, pool);
        push(0x60);
        club = c.u32(c.r(3));
        for (Word index = 0;; ++index, club += 0x248) {
            c.set({{23, index}, {24, club}});
            const auto count = c.i32(c.r(30));
            c.compare(0, std::int32_t(index), count);
            if (std::int32_t(index) >= count) break;
            fill();
        }
        finish<23>(0x60, 1);
    }
};
inline void initializeClubDefaults(State& s, Port* port) { ClubDefaults(s, 0x1034e550, port).run(); }
} // namespace cm::aot::setup_start
