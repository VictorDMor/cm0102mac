#pragma once
#include "prize_text.hpp"
#include "cash_adapter.hpp"

namespace cm::aot::staff_records {
// Staff events use the recorded keys for names. The person and club
// links are independent, and a missing fee selects a different phrase.
struct DealText : PrizeText {
    using PrizeText::PrizeText;
    void fee(Word amount, Word input, Word result, Word back) {
        c.put32(local(input), amount);
        c.set({{3, local(input)}, {4, 5}});
        owned<try_modern_cash>(0x10009f20, back);
        c.set({{5, c.r(3)}, {6, c.r(4)}, {3, local(result)}, {4, 100}, {7, 5}});
        owned<try_modern_cash>(0x1000b410, back + 24);
    }
    bool flag(unsigned reg) {
        c.set(0, byte(c.r(reg)));
        record(c.r(0));
        return c.r(0);
    }
    bool player(unsigned reg) {
        c.compare(0, Int(c.r(reg)), 11);
        return c.r(reg) == 11;
    }
    bool paid(unsigned reg) {
        c.compare(0, Int(c.r(reg)), 0);
        return Int(c.r(reg)) > 0;
    }
    bool known(unsigned reg) {
        c.compare(0, Int(c.r(reg)), -1);
        return c.r(reg) != Word(-1);
    }
    void position(Word value, Word genderOffset, Word back) {
        c.set({{3, value}, {6, local(genderOffset)}, {4, 0}, {5, 0}});
        owned<try_modern_database>(0x100c6bf0, back);
    }
    void clubLink(unsigned offset, Word back) {
        c.set(0, c.u32(c.r(28)));
        c.set({{3, c.r(31)}, {5, 2005}, {6, c.r(0) + c.r(offset)}});
        c.set(4, c.r(6) + 545);
        link(back);
    }
    void optionalTeam(unsigned key, Word back) {
        if (!known(key)) return;
        c.set(0, c.r(key) * 584);
        c.set(4, c.u32(c.r(28)));
        c.set({{3, c.r(31)}, {5, 2005}, {6, c.r(4) + c.r(0)}});
        c.set(4, c.r(6) + 545);
        link(back);
    }
    void namedClub(unsigned index, unsigned base, Word name, Word price, Word back) {
        c.set(5, c.r(base) + c.r(index));
        c.set(7, local(name));
        c.set(5, c.u8(c.r(5) + 571));
        c.set(8, c.r(base) + c.r(index) + 545);
        if (price) c.set(9, local(price));
        gender();
        format(back);
    }
    void named(Word id, Word name, Word back, Word price = 0) {
        c.set(6, c.r(23) * 584);
        c.set(0, c.u32(c.r(28)));
        c.set({{3, text()}, {4, pattern(id)}});
        namedClub(6, 0, name, price, back);
    }
    void signing(Word name) {
        if (paid(21) && player(19)) {
            if (flag(20)) return named(0x72f, name, 0x103878b4, 0x160);
            return named(0x7bd, name, 0x103878ec, 0x160);
        }
        if (flag(20)) return named(0x83b, name, 0x10387928);
        if (!player(19)) {
            position(c.r(19), 0x42, 0x10387948);
            c.set(5, c.u8(local(0x42)));
            c.set({{8, c.r(3)}, {3, text()}, {4, pattern(0x8a2)}, {7, local(name)}});
            gender();
            return format(0x10387968);
        }
        if (known(23)) return named(0x8f3, name, 0x103879a4);
        c.set({{3, text()}, {4, pattern(0x95b)}, {5, local(name)}});
        format(0x103879b8);
    }
    void sale(Word name) {
        if (!player(21)) {
            position(c.r(21), 0x41, 0x10387ac8);
            c.set(6, c.r(23) * 584);
            c.set(0, c.u32(c.r(28)));
            c.set(7, c.u8(local(0x41)));
            c.set({{4, pattern(0x99a)}, {9, local(name)}, {5, c.r(0) + c.r(6)}});
            c.set(5, c.u8(c.r(5) + 571));
            c.set({{7, byte(c.r(7))}, {10, c.r(6) + 545}, {5, byte(c.r(5))}});
            c.put32(local(0x38), c.r(3));
            c.set({{3, text()}, {8, c.r(7)}, {6, c.r(5)}, {10, c.r(0) + c.r(10)}});
            return format(0x10387b08);
        }
        if (paid(19)) {
            if (flag(20)) return named(0xa11, name, 0x10387b50, 0xfc);
            return named(0xa9b, name, 0x10387b88, 0xfc);
        }
        if (flag(20)) return named(0xb15, name, 0x10387bc4);
        if (known(23)) return named(0xb78, name, 0x10387c00);
        c.set({{3, text()}, {4, pattern(0xbe0)}, {5, local(name)}});
        format(0x10387c14);
    }
    void deal(bool bought) {
        const Word name = bought ? 0x7a0 : 0x5ac;
        const unsigned given = bought ? 26 : 24, common = bought ? 24 : 26;
        const unsigned role = bought ? 19 : 21, amount = bought ? 21 : 19;
        c.set(22, c.u32(item() + 16));
        c.set(6, local(name));
        c.set(given, c.u32(item() + 20));
        c.set(7, 500);
        c.set(25, c.u32(item() + 24));
        c.set(9, c.r(22));
        c.set(common, c.u32(item() + 28));
        c.set(3, c.r(given));
        c.set(8, c.u32(item() + 36));
        c.set(4, c.r(25));
        c.set(0, c.u32(item() + 44));
        c.set(5, c.r(common));
        c.set(amount, c.u32(item() + 32));
        c.set(20, byte(c.r(8)));
        c.set(23, c.u32(item() + 40));
        c.set({{role, byte(c.r(0))}, {8, 1}});
        owned<try_modern_database>(0x100cb590, bought ? 0x10387838 : 0x10387a7c);
        if (paid(amount)) fee(c.r(amount), bought ? 0x4c : 0x48, bought ? 0x160 : 0xfc,
                              bought ? 0x10387850 : 0x10387a94);
        if (bought) signing(name);
        else sale(name);
        publish(bought ? 0x103879c4 : 0x10387c20);
        personLink(22, 22, given, 25, common, name, bought ? 0x103879e4 : 0x10387c40,
                   bought ? 0x10387a04 : 0x10387c60);
        optionalTeam(23, bought ? 0x10387a28 : 0x10387c84);
    }

    void previousClub(Word id, Word back, bool amount = false) {
        c.set(6, c.r(22) * 584);
        c.set(0, c.u32(c.r(28)));
        c.set({{3, text()}, {4, pattern(id)}, {5, c.r(0) + c.r(6)}});
        if (amount) c.set(8, local(0x98));
        c.set(5, c.u8(c.r(5) + 571));
        c.set(7, c.r(0) + c.r(6) + 545);
        gender();
        format(back);
    }
    void moved() {
        c.set(22, c.u32(item() + 16));
        c.set(3, c.u32(item() + 24));
        c.set(0, c.u32(item() + 28));
        const bool previous = known(22);
        c.set(4, c.u32(item() + 20));
        c.set({{19, byte(c.r(3))}, {3, byte(c.r(0))}});
        if (!previous) {
            c.set({{3, text()}, {4, pattern(0xdab)}});
            format(0x10387e28);
        } else if (paid(4) && player(3)) {
            fee(c.r(4), 0x44, 0x98, 0x10387cd0);
            if (flag(19)) previousClub(0xc21, 0x10387d20, true);
            else previousClub(0xc86, 0x10387d54, true);
        } else if (flag(19)) previousClub(0xcdb, 0x10387d8c);
        else if (!player(3)) {
            position(c.r(3), 0x40, 0x10387da8);
            c.set({{6, c.r(22) * 584}, {0, c.r(3)}});
            c.set(11, c.u32(c.r(28)));
            c.set(3, text());
            c.set(7, c.u8(local(0x40)));
            c.set({{10, c.r(0)}, {4, c.r(11) + c.r(6)}, {7, byte(c.r(7))}});
            c.set(5, c.u8(c.r(4) + 571));
            c.set({{9, c.r(11) + c.r(6) + 545}, {8, c.r(7)}, {4, pattern(0xd1a)}});
            gender();
            format(0x10387de8);
        } else previousClub(0xd6c, 0x10387e18);
        publish(0x10387e34);
        optionalTeam(22, 0x10387e58);
    }
    void left(bool loan) {
        const Word name = loan ? 0x354 : 0x480;
        const unsigned common = loan ? 24 : 23;
        c.set(19, c.u32(item() + 16));
        c.set(6, local(name));
        c.set(20, c.u32(item() + 20));
        c.set(7, 300);
        c.set(21, c.u32(item() + 24));
        c.set(9, c.r(19));
        c.set(common, c.u32(item() + 28));
        c.set(3, c.r(20));
        if (loan) c.set(22, c.u32(item() + 32));
        c.set({{4, c.r(21)}, {8, 1}, {5, c.r(common)}});
        owned<try_modern_database>(0x100cb590, loan ? 0x10387f54 : 0x10387e94);
        if (loan) {
            c.set(22, c.r(22) * 584);
            c.set(0, c.u32(c.r(28)));
            c.set({{3, text()}, {4, pattern(0xdc7)}});
            namedClub(22, 0, name, 0, 0x10387f84);
        } else {
            c.set({{3, text()}, {4, pattern(0xbe0)}, {5, local(name)}});
            format(0x10387ea4);
        }
        publish(loan ? 0x10387f90 : 0x10387eb0);
        personLink(loan ? 23 : 22, 19, 20, 21, common, name, loan ? 0x10387fb0 : 0x10387ed0,
                   loan ? 0x10387fd0 : 0x10387ef0);
        if (loan) clubLink(22, 0x10387fe8);
    }
};
} // namespace cm::aot::staff_records
