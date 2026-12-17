#pragma once
#include "player_frame.hpp"
#include <optional>

namespace cm::aot::virtual_staff {
struct Profile : PlayerFrame {
    void locate() {
        c.set(23, c.u32(c.r(3)));
        c.compare(0, std::int32_t(c.r(23)), rules::maximum_templates);
        if (std::int32_t(c.r(23)) >= rules::maximum_templates) c.set(23, rules::maximum_templates);
        c.set(3, 0x55550000);
        c.set(0, c.u16(c.r(19) + 2));
        const auto year = rules::cohort(c.r(0));
        c.set(3, 0x55555556);
        c.set(4, c.toc(-0x7be0));
        c.set(3, c.r(0) / 3);
        c.set(5, c.u32(c.r(24)));
        c.set(7, c.u32(c.r(4)));
        c.set(4, c.r(6) * Person::bytes);
        c.set(22, c.r(7) + c.r(4));
        c.set(0, c.r(3));
        c.put32(person(), c.r(6));
        c.set(4, c.r(28) * Attributes::bytes);
        c.set(3, c.u32(team() + club::nation));
        c.set(0, year);
        c.compare_logical(0, c.r(3), 0);
        c.set({{21, c.r(5) + c.r(4)}, {20, year}});
    }
    void random_name(Word back, int count, int base, Word field) {
        draw(back);
        c.set(5, c.toc(count));
        c.set(4, c.toc(base));
        c.set(5, c.u32(c.r(5)));
        c.set(0, c.u32(c.r(4)));
        const auto p = scale(c.r(5));
        c.set({{6, p.low}, {4, p.upper}, {5, p.value}, {3, p.value * 44}});
        c.set(0, c.r(0) + c.r(3));
        c.put32(person() + field, c.r(0));
    }
    void names() {
        if (c.r(3)) {
            call.owned<try_modern_database>(0x100c4400, 0x10431410);
            c.put32(person() + 0x28, c.r(3));
            c.set(3, c.u32(team() + club::nation));
            call.owned<try_modern_database>(0x100c4cf0, 0x1043141c);
            c.put32(person() + 0x2c, c.r(3));
        } else {
            random_name(0x10431430, -0x754c, -0x752c, 0x28);
            random_name(0x10431470, -0x7550, -0x7530, 0x2c);
        }
        c.set(0, c.u32(c.r(18)));
        c.put32(person() + 0x30, c.r(0));
    }
    void date_fields(Word source, Word field, std::optional<Word> next_argument = {}) {
        c.set(0, c.u16(source + 2));
        if (next_argument) c.set(3, *next_argument);
        c.put16(person() + field + 2, c.r(0));
        c.set(0, Word(c.i16(source)));
        c.put16(person() + field, c.r(0));
        c.set(0, c.u8(source + 4));
        c.put8(person() + field + 4, c.r(0));
    }
    void date(Word back, Word year, Word result) {
        const auto day = scale(365);
        c.set({{3, c.sp() + result},
               {5, std::uint16_t(year)},
               {6, day.value},
               {0, std::uint16_t(day.value)},
               {4, Word(std::int16_t(day.value))}});
        call.owned<try_modern_date>(0x107156b0, back);
    }
    void born() {
        call.byte(29);
        const auto year = c.r(20) - 17;
        if (c.r(0)) {
            draw(0x104314c0);
            date(0x104314fc, year, 0x60);
            date_fields(c.sp() + 0x60, 0x34);
        } else {
            draw(0x1043151c);
            const auto age = scale(14);
            c.set({{3, age.upper}, {4, age.value}, {5, age.high}, {0, year - age.value}});
            c.set(18, std::uint16_t(c.r(0)));
            draw(0x10431550);
            date(0x10431588, c.r(18), 0x58);
            date_fields(c.sp() + 0x58, 0x34);
        }
        c.set({{3, person()}, {4, c.r(19)}});
        call.owned<try_modern_database>(0x100c6a10, 0x104315ac);
        c.set(0, Word(std::int8_t(c.r(3))));
    }

    void nationality() {
        constexpr std::array exceptions{-0x75cc, -0x75d0, -0x7724, -0x7864, -0x773c};
        c.set(3, c.toc(exceptions.front()));
        c.put16(person() + 0x5c, c.r(0));
        c.set(0, c.u32(team() + club::nation));
        c.put32(person() + 0xc, c.r(0));
        c.set(4, c.u32(team()));
        for (int cell : exceptions) {
            if (cell != exceptions.front()) c.set(3, c.toc(cell));
            c.set(0, c.u32(c.r(3)));
            c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
            if (c.r(0) == c.r(4)) {
                c.set(3, c.toc(-0x6678));
                c.set(4, c.toc(-0x7b98));
                c.set(0, c.u32(c.r(3)));
                c.set(3, c.u32(c.r(4)));
                c.set(0, c.r(3) + c.r(0) * 0x128);
                c.put32(person() + 0x10, c.r(0));
                return;
            }
        }
        c.set(0, 0);
        c.put32(person() + 0x10, 0);
    }
    void affiliation() {
        c.set({{0, 0}, {3, c.sp() + 0x50}});
        c.put8(person() + 0x5e, 0);
        c.put8(person() + 0x5f, 0);
        call.owned<try_modern_date>(0x10715880, 0x1043164c);
        date_fields(c.sp() + 0x50, 0x3c, c.sp() + 0x48);
        call.owned<try_modern_date>(0x10715880, 0x1043166c);
        date_fields(c.sp() + 0x48, 0x44, team());
        if (national(0x1043168c)) {
            c.set({{3, 0}, {0, 11}});
            c.put32(person() + 0x24, 0);
            c.put32(person() + 0x20, team());
            c.put8(person() + 0x62, 0);
            c.put8(person() + 0x60, 11);
        } else {
            c.put32(person() + 0x24, team());
            c.set({{3, 0}, {0, 11}});
            c.put32(person() + 0x20, 0);
            c.put8(person() + 0x62, 11);
            c.put8(person() + 0x60, 0);
        }
    }
    void contract() {
        draw(0x104316cc);
        date(0x10431708, c.r(20) - 1, 0x40);
        date_fields(c.sp() + 0x40, 0x4c);
        draw(0x10431724);
        date(0x10431760, c.r(20) + 6, 0x38);
        c.set(5, c.u16(c.sp() + 0x3a));
        c.set({{3, 0x66660000}, {4, 0x66666667}, {0, 0}});
        c.put16(person() + 0x56, c.r(5));
        c.set(3, Word(c.i16(c.sp() + 0x38)));
        c.put16(person() + 0x54, c.r(3));
        c.set(3, c.u8(c.sp() + 0x3c));
        c.put8(person() + 0x58, c.r(3));
        const auto reputation = c.i16(team() + 0x1ec);
        call.carry(Call::high(c.r(4), Word(reputation)), 1);
        c.set({{3, Word(reputation / 5)}, {4, Word(reputation < 0)}});
        c.put32(person() + 4, c.r(3));
        c.put32(person() + 8, 0);
    }
    void traits() {
        draw(0x104317a4);
        const auto trait = scale(10);
        c.set({{8, 10}, {4, 2}, {0, 0}, {3, team()}, {6, trait.upper}, {7, trait.value}, {5, trait.value + 1}});
        c.put8(person() + 0x61, c.r(5));
        for (Word offset = 0x63; offset <= 0x69; ++offset) c.put8(person() + offset, 10);
        c.put8(person() + 0x6b, 2);
        c.put32(person() + Person::player, player());
        c.put32(person() + 0x18, 0);
        c.put32(person() + 0x1c, 0);
        c.put8(person() + 0x6d, 0);
        const bool nation = national(0x10431810);
        call.byte(30);
        c.set(0, rules::selection_flag(nation, c.r(0) != 0));
        c.put8(person() + 0x6a, c.r(0));
    }
    void initialize() {
        locate();
        names();
        born();
        nationality();
        affiliation();
        contract();
        traits();
    }
};
} // namespace cm::aot::virtual_staff
