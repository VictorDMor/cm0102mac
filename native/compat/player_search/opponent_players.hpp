#pragma once
#include "opponent_text.hpp"
#include "candidates.hpp"

namespace cm::aot::player_search {
struct OpponentPlayers : OpponentText {
    using OpponentText::OpponentText;
    Word midfield() const { return at(0x1e4); }
    Word attacker() const { return at(0x158); }
    Word defender() const { return at(0x270); }
    Word first() const { return at(0x554); }
    Word second() const { return at(0x48c); }
    Word listed() const { return c.r(27); }

    void players() {
        c.set(18, invoke<0x10301470>(0x10300410, {c.r(22), listed(), them(), defender()}));
        c.set(19, invoke<0x103012d0>(0x10300428, {c.r(22), listed(), them(), midfield()}));
        invoke<0x103013a0>(0x10300440, {c.r(22), listed(), them(), attacker()});
    }
    void name(Word row, Word dest, Word back, Word form = 1) {
        c.set(3, c.u32(row + 8));
        c.set(6, dest);
        c.set(4, c.u32(row + 12));
        c.set(7, 200);
        c.set(5, c.u32(row + 16));
        c.set(8, form);
        c.set(9, c.u32(row + 4));
        invoke<0x100cb590>(back);
    }
    void link(Word one, Word two = 0) {
        c.set({{0, two ? 2u : 1u}, {25, 1}});
        c.put8(c.r(24), c.r(0));
        c.put32(c.r(26), keep(0, c.u32(one + 4)));
        if (two) c.put32(c.r(26) + 4, keep(0, c.u32(two + 4)));
    }
    bool marked(Word row, Word mask) { return bit(c.u32(row + 20), mask); }
    bool multiple(Word value) {
        const Int n = keep(0, std::int8_t(value));
        c.compare(0, n, 1);
        return n > 1;
    }
    void single(Word label, Word back) { phrase(back, {advice(), pool(label), first()}); }
    void pair(Word label, Word back, bool reverse = false) {
        phrase(back, {advice(), pool(label), reverse ? second() : first(), reverse ? first() : second()});
    }
    void teamPlayer(Word team, Word label, Word back) {
        const Word code = title(team, 5);
        phrase(back, {advice(), pool(label), code, code, first(), team + 545});
    }
    void injured() {
        name(listed(), first(), 0x103005a4);
        const Word flags = keep(3, c.u32(listed() + 20));
        if (bit(flags, 0x200)) single(0x6337, 0x103005c0);
        else if (bit(flags, 0x400)) single(0x6394, 0x103005dc);
        else if (bit(flags, 0x100)) single(0x63f6, 0x103005f8);
        else single(0x6454, 0x1030060c);
        link(listed());
    }
    void mixed() {
        name(midfield(), first(), 0x10300660);
        name(attacker(), second(), 0x10300680);
        name(midfield(), at(0x3c4), 0x103006a0, 5);
        name(attacker(), at(0x2fc), 0x103006c0, 5);
        if (marked(midfield(), 0x1000) && marked(attacker(), 0x4000)) {
            const Word code = title(us(), 6);
            phrase(0x10300700, {advice(), pool(0x64af), 100, code, code, second(), first(), us() + 545});
        } else if (marked(attacker(), 4)) {
            c.set(6, c.u8(us() + 571));
            c.set({{4, at(0x3c4)}, {0, at(0x2fc)}, {3, advice()}});
            c.put32(at(56), c.r(4));
            const Word code = keep(6, std::int8_t(c.r(6)));
            c.set({{4, pool(0x6577)}, {8, second()}});
            c.put32(at(60), c.r(0));
            phrase(0x10300748, {advice(), pool(0x6577), 100, code, code, second(), first(), us() + 545});
        } else pair(0x66b6, 0x10300760);
        link(midfield(), attacker());
    }
    void twoAttackers() {
        const Word other = attacker() + Candidate::stride;
        name(attacker(), first(), 0x103007b8);
        name(other, second(), 0x103007d8);
        pair(0x6745, 0x103007ec);
        link(attacker(), other);
    }
    void twoMidfielders() {
        const Word other = midfield() + Candidate::stride;
        name(midfield(), first(), 0x10300844);
        name(other, second(), 0x10300864);
        const Word flags = keep(3, c.u32(midfield() + 20));
        if (bit(flags, 0x1000) && marked(other, 1)) {
            if (bit(flags, 0x2000)) pair(0x67d6, 0x10300898, true);
            else pair(0x6872, 0x103008b0, true);
        } else {
            const Word peer = keep(4, c.u32(other + 20));
            if (bit(peer, 0x1000) && bit(flags, 1)) {
                if (bit(peer, 0x2000)) pair(0x67d6, 0x103008e4, true);
                else pair(0x6872, 0x103008fc);
            } else pair(0x690c, 0x10300914);
        }
        link(midfield(), other);
    }
    void twoDefenders() {
        const Word other = defender() + Candidate::stride;
        name(defender(), first(), 0x1030096c);
        name(other, second(), 0x1030098c);
        const Word code = title(them(), 5);
        phrase(0x103009b0, {advice(), pool(0x6990), code, code, first(), second(), them() + 545});
        link(defender(), other);
    }

    bool feature(Word mask) { return bit(c.r(3), mask); }
    bool remember(Word mask) {
        const Word selected = keep(4, c.r(3) & mask);
        record(selected);
        return selected != 0;
    }
    bool remembered() {
        c.compare(0, Int(c.r(4)), 0);
        return c.r(4) != 0;
    }
    void strong() {
        if (feature(0x1000000) && feature(0x200000)) {
            c.set(7, c.u8(them() + 571));
            c.set(0, us() + 545);
            c.set(5, c.u8(us() + 571));
            c.set(3, advice());
            const Word away = keep(7, std::int8_t(c.r(7)));
            c.set(4, pool(0x6b92));
            const Word home = keep(5, std::int8_t(c.r(5)));
            c.put32(at(56), c.r(0));
            phrase(0x10300abc, {advice(), pool(0x6b92), home, home, away, away, first(), them() + 545});
        } else if (feature(0x100000)) teamPlayer(us(), 0x6ca3, 0x10300ae8);
        else if (feature(4)) teamPlayer(us(), 0x6d58, 0x10300b14);
        else if (remember(32) && feature(2)) teamPlayer(us(), 0x6e10, 0x10300b48);
        else if (remembered()) teamPlayer(us(), 0x6eae, 0x10300b74);
        else teamPlayer(us(), 0x6f66, 0x10300b98);
    }
    void limited() {
        if (remember(0x80000) && feature(0x1000000) && feature(0x200000))
            single(0x6ff9, 0x10300bcc);
        else if (remembered() && feature(0x800000) && feature(0x200000))
            teamPlayer(us(), 0x705e, 0x10300c08);
        else if (remembered() && feature(0x800000)) teamPlayer(us(), 0x710f, 0x10300c3c);
        else if (feature(0x400000) && feature(0x1000000)) teamPlayer(us(), 0x719f, 0x10300c70);
        else if (feature(4)) teamPlayer(us(), 0x724d, 0x10300c9c);
        else if (remember(32) && feature(2)) teamPlayer(us(), 0x72e2, 0x10300cd0);
        else if (remembered()) {
            const Word code = title(them(), 6);
            phrase(0x10300d00, {advice(), pool(0x738a), 100, code, code, first(), them() + 545});
        } else single(0x745b, 0x10300d14);
    }
    void describeAttacker() {
        c.set(3, c.u32(attacker() + 20));
        if (feature(0x10000)) return single(0x6a23, 0x10300a20);
        if (feature(0x20000)) return teamPlayer(us(), 0x6aa8, 0x10300a4c);
        if (feature(0x8000)) return single(0x6b3e, 0x10300a68);
        const Int ability = keep(0, c.i16(attacker() + 24));
        c.compare(0, ability, 160);
        if (ability > 160) return strong();
        if (below(ability, 100)) return limited();
        if (below(ability, 125)) {
            if (feature(0x80000)) single(0x74c4, 0x10300d38);
            else if (remember(32) && feature(2)) teamPlayer(us(), 0x7536, 0x10300d6c);
            else if (remembered()) teamPlayer(us(), 0x75c7, 0x10300d98);
            else single(0x7696, 0x10300dac);
        } else {
            if (feature(1)) single(0x770b, 0x10300dc8);
            else if (remember(32) && feature(2)) teamPlayer(us(), 0x7779, 0x10300dfc);
            else if (remembered()) teamPlayer(us(), 0x7823, 0x10300e28);
            else single(0x78f3, 0x10300e3c);
        }
    }
    void individuals() {
        if (flag(c.r(3)) && marked(listed(), 0x100)) {
            name(attacker(), first(), 0x10300a04);
            describeAttacker();
            link(attacker());
        } else if (flag(c.r(19)) && marked(midfield(), 0x1000) && marked(listed(), 0x400)) {
            name(midfield(), first(), 0x10300e94);
            // The original tests the second slot even with only one midfield.
            if (marked(midfield() + Candidate::stride, 1)) single(0x7962, 0x10300eb0);
            else single(0x79a9, 0x10300ec4);
            link(midfield());
        } else if (flag(c.r(19)) && marked(listed(), 0x400) && marked(midfield(), 1)) {
            name(midfield(), first(), 0x10300f1c);
            single(0x7a26, 0x10300f2c);
            link(midfield());
        } else if (flag(c.r(19)) && marked(listed(), 0x400) && marked(midfield(), 2)) {
            name(midfield(), first(), 0x10300f84);
            single(0x7a9f, 0x10300f94);
            link(midfield());
        } else if (flag(c.r(18))) {
            name(defender(), first(), 0x10300fd4);
            c.set(3, c.u32(defender() + 20));
            if (feature(128)) teamPlayer(them(), 0x7b33, 0x10301000);
            else if (feature(0x80000)) teamPlayer(them(), 0x7bbd, 0x1030102c);
            else teamPlayer(them(), 0x7c3b, 0x10301050);
            link(defender());
        } else if (flag(c.r(19))) {
            name(midfield(), first(), 0x10301090);
            teamPlayer(them(), 0x7ca4, 0x103010b0);
            link(midfield());
        } else fallback();
    }

    void fallback() {
        const Word middle = keep(3, c.u8(traits() + 1));
        if (flag(middle) && attribute(2) && attribute(0)) analysis(0x7d25, 0x10301108);
        else if (flag(middle) && !attribute(2) && !attribute(0)) analysis(0x7dc7, 0x1030114c);
        else if (attribute(2) && attribute(0) && !flag(middle)) {
            c.set(7, c.u8(us() + 571));
            c.set(3, comparison());
            c.set(5, c.u8(them() + 571));
            c.set(4, pool(0x7e3e));
            const Word home = keep(7, std::int8_t(c.r(7)));
            const Word away = keep(5, std::int8_t(c.r(5)));
            phrase(0x103011a0, {comparison(), pool(0x7e3e), away, away, home, home, them() + 545, us() + 545});
            c.set(23, 1);
        } else if (flag(middle)) analysis(0x7f10, 0x103011cc);
        else if (attribute(4)) analysis(0x7f84, 0x103011fc);
        else if (attribute(9)) analysis(0x8020, 0x10301230);
    }

    void teamAdvice() {
        const Word option = keep(4, c.u8(traits() + 5));
        if (flag(option) && !attribute(11) && ranking() > 0) phrase(0x10300480, {advice(), pool(0x6114)});
        else if (flag(option)) club(us(), advice(), 0x614b, 0x103004ac);
        else if (attribute(7)) club(us(), advice(), 0x61ce, 0x103004dc);
        else {
            const Word left = keep(3, c.u8(traits()));
            if (flag(left) && attribute(2)) club(us(), advice(), 0x6240, 0x10300518);
            else {
                const Word middle = keep(4, c.u8(traits() + 1));
                if (flag(middle) && !attribute(2) && !flag(left)) phrase(0x1030054c, {advice(), pool(0x62b5)});
                else if (flag(middle)) phrase(0x10300568, {advice(), pool(0x6308)});
                else return;
            }
        }
        c.set(25, 1);
    }
    void select() {
        players();
        if (below(keep(0, std::int8_t(c.r(20))), 2)) teamAdvice();
        else if (flag(c.r(22)) && marked(listed(), 0x40000)) injured();
        else if (flag(c.r(3)) && flag(c.r(19)) && marked(midfield(), 1)) mixed();
        else if (multiple(c.r(3)) && marked(listed(), 0x100)) twoAttackers();
        else if (multiple(c.r(19)) && marked(listed(), 0x400)) twoMidfielders();
        else if (multiple(c.r(18)) && marked(listed(), 0x200)) twoDefenders();
        else individuals();
    }
};

inline void formatOpponent(State& s, Port* port) {
    OpponentPlayers f(s, 0x102ffd00, port);
    const Word stop = f.c.lr();
    if (f.enter()) {
        f.coach();
        if (!f.outlook(stop)) return;
        f.select();
        f.conclude();
    }
    f.finish<18>(OpponentPlayers::frame, f.c.r(3));
}
} // namespace cm::aot::player_search
