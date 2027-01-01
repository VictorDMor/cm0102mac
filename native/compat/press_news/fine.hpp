#pragma once
#include "text.hpp"
#include "cash_adapter.hpp"

namespace cm::aot::press_news {
struct Fine : Text {
    using Text::Text;
    void distribute() {
        c.set(0, byte(c.r(28)));
        record(c.r(0));
        bool national = c.r(0);
        if (national) {
            c.set(0, Word(c.i16(c.r(27) + 492)));
            c.compare(0, Int(c.r(0)), 4750);
            national = Int(c.r(0)) > 4750;
        }
        c.set(3, c.u32(c.r(31)));
        c.set(4, local());
        if (national) {
            c.set(5, c.u32(c.r(27) + 44));
            owned<try_modern_news>(0x102cc400, 0x100ed850);
        } else {
            c.set(5, c.r(27));
            owned<try_modern_news>(0x102cc140, 0x100ed864);
        }
    }
    void send() {
        save<27>();
        c.set(27, c.r(3));
        record(c.r(27));
        c.set(31, c.toc(-0x7bf0));
        c.set({{28, c.r(4)}, {29, c.r(5)}});
        push(0x140);
        if (c.r(27) && test(c.r(27) + 44) && test(c.r(27) + 144)) {
            create(6028, 0x100ed74c);
            setWord(0, c.u32(c.r(27)), 0x100ed75c);
            if (test(c.r(27) + 144, 30)) subject(30, 1, 0x100ed778);
            else for (Word i = 1; i <= 4; ++i) setWord(i, Word(-1), 0x100ed7b8 + i * 16);
            c.set(5, c.u32(c.r(27) + 44));
            c.set({{3, local()}, {4, 5}});
            c.set(5, c.u32(c.r(5) + 104));
            owned<try_modern_news>(0x102cb4b0, 0x100ed80c);
            setWord(6, byte(c.r(28)), 0x100ed81c);
            setWord(7, c.r(29), 0x100ed82c);
            distribute();
        }
        finish<27>(0x140, c.r(3));
    }
    void amount() {
        c.set(5, c.toc(-0x7b98));
        c.set(8, c.r(23) * 296);
        c.set(6, c.toc(-0x7be8));
        c.set(4, local(0x240));
        c.set(9, c.u32(c.r(5)));
        c.set({{5, 120}, {0, c.r(31) * 584}});
        c.set(7, c.u32(c.r(6)));
        c.set(23, c.r(9) + c.r(8));
        c.put32(local(0x48), c.r(3));
        c.set({{6, 9}, {3, c.r(23)}, {31, c.r(7) + c.r(0)}});
        external(0x10168a00, 0x100ed960);
        c.set({{3, local(0x48)}, {4, 6}});
        owned<try_modern_cash>(0x10009f20, 0x100ed96c);
        c.set({{5, c.r(3)}, {6, c.r(4)}, {3, local(0x4c)}, {4, 500}, {7, 6}});
        owned<try_modern_cash>(0x1000b410, 0x100ed984);
    }
    void body() {
        name({27, 26, 25, 24}, 0x434, 1, 0x100ed9ac);
        c.compare(0, Int(c.r(29)), 0);
        const bool clubFirst = c.r(29);
        c.set(9, c.u8(c.r(31) + 571));
        c.set(0, clubFirst ? c.r(31) + 494 : local(0x240));
        c.set(7, c.u8(clubFirst ? c.r(23) + 277 : c.r(31) + 578));
        c.set(4, clubFirst ? local(0x4c) : c.r(31) + 494);
        c.set(5, c.u8(clubFirst ? c.r(31) + 578 : c.r(23) + 277));
        c.set({{9, byte(c.r(9))}, {7, byte(c.r(7))}, {3, clubFirst ? local(0x240) : local(0x4c)}});
        c.put32(local(), c.r(0));
        c.set({{5, byte(c.r(5))}, {0, c.r(31) + 545}, {8, c.r(7)}});
        c.put32(local(0x3c), c.r(4));
        c.set({{6, c.r(5)}, {10, c.r(9)}, {4, c.r(28) + (clubFirst ? 0x233au : 0x220au)}});
        c.put32(local(0x40), c.r(3));
        c.set(3, local(0x5c4));
        c.put32(local(0x44), c.r(0));
        format(clubFirst ? 0x100eda58 : 0x100eda04);
        show(30, 0x5c4, 0x100eda64);
        clubLink(30, 31, 545, 0x100eda78);
        clubLink(30, 31, 494, 0x100eda8c);
    }
    void brief() {
        c.set(7, c.u8(c.r(31) + 571));
        c.set(3, local(0x5c4));
        c.set(5, c.u8(c.r(23) + 277));
        c.set({{4, c.r(28) + 0x246e}, {7, byte(c.r(7))}, {9, c.r(23) + 251},
               {5, byte(c.r(5))}, {10, c.r(31) + 545}});
        c.set({{6, c.r(5)}, {8, c.r(7)}});
        format(0x100edabc);
        show(30, 0x5c4, 0x100edac8);
        clubLink(30, 31, 494, 0x100edadc);
    }
    void render() {
        save<21>();
        c.set(22, c.r(4));
        c.set(28, c.toc(-0x55fc));
        c.set({{21, c.r(3)}, {30, c.r(5)}, {4, 0}});
        push(0x1980);
        get(0x100ed8a8);
        c.set(31, c.r(3));
        readName(c.r(21), {27, 26, 25, 24}, 1, 0x100ed8b8);
        field(c.r(21), 5, 0x100ed908);
        c.set(23, c.r(3));
        field(c.r(21), 6, 0x100ed918);
        c.set(29, c.r(3));
        field(c.r(21), 7, 0x100ed928);
        amount();
        c.set(0, byte(c.r(22)));
        record(c.r(0));
        if (c.r(0)) body();
        else brief();
        finish<21>(0x1980, c.r(3));
    }
};
inline void fine(State& s, Port* p) { Fine(s, 0x100ed700, p).send(); }
inline void fineText(State& s, Port* p) { Fine(s, 0x100ed880, p).render(); }
} // namespace cm::aot::press_news
