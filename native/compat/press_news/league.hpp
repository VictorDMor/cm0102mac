#pragma once
#include "text.hpp"
#include "cash_adapter.hpp"

namespace cm::aot::press_news {
struct TransferRules : Text {
    using Text::Text;
    void send() {
        save<32>();
        spill(31);
        c.set({{31, c.r(3)}, {4, 4033}});
        save_link();
        c.set(5, 0);
        allocate_frame(0x130);
        create(4033, 0x100edb14);
        setWord(0, byte(c.r(31)), 0x100edb24);
        c.set(3, c.toc(-0x7bf0));
        c.set(4, local());
        c.set(3, c.u32(c.r(3)));
        owned<try_modern_news>(0x102cc8e0, 0x100edb34);
        restore<31>(0x130);
    }
    void render() {
        save<32>();
        spill(31);
        c.set(31, c.toc(-0x55fc));
        spill(30);
        c.set(30, c.r(5));
        spill(29);
        c.set({{29, c.r(4)}, {4, 0}});
        push(0x13d0);
        get(0x100edb7c);
        c.set(0, byte(c.r(29)));
        record(c.r(0));
        const bool full = c.r(0), announced = c.r(3);
        c.compare(0, Int(c.r(3)), 0);
        const Word pattern = full ? (announced ? 0x24d0 : 0x25e7) : (announced ? 0x273f : 0x2764);
        c.set({{3, local()}, {4, c.r(31) + pattern}});
        format(full ? (announced ? 0x100edb98 : 0x100edba8) : (announced ? 0x100edbcc : 0x100edbdc));
        show(30, 0x38, full ? 0x100edbb4 : 0x100edbe8);
        restore<29>(0x13d0);
    }
};
inline void transferRules(State& s, Port* p) { TransferRules(s, 0x100edaf0, p).send(); }
inline void transferRulesText(State& s, Port* p) { TransferRules(s, 0x100edb50, p).render(); }

struct Insurance : Text {
    using Text::Text;
    void send() {
        save<32>();
        spill(31);
        c.set({{31, c.r(5)}, {5, 0}});
        spill(30);
        c.set({{30, c.r(4)}, {4, 4034}});
        spill(29);
        c.set(29, c.r(3));
        push(0x130);
        create(4034, 0x100edc44);
        subject(30, 0, 0x100edc54);
        setWord(4, c.r(31), 0x100edca0);
        setWord(5, c.u32(c.r(29)), 0x100edcb0);
        toClub(29, 0x100edcc4);
        restore<29>(0x130);
    }
    void payout() {
        c.put32(local(), c.r(23));
        c.set({{3, local()}, {4, 6}});
        owned<try_modern_cash>(0x10009f20, 0x100edd8c);
        c.set({{5, c.r(3)}, {6, c.r(4)}, {3, local(0x3c)}, {4, 100}, {7, 6}});
        owned<try_modern_cash>(0x1000b410, 0x100edda4);
    }
    void body(bool full) {
        constexpr Person retired{29, 28, 27, 26};
        if (full) payout();
        name(retired, 0xa0, full ? 1 : 5, full ? 0x100eddc4 : 0x100ede8c);
        const unsigned index = full ? 23 : 6;
        c.set(index, c.r(24) * 584);
        c.set(0, c.u32(c.r(31)));
        c.set({{3, local(0x104)}, {4, c.r(22) + (full ? 0x2787u : 0x285cu)}, {5, c.r(0) + c.r(index)}});
        if (full) c.set(9, local(0x3c));
        else c.set(8, local(0xa0));
        c.set(5, c.u8(c.r(5) + 571));
        c.set(full ? 8 : 7, c.r(0) + c.r(index) + 545);
        if (full) c.set({{10, local(0xa0)}, {7, 100}});
        c.set(5, byte(c.r(5)));
        c.set(6, c.r(5));
        format(full ? 0x100eddfc : 0x100edebc);
        show(25, 0x104, full ? 0x100ede08 : 0x100edec8);
        profileLink(retired, 22, 30, 25, 0xa0, full ? 0x100ede28 : 0x100edee8, 2007);
        if (!full) return;
        // The text already used the short name. Only the club link
        // checks for a negative key, and it uses the long name.
        c.compare(0, Int(c.r(24)), -1);
        if (Int(c.r(24)) < 0) return;
        c.set(0, c.u32(c.r(31)));
        c.set({{3, c.r(25)}, {5, 2005}, {6, c.r(0) + c.r(23)}});
        c.set(4, c.r(6) + 494);
        link(0x100ede68);
    }
    void render() {
        save<21>();
        c.set(24, c.r(4));
        c.set(30, c.toc(-0x7be0));
        c.set(22, c.toc(-0x55fc));
        c.set(21, c.r(3));
        c.set(31, c.toc(-0x7be8));
        c.set({{25, c.r(5)}, {4, 0}});
        push(0x14c0);
        readName(c.r(21), {29, 28, 27, 26}, 0, 0x100edd10);
        field(c.r(21), 4, 0x100edd60);
        c.set(23, c.r(3));
        field(c.r(21), 5, 0x100edd70);
        c.set(0, byte(c.r(24)));
        record(c.r(0));
        c.set(24, c.r(3));
        body(c.r(0) != 0);
        finish<21>(0x14c0, c.r(3));
    }
};
inline void insurance(State& s, Port* p) { Insurance(s, 0x100edc10, p).send(); }
inline void insuranceText(State& s, Port* p) { Insurance(s, 0x100edce0, p).render(); }
} // namespace cm::aot::press_news
