#pragma once
#include "description.hpp"
#include "date_adapter.hpp"

namespace cm::aot::staff_records {
struct PrizeText : Description<false> {
    using Description::Description;
    void print(Word back) {
        auto& s = c.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original, s.formatted_output_original_resume,
            s.formatted_output_observer);
    }
    void season(Word address, Word split, Word back, bool annual = false) {
        if (split) {
            const Word quotient = high(0x51eb851f, c.r(7));
            if (annual) c.set(5, c.r(7) - c.r(5));
            carry(quotient, 5);
            const Word hundreds = Word(Int(quotient) >> 5);
            c.set(0, (hundreds + (hundreds >> 31)) * 100);
            c.set({{3, local(address)}, {4, pattern(0x29d)}, {6, c.r(7) - c.r(0)}});
            print(back);
        } else {
            if (annual) c.set(5, c.r(7));
            c.set({{3, local(address)}, {4, pattern(0x2a5)}});
            print(back + (annual ? 20 : 16));
        }
    }
    void label(Word id, Word year, Word back, bool individual) {
        const unsigned idx = individual ? 6 : 22;
        c.set(idx, c.r(22) * 104);
        c.set(0, c.u32(c.r(24)));
        c.set({{3, text()}, {4, pattern(id)}, {5, c.r(0) + c.r(idx)}, {7, local(year)}});
        c.set(5, c.u8(c.r(5) + 100));
        c.set(8, c.r(0) + c.r(idx) + 48);
        gender();
        format(back);
    }
    void awardLink(Word back) {
        c.set(0, c.u32(c.r(24)));
        c.set({{3, c.r(31)}, {5, 2004}, {6, c.r(0) + c.r(22)}});
        c.set(4, c.r(6) + 48);
        link(back);
    }
    void individual() {
        c.set(3, c.u32(item() + 24));
        c.set(4, c.u32(item() + 20));
        c.set(0, c.u32(item() + 28));
        c.set(5, byte(c.r(3)));
        record(c.r(5));
        c.set(22, c.u32(item() + 16));
        c.set({{7, c.r(4) & 65535}, {23, byte(c.r(0))}});
        season(0x84, c.r(5), 0x1038714c, true);
        c.compare(0, Int(c.r(23)), 1);
        if (c.r(23) == 1) label(0x2a8, 0x84, 0x10387198, true);
        else {
            c.compare(0, Int(c.r(23)), 2);
            if (c.r(23) == 2) label(0x307, 0x84, 0x103871d4, true);
            else label(0x370, 0x84, 0x10387208, true);
        }
        publish(0x10387214);
        c.set(0, c.r(22) * 104);
        c.set(4, c.u32(c.r(24)));
        c.set({{3, c.r(31)}, {5, 2004}, {6, c.r(4) + c.r(0)}});
        c.set(4, c.r(6) + 48);
        link(0x10387230);
    }
    void teamSelection() {
        c.set(0, c.u32(item() + 24));
        c.set(3, c.u32(item() + 20));
        c.set(0, byte(c.r(0)));
        record(c.r(0));
        c.set(22, c.u32(item() + 16));
        c.set(5, c.r(3) & 65535);
        if (c.r(0)) c.set(7, c.r(5) + c.r(0));
        season(0x70, c.r(0), 0x10387284);
        label(0x3dc, 0x70, 0x103872c4, false);
        publish(0x103872d0);
        awardLink(0x103872e8);
    }
    void monthly() {
        c.set(3, c.u32(item() + 16));
        c.set(0, c.u32(item() + 20));
        c.set(22, c.r(3) * 104);
        c.set(23, c.u32(c.r(24)));
        c.set(0, c.r(0) & 255);
        c.set({{4, c.r(23) + c.r(22)}, {3, byte(c.r(0))}});
        c.set(25, Word(c.i8(c.r(4) + 100)));
        owned<try_modern_date>(0x107189d0, 0x1038731c);
        c.set({{7, c.r(22) + 48}, {8, c.r(3)}, {3, text()}, {5, c.r(25)}, {6, c.r(25)}, {4, pattern(0x442)}});
        c.set(7, c.r(23) + c.r(7));
        format(0x1038733c);
        publish(0x10387348);
        awardLink(0x10387360);
    }
    void fanChoice() {
        c.set(0, c.u32(item() + 20));
        c.set(3, c.u32(item() + 16));
        c.compare(0, Int(c.r(0)), 0);
        c.set(5, c.r(3) & 65535);
        if (c.r(0)) c.set(7, c.r(5) + 1);
        season(0x50, c.r(0), 0x103873b0);
        c.set({{3, local(0x28c)}, {4, pattern(0x4a0)}});
        format(0x103873cc);
        c.set({{3, text()}, {4, pattern(0x4be)}, {5, local(0x50)}, {6, local(0x28c)}});
        format(0x103873e0);
        publish(0x103873ec);
        c.set(0, c.u32(item() + 8));
        c.set(3, c.r(31));
        c.set(6, c.u32(c.r(28)));
        c.set({{4, local(0x28c)}, {0, c.r(0) * 584}, {5, 2022}});
        c.set(6, c.r(6) + c.r(0));
        link(0x1038740c);
    }
};
} // namespace cm::aot::staff_records
