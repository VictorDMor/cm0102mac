#pragma once
#include "text.hpp"
#include "injury_unit_adapter.hpp"
#include "tactics_adapter.hpp"

namespace cm::aot::press_news {
struct Scout : Message {
    using Message::Message;
    bool eligible() {
        c.set(4, c.toc(-0x7b80));
        c.set(3, c.r(31));
        owned<try_modern_database>(0x100d9440, 0x100e9418);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        if (!c.r(0)) return false;
        c.set(3, c.toc(-0x7ba0));
        if (test(c.r(3), 3)) {
            c.set(4, c.r(30));
            owned<try_modern_injury_unit>(0x1018c340, 0x100e9438);
            if (present(3)) return false;
        }
        // The shortlist passes the interested club. Check its squad
        // here even though the story is sent to the player's employer.
        c.set(3, c.toc(-0x7a6c));
        c.set({{4, c.r(31)}, {5, c.r(30)}, {6, 0}});
        c.set(3, c.u32(c.r(3)));
        owned<try_modern_tactics>(0x103b05c0, 0x100e9458);
        c.set(0, byte(c.r(3)));
        c.compare(0, Int(c.r(0)), -1);
        return Int(c.r(0)) >= 0;
    }
    void story() {
        advanceOne(29, 28, 0x100e9348);
        c.set(4, c.u32(c.r(29)));
        c.set(3, 0x55550000);
        c.set(6, c.u32(c.r(28)));
        c.set(0, 0x55555556);
        c.set(7, c.u16(c.r(4)) + c.r(6));
        c.set(6, high(c.r(0), c.r(7)));
        c.set(28, Word(Int(c.r(7)) % 3));
        c.set(0, c.r(7) - c.r(28));
        create(4029, 0x100e938c);
        subject(30, 0, 0x100e939c);
        setWord(4, c.u32(c.r(31)), 0x100e93e8);
        c.set(5, c.u32(c.r(30) + 36));
        c.set({{3, local()}, {4, 5}});
        c.set(5, c.u32(c.r(5)));
        owned<try_modern_news>(0x102cb4b0, 0x100e93fc);
        setWord(6, c.r(28), 0x100e940c);
        if (!eligible()) return;
        c.set(3, c.toc(-0x7bf0));
        c.set(4, local());
        c.set(5, c.u32(c.r(30) + 36));
        c.set(3, c.u32(c.r(3)));
        owned<try_modern_news>(0x102cc140, 0x100e9478);
    }
    void send() {
        save<32>();
        spill(31);
        c.set(31, c.r(4));
        spill(30);
        c.set(30, c.r(3));
        record(c.r(30));
        spill(29);
        c.set(29, c.toc(-0x7b84));
        spill(28);
        c.set(28, c.toc(-0x7b90));
        push(0x130);
        if (c.r(30) && test(c.r(30) + 20) && test(c.r(30) + 36) && present(31)) story();
        restore<28>(0x130);
    }
};
inline void scout(State& s, Port* p) { Scout(s, 0x100e92d0, p).send(); }

struct ScoutText : Text {
    using Text::Text;
    void fullText() {
        c.compare(0, Int(c.r(21)), 1);
        if (Int(c.r(21)) < 1) c.compare(0, Int(c.r(21)), 0);
        const bool first = !c.r(21), second = c.r(21) == 1;
        c.set(6, c.r(31) * 584);
        c.set(0, c.u32(c.r(30)));
        c.set({{3, c.r(29)}, {4, c.r(28) + (first ? 0u : second ? 0x97u : 0x149u)},
               {5, c.r(0) + c.r(6)}, {9, local()}});
        c.set(5, c.u8(c.r(5) + 571));
        c.set({{8, c.r(0) + c.r(6) + 545}, {7, 100}, {5, byte(c.r(5))}});
        c.set(6, c.r(5));
        format(first ? 0x100e9b34 : second ? 0x100e9b6c : 0x100e9ba4);
    }
    void render() {
        save<21>();
        c.set(27, c.toc(-0x7be0));
        c.set(21, c.r(3));
        c.set(28, c.toc(-0x55fc));
        c.set(22, c.r(5));
        c.set(29, c.toc(-0x7bb8));
        c.set(30, c.toc(-0x7be8));
        push(0x200, 4);
        const bool full = c.r(0);
        const Person player = full ? Person{26, 25, 24, 23} : Person{23, 24, 25, 26};
        readName(c.r(21), player, 0, full ? 0x100e9a58 : 0x100e9c18);
        field(c.r(21), 4, full ? 0x100e9aa8 : 0x100e9c68);
        if (full) c.set(31, c.r(3));
        field(c.r(21), 5, full ? 0x100e9ab8 : 0x100e9c74);
        field(c.r(21), 6, full ? 0x100e9ac4 : 0x100e9c80);
        if (full) c.set(21, c.r(3));
        name(player, 0x38, full ? 1 : 5, full ? 0x100e9ae8 : 0x100e9ca0);
        if (full) fullText();
        else {
            c.set({{3, c.r(29)}, {4, c.r(28) + 0x1f7}, {5, local()}});
            format(0x100e9cb0);
        }
        c.set({{3, c.r(22)}, {4, c.r(29)}});
        publish(full ? 0x100e9bb0 : 0x100e9cbc);
        profileLink(player, 21, 27, 22, 0x38, full ? 0x100e9bd0 : 0x100e9cdc, full ? 2007 : 2010);
        if (full) {
            c.set(0, c.r(31) * 584);
            c.set(4, c.u32(c.r(30)));
            c.set({{3, c.r(22)}, {5, 2005}, {6, c.r(4) + c.r(0)}});
            c.set(4, c.r(6) + 545);
            link(0x100e9c0c);
        }
        finish<21>(0x200, c.r(3));
    }
};
inline void scoutText(State& s, Port* p) { ScoutText(s, 0x100e9a20, p).render(); }
} // namespace cm::aot::press_news
