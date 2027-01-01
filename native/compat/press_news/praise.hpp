#pragma once
#include "message.hpp"

namespace cm::aot::press_news {
// These four stories store an identical ten-word introduction. The
// reporter depends on the player's current reputation. The extra coin
// toss for a first-team chance uses the club's reputation instead.
struct Praise : Message {
    using Message::Message;
    bool ready(unsigned player, unsigned team) {
        return c.r(player) && test(c.r(player) + 20) && test(c.r(player) + 12) && present(team) &&
               test(c.r(team) + 44) && test(c.r(team) + 60, 3) && test(c.r(3) + 16) && test(c.r(team) + 144);
    }
    void introduce(unsigned player, unsigned team, Word story, Word start) {
        create(story, start);
        subject(player, 0, start + 0x10);
        present(team);
        setWord(4, c.u32(c.r(team)), start + 0x64);
        c.set(5, c.u32(c.r(player) + 20));
        c.set({{0, 7250}, {3, local()}, {4, 5}});
        c.set(6, Word(c.i16(c.r(5) + 10)));
        const Word different = c.r(6) ^ 7250;
        carry(different, 1);
        c.set(0, Word(Int(different) >> 1) - (different & c.r(6)));
        c.set(5, 1 + (c.r(0) >> 31));
        owned<try_modern_news>(0x102cb4b0, start + 0xa8);
        c.set(player, c.u32(c.r(team) + 144));
        c.set({{3, local()}, {4, 6}});
        subject(player, 6, start + 0xbc);
    }
    void goodForm() {
        save<32>();
        spill(31);
        c.set(31, c.r(4));
        spill(30);
        c.set(30, c.r(3));
        record(c.r(30));
        push(0x130);
        if (ready(30, 31)) {
            introduce(30, 31, 3038, 0x100ec380);
            toClub(31, 0x100ec48c);
        }
        restore<30>(0x130);
    }
    void award() {
        save<32>();
        spill(31);
        c.set(31, c.r(5));
        spill(30);
        c.set(30, c.r(4));
        spill(29);
        c.set(29, c.r(3));
        record(c.r(29));
        push(0x130);
        if (ready(29, 30) && present(31)) {
            introduce(29, 30, 3043, 0x100ed2b0);
            setWord(10, c.u32(c.r(31)), 0x100ed3b8);
            toClub(30, 0x100ed3cc);
        }
        restore<29>(0x130);
    }
    void turnaround() {
        save<32>();
        spill(31);
        c.set(31, c.r(6));
        spill(30);
        c.set(30, c.r(5));
        spill(29);
        c.set(29, c.r(4));
        spill(28);
        c.set(28, c.r(3));
        record(c.r(28));
        push(0x130);
        if (ready(28, 29) && present(30)) {
            introduce(28, 29, 3041, 0x100ec7f8);
            setWord(10, c.u32(c.r(30)), 0x100ec900);
            setWord(11, c.r(31), 0x100ec910);
            toClub(29, 0x100ec924);
        }
        restore<28>(0x130);
    }
    void firstTeam() {
        save<32>();
        spill(31);
        c.set(31, c.toc(-0x7b84));
        spill(30);
        c.set(30, c.toc(-0x7b90));
        spill(29);
        c.set(29, c.r(4));
        spill(28);
        c.set(28, c.r(3));
        record(c.r(28));
        push(0x130);
        if (ready(28, 29)) {
            introduce(28, 29, 3042, 0x100ecd40);
            c.set(0, Word(c.i16(c.r(29) + 492)));
            c.compare(0, Int(c.r(0)), 6250);
            if (Int(c.r(0)) > 6250) {
                advanceOne(31, 30, 0x100ece6c);
                c.set(3, c.u32(c.r(31)));
                c.set(0, c.u32(c.r(30)));
                c.set(3, c.u16(c.r(3)));
                const auto sum = c.r(3) + c.r(0);
                c.set(3, sum >> 31);
                c.set(0, (sum & 1) ^ c.r(3));
                c.set(5, c.r(0) - c.r(3));
            } else c.set(5, 0);
            setWord(10, c.r(5), 0x100ecea8);
            toClub(29, 0x100ecebc);
        }
        restore<28>(0x130);
    }
};
inline void award(State& s, Port* p) { Praise(s, 0x100ed220, p).award(); }
inline void turnaround(State& s, Port* p) { Praise(s, 0x100ec760, p).turnaround(); }
inline void firstTeam(State& s, Port* p) { Praise(s, 0x100eccb0, p).firstTeam(); }
inline void goodForm(State& s, Port* p) { Praise(s, 0x100ec300, p).goodForm(); }
} // namespace cm::aot::press_news
