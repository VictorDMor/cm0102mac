#pragma once
#include "draw.hpp"
#include "date_adapter.hpp"

namespace cm::aot::officials_manager::profiles {
// Only the observable discarded bits depend on the compiler's division
// sequence. The sample and its value are calculated by the domain rule.
struct Division {
    Word multiplier;
    unsigned shift;
    static constexpr Division for_range(int divisor) {
        switch (divisor) {
        case 10: return {0x66666667, 2};
        case 11: return {0x2e8ba2e9, 1};
        case 12: return {0x2aaaaaab, 1};
        case 13: return {0x4ec4ec4f, 2};
        case 14: return {0x92492493, 3};
        case 15: return {0x88888889, 3};
        case 20: return {0x66666667, 3};
        case 80: return {0x66666667, 5};
        case 100: return {0x51eb851f, 5};
        case 300: return {0x1b4e81b5, 5};
        default: throw std::logic_error("Unknown officials distribution");
        }
    }
    void publish(Call& call, Word sample) const {
        const Word high = call.high(multiplier, sample);
        call.carry(Signed(multiplier) < 0 ? high + sample : high, shift);
    }
};

struct Profile {
    Call& call;
    guest::Cpu& c;
    Official official;

    bool named_nation(Word name) const {
        c.set(3, c.u32(name));
        const Signed index = c.i32(c.r(3) + 36);
        c.set(0, index);
        c.compare(0, index, 0);
        if (index < 0) return false;
        set_nation(index);
        return true;
    }
    void set_nation(Word index) const {
        c.set(0, index * Nation::bytes);
        c.set(3, c.u32(c.r(29)));
        c.set(0, c.r(3) + c.r(0));
        c.put32(official.nation(), c.r(0));
    }
    void nation() const {
        c.set(0, c.u32(official.nation()));
        if (call.present(c.r(0)) || named_nation(official.first_name()) || named_nation(official.last_name())) return;
        const Signed count = c.i32(c.r(30));
        c.set(23, count);
        c.compare(0, count, 0);
        if (count) {
            call.advance<28>(0x102d3788);
            SelectionDraw(call, c.r(28), c.r(25)).select(count, 22, 0x102d3850, c.r(24), {0x58, 0x50, 0x48});
        } else c.set(22, 0);
        set_nation(c.r(22));
    }

    Word sample(rules::Trait trait, bool early_salt = false) const {
        const auto division = Division::for_range(trait.range);
        c.set(5, c.u32(c.r(28)));
        c.set(3, (division.multiplier + 0x8000) & 0xffff0000);
        if (early_salt) c.set(4, c.u32(c.r(25)));
        c.set(0, division.multiplier);
        if (!early_salt) c.set(4, c.u32(c.r(25)));
        const Word sum = c.u16(c.r(5)) + c.r(4);
        division.publish(call, sum);
        const Word value = trait.value(sum);
        c.set({{4, sum}, {3, value - trait.start}, {0, value}});
        return value;
    }

    // Stored ratings are signed halfwords. The generated value passes
    // through a signed byte first, even when it exceeds 127.
    bool rating(Word field, Word with_nation, Word without_nation, bool scaled) const {
        const Signed value = c.i16(field);
        c.set({{3, Word(value)}, {0, Word(value)}});
        call.record(value);
        if (value > 0) c.compare(0, value, 200);
        if (rules::valid(value, 200)) return false;
        c.set(0, c.u32(official.nation()));
        if (call.present(c.r(0))) {
            call.advance<28>(with_nation);
            c.set(4, c.u32(c.r(28)));
            c.set(3, 0x66660000);
            c.set(5, c.u32(official.nation()));
            c.set(0, 0x66666667);
            c.set(4, c.u16(c.r(4)));
            c.set(3, c.u32(c.r(25)));
            const Signed anchor = c.i16(Nation{c.r(5)}.rating());
            const Word sum = c.r(4) + c.r(3);
            const Signed base = scaled ? anchor * 4 : anchor;
            const Signed rolled = rules::ability.value(sum);
            Division::for_range(80).publish(call, sum);
            c.set({{4, sum}, {5, Word(base)}, {3, Word(rolled - 1)}, {0, Word(std::int8_t(rolled + base))}});
        } else {
            call.advance<28>(without_nation);
            c.set(0, std::int8_t(sample(rules::ability, true)));
        }
        c.put16(field, c.r(0));
        return true;
    }

    void ratings() const {
        rating(official.ability(), 0x102d3900, 0x102d3974, false);
        rating(official.home_rating(), 0x102d39f8, 0x102d3a70, true);
        if (!rating(official.away_rating(), 0x102d3af4, 0x102d3b6c, true)) return;
        c.set(0, c.i16(official.away_rating()));
        c.set(3, c.i16(official.home_rating()));
        c.compare(0, Signed(c.r(0)), Signed(c.r(3)));
        if (Signed(c.r(0)) < Signed(c.r(3))) c.put16(official.away_rating(), c.r(3));
    }

    bool missing(Word field) const {
        const auto value = c.i8(field);
        c.set({{3, std::uint8_t(value)}, {0, Word(value)}});
        call.record(value);
        if (value > 0) c.compare(0, value, 20);
        return !rules::valid(value, 20);
    }
    void traits() const {
        constexpr Word refill[][3] = {
            {0x102d3c6c, 0, 0x102d3c08}, {0x102d3dc8, 0x102d3d60, 0x102d3cf0},
            {0x102d3f20, 0x102d3eb8, 0x102d3e4c}, {0x102d400c, 0, 0x102d3fa4},
            {0x102d4164, 0x102d40fc, 0x102d4090}, {0x102d42bc, 0x102d4254, 0x102d41e8},
        };
        static_assert(std::size(refill) == std::size(rules::profile));
        for (Word i = 0; i < std::size(refill); ++i) {
            if (!missing(official.trait(i))) continue;
            const Signed reputation = c.i16(official.home_rating());
            const auto rule = rules::profile[i];
            const int band = rule.band(reputation);
            c.set(0, reputation);
            c.compare(0, reputation, band == 2 ? rule.high : rule.low);
            call.advance<28>(refill[i][band]);
            c.put8(official.trait(i), sample(rule.select(band)));
        }
        if (!missing(official.trait(6))) return;
        call.advance<28>(0x102d4338);
        const Word percentile = sample({100, 0}, true);
        c.set(3, c.r(4) >> 31);
        call.record(percentile);
        // The second draw advances the previously loaded cursor.
        c.set(3, c.r(5));
        call.advance<28>(percentile ? 0x102d43f0 : 0x102d4390, true);
        c.put8(official.trait(6), sample(rules::final_trait(percentile)));
    }

    void birth_date() const {
        c.set({{3, c.sp() + 0x40}, {4, 1}, {5, 1}, {6, 1910}, {7, ~Word{}}});
        call.owned<try_modern_date>(0x107156f0, 0x102d4448);
        c.set(4, c.u32(c.r(3)));
        c.set(0, c.u32(c.r(3) + 4));
        c.put32(c.sp() + 0x38, c.r(4));
        const auto year = c.u16(official.birth() + 2);
        c.set(3, year);
        const auto cutoff = c.u16(c.sp() + 0x3a);
        c.set(4, cutoff);
        c.put32(c.sp() + 0x3c, c.r(0));
        c.compare_logical(0, cutoff, year);
        rules::Date birth{0, year}, earliest{0, cutoff};
        if (cutoff == year) {
            earliest.day = c.i16(c.sp() + 0x38);
            c.set(4, earliest.day);
            birth.day = c.i16(official.birth());
            const Signed difference = earliest.day ^ birth.day;
            call.carry(difference, 1);
            c.set(3, difference >> 1);
        }
        const bool replace = rules::before(birth, earliest);
        c.set(0, replace);
        call.record(c.r(0));
        if (!replace) return;
        call.advance<28>(0x102d44c4);
        c.put16(official.birth() + 2, sample(rules::birth_year));
        call.advance<28>(0x102d4524);
        c.put16(official.birth(), sample(rules::birth_day));
    }
};
} // namespace cm::aot::officials_manager::profiles

namespace cm::aot::officials_manager {
inline void initialize_officials(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::initialize_officials, dispatch);
    auto& c = call.cpu;
    call.save<20>();
    c.set(3, c.toc(slot::officials));
    c.set(20, 0);
    c.set(24, c.toc(slot::constants));
    c.set(25, c.toc(-0x7b90));
    c.set(26, c.toc(-0x7b8c));
    c.set(27, c.toc(-0x7b88));
    c.set(28, c.toc(-0x7b84));
    c.set(29, c.toc(slot::nation_base));
    c.set(30, c.toc(slot::nations));
    c.set(31, c.toc(slot::count));
    call.push(0x90);
    c.set(21, c.u32(c.r(3)));
    for (;;) {
        const auto count = c.i32(c.r(31));
        c.set(0, count);
        c.compare(0, Signed(c.r(20)), count);
        if (Signed(c.r(20)) >= count) break;
        const profiles::Profile profile{call, c, {c.r(21)}};
        profile.nation();
        profile.ratings();
        profile.traits();
        profile.birth_date();
        c.set({{20, c.r(20) + 1}, {21, c.r(21) + Official::bytes}});
    }
    call.finish<20>(0x90, c.r(3));
}
} // namespace cm::aot::officials_manager
