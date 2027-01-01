#pragma once
#include "text.hpp"

namespace cm::aot::press_news {
struct ComplaintText : Text {
    using Text::Text;
    void clause(bool training) {
        constexpr Person player{26, 25, 24, 23};
        readName(c.r(29), player, 0, training ? 0x100eb404 : 0x100eb094);
        field(c.r(29), 4, training ? 0x100eb454 : 0x100eb0e4);
        field(c.r(29), 5, training ? 0x100eb460 : 0x100eb0f0);
        c.set(29, training ? c.r(3) : byte(c.r(3)));
        name(player, 0x38, 1, training ? 0x100eb484 : 0x100eb114);
        if (training) c.compare(0, Int(c.r(29)), 0);
        else {
            c.set(0, byte(c.r(29)));
            record(c.r(0));
        }
        const bool first = training ? !c.r(29) : c.r(29) != 0;
        const Word pattern = training ? (first ? 0x111d : 0x118a) : (first ? 0xfcb : 0x1069);
        c.set({{3, c.r(28)}, {4, c.r(27) + pattern}, {5, local()}});
        format(training ? (first ? 0x100eb4a0 : 0x100eb4b4) : (first ? 0x100eb12c : 0x100eb140));
        c.set({{3, c.r(30)}, {4, c.r(28)}});
        publish(training ? 0x100eb4c0 : 0x100eb14c);
        profileLink(player, 27, 31, 30, 0x38, training ? 0x100eb4e0 : 0x100eb16c);
    }
    void summary(bool training) {
        constexpr Person player{23, 24, 25, 26};
        readName(c.r(29), player, 0, training ? 0x100eb50c : 0x100eb198);
        name(player, 0x38, 5, training ? 0x100eb570 : 0x100eb1fc);
        c.set({{3, c.r(28)}, {4, c.r(27) + (training ? 0x11e3u : 0x10e6u)}, {5, local()}});
        format(training ? 0x100eb580 : 0x100eb20c);
        c.set({{3, c.r(30)}, {4, c.r(28)}});
        publish(training ? 0x100eb58c : 0x100eb218);
        profileLink(player, 27, 31, 30, 0x38, training ? 0x100eb5ac : 0x100eb238);
    }
    void run(bool training) {
        save<23>();
        c.set(31, c.toc(-0x7be0));
        c.set(29, c.r(3));
        c.set(27, c.toc(-0x55fc));
        c.set(30, c.r(5));
        c.set(28, c.toc(-0x7bb8));
        push(0x1f0, 4);
        if (c.r(0)) clause(training);
        else summary(training);
        finish<23>(0x1f0, c.r(3));
    }
    void settled() {
        save<19>();
        c.set(29, c.toc(-0x7be0));
        c.set(26, c.r(3));
        c.set(30, c.toc(-0x55fc));
        c.set(27, c.r(5));
        c.set(31, c.toc(-0x7bb8));
        push(0x390, 4);
        const bool full = c.r(0);
        const Person first = full ? Person{25, 24, 23, 22} : Person{19, 20, 21, 22};
        const Person second = full ? Person{21, 28, 20, 19} : Person{23, 28, 24, 25};
        const Word begin = full ? 0x100eb754 : 0x100eb8d4;
        readName(c.r(26), first, 0, begin);
        readName(c.r(26), second, 4, begin + 0x50);
        name(second, 0x38, full ? 1 : 5, begin + 0xb4);
        name(first, 0x1c8, full ? 1 : 5, begin + 0xd4);
        c.set({{3, c.r(31)}, {4, c.r(30) + (full ? 0x121eu : 0x12d3u)}, {5, local(0x1c8)}, {6, local()}});
        format(begin + 0xe8);
        c.set({{3, c.r(27)}, {4, c.r(31)}});
        publish(begin + 0xf4);
        profileLink(first, 26, 29, 27, 0x1c8, begin + 0x114);
        profileLink(second, 26, 29, 27, 0x38, begin + 0x154);
        finish<19>(0x390, c.r(3));
    }
};
inline void roleText(State& s, Port* p) { ComplaintText(s, 0x100eb060, p).run(false); }
inline void trainingText(State& s, Port* p) { ComplaintText(s, 0x100eb3d0, p).run(true); }
inline void settledText(State& s, Port* p) { ComplaintText(s, 0x100eb720, p).settled(); }
} // namespace cm::aot::press_news
