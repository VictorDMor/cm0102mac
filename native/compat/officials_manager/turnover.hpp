#pragma once
#include "call.hpp"
#include "database_adapter.hpp"

namespace cm::aot::officials_manager::season {
struct Replacement {
    Call& call;
    guest::Cpu& c;
    Word offset;
    // The conditional retirement has its own otherwise identical call
    // sites. Both variants leave the same record fields untouched.
    Word delta;

    void names() const {
        c.set(3, c.u32(c.r(27)));
        c.set(0, offset + 12);
        c.set(3, c.u32(c.r(3) + c.r(0)));
        call.owned<try_modern_database>(0x100c4400, 0x102d4970 + delta);
        c.set(5, c.u32(c.r(27)));
        c.set({{4, offset + 4}, {0, offset + 12}});
        c.put32(c.r(5) + c.r(4), c.r(3));
        c.set(3, c.u32(c.r(27)));
        c.set(3, c.u32(c.r(3) + c.r(0)));
        call.owned<try_modern_database>(0x100c4400, 0x102d498c + delta);
        c.set(4, c.u32(c.r(27)));
        c.set(0, offset + 8);
        c.put32(c.r(4) + c.r(0), c.r(3));
    }

    void single_rating() const {
        c.set(3, c.u32(c.r(26)));
        c.set(0, offset + 37);
        c.set(4, c.u32(c.r(23)));
        c.set(5, c.u16(c.r(3)));
        c.set(3, c.u32(c.r(27)));
        const Word sum = c.r(5) + c.r(4);
        c.set({{5, sum >> 31}, {4, Word(rules::replacement_rating.value(sum))}});
        c.put8(c.r(3) + c.r(0), c.r(4));
    }

    // Each half has its own salt. The first sample is retained across
    // a possible refill, after the next cursor has already been published.
    void two_ratings() const {
        constexpr Word multiplier = 0x2e8ba2e9;
        c.set(7, c.u32(c.r(26)));
        c.set(3, 0x2e8c0000);
        c.set(5, c.u32(c.r(23)));
        c.set(4, multiplier);
        c.set(6, c.u16(c.r(7)));
        c.set(3, c.r(7) + 2);
        const Word end = c.u32(c.r(25));
        c.set(0, end);
        const Word first = c.r(6) + c.r(5);
        c.set(5, first);
        c.put32(c.r(26), c.r(3));
        const Word high = call.high(multiplier, first);
        c.compare_logical(0, c.r(3), end);
        call.carry(high, 1);
        const Word value = rules::partial_rating.value(first);
        const bool refill = c.r(3) > end;
        c.set({{4, high}, {3, first >> 31}, {0, first - value}, {21, value}});
        if (refill) {
            c.put32(c.r(26), c.r(24));
            call.refill(0x102d4ac0 + delta, c.r(23));
        }
        c.set(6, c.u32(c.r(26)));
        c.set({{3, 0x2e8c0000}, {4, multiplier}});
        c.set(5, c.u32(c.r(23)));
        c.set(6, c.u16(c.r(6)));
        c.set(0, offset + 37);
        c.set(3, c.u32(c.r(27)));
        const Word second = c.r(6) + c.r(5);
        call.carry(call.high(multiplier, second), 1);
        c.set({{6, second}, {5, second >> 31}, {4, c.r(21) + rules::partial_rating.value(second)}});
        c.put8(c.r(3) + c.r(0), c.r(4));
    }

    void rating() const {
        call.advance<26>(0x102d49b8 + delta);
        c.set(5, c.u32(c.r(26)));
        c.set(3, 0x66660000);
        c.set(4, c.u32(c.r(23)));
        c.set(0, 0x66666667);
        const Word sum = c.u16(c.r(5)) + c.r(4);
        call.carry(call.high(0x66666667, sum), 2);
        c.set({{4, sum}, {0, Word(Signed(sum) % 10)}, {3, sum >> 31}});
        call.record(c.r(0));
        const bool split = rules::split_rating(sum);
        c.set(3, c.r(5));
        call.advance<26>((split ? 0x102d4a6c : 0x102d4a10) + delta, true);
        if (split) two_ratings();
        else single_rating();
    }

    void birth_date() const {
        call.advance<26>(0x102d4b28 + delta);
        c.set(6, c.u32(c.r(26)));
        c.set({{3, 0x66660000}, {4, 0x66666667}});
        c.set(5, c.u32(c.r(23)));
        c.set(3, c.u16(c.r(6)));
        c.set(0, offset + 30);
        c.set(7, c.u16(c.r(22) + 2));
        const Word sample = c.r(3) + c.r(5);
        c.set(6, sample);
        c.set(3, c.u32(c.r(27)));
        call.carry(call.high(0x66666667, sample), 1);
        c.set({{5, sample >> 31}, {4, c.r(7) + rules::year_offset.value(sample)}});
        c.put16(c.r(3) + c.r(0), c.r(4));

        call.advance<26>(0x102d4b98 + delta);
        c.set(6, c.u32(c.r(26)));
        c.set({{3, 0x60600000}, {4, 0x60606061}});
        c.set(5, c.u32(c.r(23)));
        c.set(6, c.u16(c.r(6)));
        c.set(0, offset + 28);
        c.set(3, c.u32(c.r(27)));
        const Word day = c.r(6) + c.r(5);
        call.carry(call.high(0x60606061, day), 7);
        c.set({{6, day}, {5, day >> 31}, {4, Word(rules::day_offset.value(day))}});
        c.put16(c.r(3) + c.r(0), c.r(4));
    }
};

inline bool retires(Call& call) {
    auto& c = call.cpu;
    call.advance<26>(0x102d4c08);
    c.set(5, c.u32(c.r(26)));
    c.set(3, 0x55550000);
    c.set(4, c.u32(c.r(23)));
    c.set(0, 0x55555556);
    const Word sum = c.u16(c.r(5)) + c.r(4);
    c.set({{4, sum}, {3, call.high(0x55555556, sum)}, {0, Word(Signed(sum) % 3)}});
    call.record(c.r(0));
    return rules::sampled_retirement(sum);
}

inline void review(Call& call, Word id) {
    auto& c = call.cpu;
    c.set(0, id);
    c.set(3, c.u32(c.r(27)));
    const Word offset = id * Official::bytes;
    c.set({{20, offset}, {3, c.r(3) + offset}});
    call.invoke(entry::age, 0x102d4954);
    const auto age = std::int8_t(c.r(3));
    c.set(0, age);
    const auto action = rules::turnover(age);
    c.compare(0, age, action == rules::Turnover::replace ? 45 : 40);
    if (action == rules::Turnover::keep) return;
    const bool sampled = action == rules::Turnover::sample;
    if (sampled && !retires(call)) return;
    const Replacement replacement{call, c, offset, sampled ? 0x2e0u : 0u};
    replacement.names();
    replacement.rating();
    replacement.birth_date();
}
} // namespace cm::aot::officials_manager::season
