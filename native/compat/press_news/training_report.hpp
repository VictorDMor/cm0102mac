#pragma once
#include "message.hpp"
#include "contract_manager_adapter.hpp"

namespace cm::aot::press_news {
struct TrainingReport : Message {
    using Message::Message;
    bool young(Int boundary) {
        c.set(0, byte(c.u16(c.r(24) + 92)));
        c.compare(0, Int(c.r(0)), boundary);
        return Int(c.r(0)) < boundary;
    }
    void praise() {
        c.set(0, byte(c.u16(c.r(24) + 92)));
        c.compare(0, Int(c.r(0)), 24);
        if (Int(c.r(0)) > 24) {
            advance<31>(0x100ebba0);
            c.set(5, c.u32(c.r(31)));
            c.set(3, local());
            c.set(0, c.u32(c.r(28)));
            c.set(4, 8);
            c.set(5, c.u16(c.r(5)));
            c.set(24, 9);
            const auto sum = c.r(5) + c.r(0);
            c.set(0, (sum & 1) ^ (sum >> 31));
            c.set(5, c.r(0) - (sum >> 31));
            owned<try_modern_news>(0x102cb4b0, 0x100ebbd8);
        } else {
            advance<31>(0x100ebbfc);
            c.set(4, c.u32(c.r(31)));
            c.set(3, 0x55550000);
            c.set(5, c.u32(c.r(28)));
            c.set(0, 0x55555556);
            c.set(6, c.u16(c.r(4)) + c.r(5));
            c.set(24, 9);
            const Word choice = Word(Int(c.r(6)) % 3);
            c.set(0, c.r(6) - choice);
            setWord(8, choice, 0x100ebc40);
        }
        setWord(c.r(24), 999, 0x100ebc50);
    }
    // For the next two comparisons reuse the cursor fetched into r5.
    // The limit load precedes the move and the comparison follows the store.
    void next(Word back) {
        c.set(0, c.u32(c.r(30)));
        c.set(3, c.r(5) + 2);
        c.put32(c.r(31), c.r(3));
        c.compare_logical(0, c.r(3), c.r(0));
        if (c.r(3) <= c.r(0)) return;
        c.put32(c.r(31), c.r(29));
        auto& s = c.s;
        service<0x1077b770, try_modern_rng_core, rng_core_entries>(
            back, s.rng_original, s.rng_entry_original, s.rng_original_resume, s.rng_observer);
        c.set(0, c.r(3) & 0xffff);
        c.put32(c.r(28), c.r(0));
    }
    bool belowSevenWayDraw(Word trait) {
        c.set(5, c.u32(c.r(31)));
        c.set(3, 0x92490000);
        c.set(6, c.u8(c.r(24) + trait));
        c.set(0, 0x92492493);
        c.set(4, c.u16(c.r(5)));
        c.set(3, c.u32(c.r(28)));
        c.set({{6, byte(c.r(6))}, {4, c.r(4) + c.r(3)}});
        const Word product = high(c.r(0), c.r(4)) + c.r(4);
        carry(product, 2);
        c.set(3, product >> 31);
        c.set(0, Word(Int(c.r(4)) % 7));
        c.compare(0, Int(c.r(6)), Int(c.r(0)));
        return Int(c.r(6)) < Int(c.r(0));
    }
    bool struggling() {
        c.set(3, 0x30000);
        c.set(4, c.u32(c.r(26) + 80));
        c.set(0, c.r(4) & 0x30321);
        record(c.r(0));
        return c.r(0);
    }
    Word concern() {
        c.set(3, c.u32(c.r(27)));
        c.set(4, c.r(24));
        owned<try_modern_contract_manager>(0x10082f20, 0x100ebc60);
        c.set(26, c.r(3));
        record(c.r(26));
        if (c.r(26)) {
            c.set(3, c.u32(c.r(27)));
            c.set({{4, c.r(24)}, {5, c.r(26)}});
            owned<try_modern_contract_manager>(0x1007c140, 0x100ebc78);
        } else c.set(3, 4);
        c.set(0, byte(c.r(3)));
        c.compare(0, Int(c.r(0)), 4);
        if (Int(c.r(0)) >= 4) {
            c.compare(0, Int(c.r(0)), 7);
            if (c.r(0) == 7) return 4;
            // With no contract the original still reads the flags at +80.
            return struggling() ? 3 : 5;
        }
        advance<31>(0x100ebcac);
        if (belowSevenWayDraw(0x67)) return 0;
        next(0x100ebd1c);
        if (belowSevenWayDraw(0x63)) return 1;
        if (young(21)) {
            next(0x100ebd9c);
            c.set(3, c.u32(c.r(31)));
            c.set(4, c.u8(c.r(24) + 0x66));
            c.set(3, c.u16(c.r(3)));
            c.set(0, c.u32(c.r(28)));
            c.set(4, byte(c.r(4)));
            const Word sum = c.r(3) + c.r(0);
            c.set(3, sum >> 31);
            c.set(0, Word(Int(sum) % 8));
            c.compare(0, Int(c.r(4)), Int(c.r(0)));
            if (Int(c.r(4)) < Int(c.r(0))) return 2;
        }
        if (struggling()) return 3;
        advance<31>(0x100ebe1c);
        c.set(3, c.u32(c.r(31)));
        c.set(0, c.u32(c.r(28)));
        c.set(3, c.u16(c.r(3)) + c.r(0));
        const Word generic = Word(Int(c.r(3)) % 4);
        c.set(0, generic - (c.r(3) >> 31));
        c.set(3, generic);
        return generic + 5;
    }
    void run() {
        save<23>();
        c.set(24, c.r(3));
        record(c.r(24));
        c.set(27, c.toc(-0x7b7c));
        c.set(28, c.toc(-0x7b90));
        c.set(23, c.r(4));
        c.set(29, c.toc(-0x7b8c));
        c.set(25, c.r(5));
        c.set(30, c.toc(-0x7b88));
        c.set(26, c.r(6));
        c.set(31, c.toc(-0x7b84));
        push(0x150);
        if (c.r(24) && test(c.r(24) + 20) && present(23) && test(c.r(23) + 28) && present(25)) {
            create(5005, 0x100ebad0);
            subject(24, 0, 0x100ebae0);
            subject(23, 4, 0x100ebb2c);
            c.set(0, byte(c.r(26)));
            record(c.r(0));
            if (c.r(0)) praise();
            else {
                setWord(8, concern(), 0x100ebe8c);
                setWord(9, 0, 0x100ebe9c);
            }
            toClub(25, 0x100ebeb0);
        }
        finish<23>(0x150, c.r(3));
    }
};
inline void trainingReport(State& s, Port* p) { TrainingReport(s, 0x100eba60, p).run(); }
} // namespace cm::aot::press_news
