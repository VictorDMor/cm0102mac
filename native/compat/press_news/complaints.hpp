#pragma once
#include "text.hpp"
#include "compat/runtime/pooled_draw.hpp"

namespace cm::aot::press_news {
inline void draw(State& s, Port* p) { compat::pooled_draw<0x100e94a0, -0x55f8>(s, p); }

struct Complaint : Message {
    using Message::Message;
    bool enabled(unsigned events, Word back) {
        c.set(3, c.u32(c.r(events)));
        owned<try_modern_news>(0x102cdbf0, back);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        return c.r(0);
    }
    void distribute(unsigned events, Word back) {
        c.set(3, c.u32(c.r(events)));
        c.set(4, local());
        c.set(5, c.u32(c.r(29) + 36));
        owned<try_modern_news>(0x102cc140, back);
    }
    void send(bool settled) {
        save<32>();
        spill(31);
        c.set(31, c.toc(-0x7bf0));
        spill(30);
        c.set(30, c.r(4));
        spill(29);
        c.set(29, c.r(3));
        record(c.r(29));
        push(0x130);
        if (c.r(29) && test(c.r(29) + 20) && present(30) && (!settled || test(c.r(30) + 20)) &&
            (!test(c.r(29) + 36, 4) || enabled(31, settled ? 0x100eb63c : 0x100eaf80))) {
            create(settled ? 3018 : 3016, settled ? 0x100eb654 : 0x100eaf98);
            subject(29, 0, settled ? 0x100eb664 : 0x100eafa8);
            if (settled) subject(30, 4, 0x100eb6b0);
            else {
                setWord(4, c.u32(c.r(30)), 0x100eaff4);
                c.set({{3, c.r(29)}, {4, 0}});
                owned<try_modern_database>(0x100d3040, 0x100eb000);
                c.set(0, byte(c.r(3)));
                record(c.r(0));
                if (c.r(0)) setWord(5, 1, 0x100eb018);
                else setWord(5, 0, 0x100eb02c);
            }
            distribute(31, settled ? 0x100eb6fc : 0x100eb03c);
        }
        restore<29>(0x130);
    }
    // A single draw chooses the wording. Zero mentions motivation.
    // The other two results share the complaint about the schedule.
    void trainingReason() {
        advanceOne(28, 31, 0x100eb360);
        c.set(4, c.u32(c.r(28)));
        c.set(3, 0x55550000);
        c.set(5, c.u32(c.r(31)));
        c.set(0, 0x55555556);
        c.set(6, c.u16(c.r(4)) + c.r(5));
        const Word remainder = Word(Int(c.r(6)) % 3);
        c.set(0, c.r(6) - remainder);
        setWord(5, remainder, 0x100eb3a0);
    }
    void training() {
        save<32>();
        spill(31);
        c.set(31, c.toc(-0x7b90));
        spill(30);
        c.set(30, c.toc(-0x7bf0));
        spill(29);
        c.set(29, c.r(3));
        record(c.r(29));
        spill(28);
        c.set(28, c.toc(-0x7b84));
        push(0x130);
        if (c.r(29) && test(c.r(29) + 20) && test(c.r(29) + 36, 4) && enabled(30, 0x100eb2c0)) {
            create(3021, 0x100eb2d8);
            subject(29, 0, 0x100eb2e8);
            c.set(5, c.u32(c.r(29) + 36));
            c.set({{3, local()}, {4, 4}});
            c.set(5, c.u32(c.r(5)));
            owned<try_modern_news>(0x102cb4b0, 0x100eb338);
            trainingReason();
            distribute(30, 0x100eb3b0);
        }
        restore<28>(0x130);
    }
};
inline void role(State& s, Port* p) { Complaint(s, 0x100eaf30, p).send(false); }
inline void settled(State& s, Port* p) { Complaint(s, 0x100eb5e0, p).send(true); }
inline void training(State& s, Port* p) { Complaint(s, 0x100eb270, p).training(); }
} // namespace cm::aot::press_news
