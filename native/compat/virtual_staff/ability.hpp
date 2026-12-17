#pragma once
#include "player_frame.hpp"
#include "guest_fpu.hpp"

namespace cm::aot::virtual_staff {
struct Ability : PlayerFrame {
    // The two paths use opposite halves of the same scratch area.
    // Preserve the order even if a store changes a following constant.
    std::int32_t converted(bool national) {
        const auto input = c.sp() + (national ? 0x68 : 0x70);
        const auto result = c.sp() + (national ? 0x70 : 0x68);
        const auto literals = c.r(25);
        guest::Fpu fpu(c);
        c.set({{3, c.r(4) ^ 0x80000000u}, {0, 0x43300000}});
        c.put32(input + 4, c.r(3));
        c.set_f(2, c.f64(literals + 8));
        c.put32(input, c.r(0));
        if (national) {
            c.set_f(3, c.f64(literals + 0x20));
            c.set_f(1, c.f64(input));
            c.set_f(0, c.f64(literals + 0x28));
            c.set_f(1, fpu.fsub(c.f(1), c.f(2)));
            c.set_f(0, fpu.multiply_add(0x10431d00, c.f(3), c.f(1), c.f(0)));
        } else {
            c.set_f(0, c.f64(literals + 0x18));
            c.set_f(1, c.f64(input));
            c.set_f(3, c.f64(literals + 0x10));
            c.set_f(1, fpu.fsub(c.f(1), c.f(2)));
            c.set_f(0, fpu.fdiv(c.f(1), c.f(0)));
            c.set_f(0, fpu.fadd(c.f(3), c.f(0)));
        }
        c.put64(result, fpu.fctiwz(0, c.f(0)));
        return std::int32_t(c.u32(result + 4));
    }
    void base() {
        const bool nation = national(0x10431c38);
        const auto value = c.i16(team() + 0x1ec);
        c.set(4, Word(value));
        c.compare(0, value, rules::strength_split);
        const auto rating =
            rules::strength(nation, value, [&] { return converted(false); }, [&] { return converted(true); });
        if (nation == (value > rules::strength_split)) {
            const auto product = Call::high(0x51eb851f, c.r(4));
            call.carry(product, nation ? 5 : 3);
            c.set(3, Word(value / (nation ? 100 : 25)));
            c.set(0, Word(rating));
        }
        c.set(18, Word(rating));
    }
    void adjust(unsigned flag, Word back) {
        call.byte(flag);
        if (!c.r(0)) return;
        draw(back);
        const auto delta = scale(41);
        c.set({{5, delta.high}, {4, delta.value}, {3, delta.upper}});
        c.set(0, c.r(18) - Word(std::int16_t(delta.value + 30)));
        c.set(18, Word(std::int16_t(c.r(0))));
    }
    void publish() {
        c.put32(player(), c.r(28));
        c.set(0, 0);
        c.set(3, c.toc(-0x7a98));
        c.set(4, team());
        c.put16(player() + 4, c.r(18));
        c.set(5, 0);
        c.put16(player() + 6, c.r(18));
        for (Word i = 8; i < 14; i += 2) c.put16(player() + i, 0);
        c.set(3, c.u32(c.r(3)));
        call.external(0x104ae570, 0x10431dc0);
        call.byte(3);
        c.put8(player() + 14, c.r(0) ? c.r(31) : 0);
    }
    void enroll() {
        c.set({{3, team() + generated_squads::squad_list}, {4, 0}});
        for (Word i = 0;; ++i) {
            c.s.step(0x10431e08);
            c.set(0, i);
            c.compare(0, std::int32_t(i), rules::squad_places);
            if (i == rules::squad_places) return;
            c.set(0, c.u32(c.r(3)));
            c.compare_logical(0, c.r(0), 0);
            if (!c.r(0)) {
                c.put32(c.r(3), person());
                return;
            }
            c.set({{4, i + 1}, {3, c.r(3) + 4}});
        }
    }
    void apply() {
        base();
        adjust(29, 0x10431d1c);
        adjust(30, 0x10431d5c);
        publish();
        enroll();
    }
};
} // namespace cm::aot::virtual_staff
