#pragma once
#include "complaints.hpp"

namespace cm::aot::press_news {
struct Unrest : Complaint {
    using Complaint::Complaint;
    bool nonzeroDraw(Word back) {
        advance<31>(back);
        c.set(3, c.u32(c.r(31)));
        c.set(0, c.u32(c.r(28)));
        const auto sum = c.u16(c.r(3)) + c.r(0);
        c.set(3, sum >> 31);
        c.set(0, Word(Int(sum) % 4));
        record(c.r(0));
        return c.r(0);
    }
    Word three(Word back, Word offset) {
        advance<31>(back);
        c.set(5, c.u32(c.r(31)));
        c.set(3, 0x55550000);
        c.set(4, c.u32(c.r(28)));
        c.set(0, 0x55555556);
        c.set(3, c.u16(c.r(5)));
        c.set(4, c.r(3) + c.r(4));
        const Word value = Word(Int(c.r(4)) % 3);
        c.set(0, c.r(4) - value);
        return value + offset;
    }
    Int attribute(unsigned reg, Word field, Int threshold) {
        c.set(0, Word(c.i8(c.r(reg) + field)));
        c.compare(0, Int(c.r(0)), threshold);
        return Int(c.r(0));
    }
    // The favourite-club call can change the very trait used for
    // the next branch. Even an unsuccessful check consumes its draw.
    Word dispute() {
        c.set(0, c.u8(c.r(24) + 103));
        c.compare(0, Int(c.r(0)), 1);
        if (c.r(0) == 1 && nonzeroDraw(0x100ea750)) return 0;
        if (attribute(24, 103, 5) < 5) {
            c.set(4, c.u32(c.r(24) + 36));
            c.set(3, c.r(24));
            owned<try_modern_database>(0x100da0b0, 0x100ea7a4);
            c.set(0, byte(c.r(3)));
            record(c.r(0));
            if (c.r(0) && !nonzeroDraw(0x100ea7cc)) return 0;
        }
        if (attribute(24, 103, 5) < 5 && nonzeroDraw(0x100ea834)) return 1;
        if (attribute(24, 103, 15) > 15 && nonzeroDraw(0x100ea89c)) return 2;
        return 3;
    }
    Word reason() {
        c.set(0, byte(c.r(26)));
        record(c.r(0));
        if (!c.r(0)) return dispute();
        c.compare(0, Int(c.r(0)), 2);
        if (c.r(0) != 2) return three(0x100eaa2c, 0);
        if (attribute(24, 103, 15) <= 15) return three(0x100ea9d0, 3);
        if (attribute(25, 103, 5) < 5) return 0;
        if (test(c.r(25) + 20, 3) && attribute(3, 68, 5) < 5) return 1;
        if (present(3) && attribute(3, 63, 5) < 5) return 2;
        return three(0x100ea974, 3);
    }
    void run() {
        save<24>();
        c.set(24, c.r(3));
        record(c.r(24));
        c.set(27, c.toc(-0x7bf0));
        c.set(28, c.toc(-0x7b90));
        c.set(25, c.r(4));
        c.set(29, c.toc(-0x7b8c));
        c.set(26, c.r(5));
        c.set(30, c.toc(-0x7b88));
        c.set(31, c.toc(-0x7b84));
        push(0x140);
        if (c.r(24) && test(c.r(24) + 20) && present(25) && (!test(c.r(24) + 36, 4) || enabled(27, 0x100ea65c))) {
            create(3015, 0x100ea674);
            subject(24, 0, 0x100ea684);
            subject(25, 4, 0x100ea6d0);
            setWord(8, byte(c.r(26)), 0x100ea71c);
            setWord(9, reason(), 0x100eaa6c);
            c.set(3, c.u32(c.r(27)));
            c.set(4, local());
            c.set(5, c.u32(c.r(24) + 36));
            owned<try_modern_news>(0x102cc140, 0x100eaa7c);
        }
        finish<24>(0x140, c.r(3));
    }
};
inline void unrest(State& s, Port* p) { Unrest(s, 0x100ea600, p).run(); }
} // namespace cm::aot::press_news
