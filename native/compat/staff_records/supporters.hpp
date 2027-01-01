#pragma once
#include "event.hpp"
#include "database_adapter.hpp"
#include "engine/random/draw.hpp"

namespace cm::aot::staff_records {
struct Supporters : Event {
    using Event::Event;
    void honour() {
        initialize(0x103865f0);
        c.set(8, c.u8(c.r(26) + 4));
        c.set(7, 53);
        c.set(3, c.u16(c.r(26) + 2));
        c.set(6, c.r(23) & 65535);
        c.set(5, Word(c.i16(c.r(26))));
        c.set(0, Word(std::int8_t(c.r(27))));
        c.put16(at() + 2, c.r(3));
        c.set({{3, records.address}, {4, c.r(24)}});
        c.put16(at(), c.r(5));
        c.set(5, at());
        c.put8(at() + 4, c.r(8));
        c.put8(at() + type, c.r(7));
        c.set(7, c.u32(c.r(25)));
        c.put32(at() + club, c.r(7));
        c.put32(at() + data, c.r(6));
        c.put32(at() + data + 4, c.r(0));
        append(0x10386638);
    }

    // A signed byte gives a bound in [-106,149]. Only the ordinary
    // integer draw is possible. A zero bound skips this draw entirely.
    void preferenceDraw() {
        c.set(0, Word(c.i8(c.r(24) + 101)));
        c.s.wr<1>(guest::reg::xer_ca, c.r(0) <= 21);
        c.set(27, 21 - c.r(0));
        c.compare(0, Int(c.r(27)), 0);
        if (!c.r(27)) {
            c.set(26, 0);
            return;
        }
        advance<31>(0x10386674);
        c.set({{0, 0xffff0001}, {3, 0xffff0000}});
        c.compare(0, Int(c.r(27)), -65535);
        c.set(3, c.u32(c.r(31)));
        c.compare(0, Int(c.r(27)), 0);
        c.set(0, c.u32(c.r(28)));
        c.set(3, c.u16(c.r(3)) + c.r(0));
        const Word value = Word(engine::random::bounded(c.r(3), Int(c.r(27))));
        c.set({{0, Int(c.r(27)) < 0 ? 0 - value : value}, {26, value}});
    }
    bool favour() {
        advance<31>(0x103867c0);
        c.set(5, c.u32(c.r(31)));
        c.set(3, 0x66660000);
        c.set(4, c.u32(c.r(28)));
        c.set(0, 0x66666667);
        c.set(3, c.u16(c.r(5)));
        c.set(4, c.r(3) + c.r(4));
        carry(high(c.r(0), c.r(4)), 2);
        c.set(3, c.r(4) >> 31);
        c.set(0, Word(Int(c.r(4)) % 10));
        c.compare(0, Int(c.r(26)), Int(c.r(0)));
        return Int(c.r(26)) < Int(c.r(0));
    }
    void preference(bool clubList) {
        if (clubList) advance<31>(0x10386874);
        else {
            c.set(3, c.r(5));
            advance<31>(0x1038681c, true);
        }
        c.set(5, c.u32(c.r(31)));
        c.set(3, c.r(clubList ? 25 : 24));
        c.set(0, c.u32(c.r(28)));
        c.set(4, c.r(clubList ? 24 : 25));
        c.set(5, c.u16(c.r(5)));
        const Word flag = Word(Int(c.r(5) + c.r(0)) % 2);
        c.set({{0, flag}, {5, flag}});
        if (clubList) owned<try_modern_database>(0x100d95e0, 0x103868ac);
        else owned<try_modern_database>(0x100da110, 0x10386854);
    }
    void run() {
        save<22>();
        c.set(28, c.toc(-0x7b90));
        c.set(22, records.address);
        c.set(29, c.toc(-0x7b8c));
        c.set(24, c.r(4));
        c.set(30, c.toc(-0x7b88));
        c.set(25, c.r(5));
        c.set(31, c.toc(-0x7b84));
        c.set(23, c.r(6));
        c.set(26, c.toc(-0x7b80));
        c.set(27, c.r(7));
        push(0xb0);
        honour();
        preferenceDraw();
        if (favour()) {
            preference(false);
            preference(true);
        }
        finish<22>(0xb0, c.r(3));
    }
};
inline void supporters(State& s, Port* p) { Supporters(s, 0x103865b0, p).run(); }
} // namespace cm::aot::staff_records
