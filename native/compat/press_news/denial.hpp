#pragma once
#include "message.hpp"
#include "transfer_manager_native_adapter.hpp"

namespace cm::aot::press_news {
struct Denial : Message {
    using Message::Message;
    static constexpr Word notice = 0xb0;
    void recipients() {
        c.set(3, c.toc(-0x7b40));
        if (test(c.r(3), 3)) {
            c.set({{4, c.r(22)}, {6, local()}, {5, 216}, {7, 30}});
            owned<try_modern_transfer_manager_native>(0x103fc710, 0x100e9d80);
            c.set(31, c.r(3));
        } else c.set(31, 0);
    }
    void wording() {
        advance<30>(0x100e9e60);
        c.set(4, c.u32(c.r(30)));
        c.set(3, 0x55550000);
        c.set(5, c.u32(c.r(27)));
        c.set(0, 0x55555556);
        c.set(6, c.u16(c.r(4)) + c.r(5));
        const Word value = Word(Int(c.r(6)) % 3);
        c.set(0, c.r(6) - value);
        setWord(6, value, 0x100e9ea0, notice);
    }
    bool quoteChairman() {
        c.set({{3, c.r(22)}, {4, c.r(23)}});
        owned<try_modern_database>(0x100d9520, 0x100e9eac);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        if (c.r(0)) return true;
        if (!present(23) || !test(c.r(23) + 28, 3)) return false;
        c.set(25, Word(c.i8(c.r(3) + 54)));
        record(c.r(25));
        if (!c.r(25)) c.set(24, 0);
        else {
            // The signed byte always fits the unscaled draw. Widen the
            // remainder for the INT_MIN and -1 case.
            advance<30>(0x100e9efc);
            c.set(3, c.u32(c.r(30)));
            c.compare(0, Int(c.r(25)), 0);
            c.set(0, c.u32(c.r(27)));
            c.set(3, c.u16(c.r(3)) + c.r(0));
            c.set(0, Word(std::int64_t(Int(c.r(3))) % Int(c.r(25))));
            c.set(24, Int(c.r(25)) < 0 ? 0 - c.r(0) : c.r(0));
        }
        advance<30>(0x100ea048);
        c.set(5, c.u32(c.r(30)));
        c.set(3, 0x66660000);
        c.set(4, c.u32(c.r(27)));
        c.set(0, 0x66666667);
        c.set(3, c.u16(c.r(5)));
        c.set(4, c.r(3) + c.r(4));
        const auto product = high(c.r(0), c.r(4));
        carry(product, 3);
        c.set(3, product >> 31);
        c.set(0, Word(Int(c.r(4)) % 20));
        c.compare(0, Int(c.r(24)), Int(c.r(0)));
        return Int(c.r(24)) > Int(c.r(0));
    }
    void distribute() {
        bool worldwide = test(c.r(22) + 20, 3);
        if (worldwide) {
            c.set(0, Word(c.i16(c.r(3) + 12)));
            c.compare(0, Int(c.r(0)), 8000);
            worldwide = Int(c.r(0)) > 8000;
        }
        if (worldwide) {
            c.set(3, c.u32(c.r(26)));
            c.set(4, local(notice));
            owned<try_modern_news>(0x102cc8e0, 0x100ea10c);
        } else {
            c.set({{23, byte(c.r(31))}, {22, local()}, {24, 0}});
            for (;;) {
                c.compare(0, Int(c.r(24)), Int(c.r(23)));
                if (Int(c.r(24)) >= Int(c.r(23))) break;
                c.set(3, c.u32(c.r(26)));
                c.set(4, local(notice));
                c.set(5, c.u32(c.r(22)));
                owned<try_modern_news>(0x102cc140, 0x100ea134);
                c.set({{22, c.r(22) + 4}, {24, c.r(24) + 1}});
            }
        }
    }
    void run() {
        save<22>();
        c.set(22, c.r(3));
        record(c.r(22));
        c.set(26, c.toc(-0x7bf0));
        c.set(27, c.toc(-0x7b90));
        c.set(25, c.r(4));
        c.set(28, c.toc(-0x7b8c));
        c.set(23, c.r(5));
        c.set(29, c.toc(-0x7b88));
        c.set(24, c.r(6));
        c.set(30, c.toc(-0x7b84));
        push(0x1e0);
        if (c.r(22) && test(c.r(22) + 20) && present(25)) {
            recipients();
            create(4030, 0x100e9d9c, notice);
            subject(22, 0, 0x100e9dac, notice);
            if (present(24)) setWord(4, c.u32(c.r(24)), 0x100e9e00, notice);
            else setWord(4, Word(-1), 0x100e9e14, notice);
            present(25);
            setWord(5, c.u32(c.r(25)), 0x100e9e2c, notice);
            wording();
            if (quoteChairman()) subject(23, 7, 0x100ea098, notice);
            else setWord(7, Word(-1), 0x100ea0e8, notice);
            distribute();
        }
        finish<22>(0x1e0, c.r(3));
    }
};
inline void denial(State& s, Port* p) { Denial(s, 0x100e9d10, p).run(); }
} // namespace cm::aot::press_news
