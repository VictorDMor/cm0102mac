#pragma once
#include "text.hpp"

namespace cm::aot::press_news {
struct TrainingReportText : Text {
    using Text::Text;
    static constexpr Person player{28, 27, 26, 25}, author{24, 23, 22, 21};
    void concern() {
        const auto reason = Int(c.r(17));
        c.compare(0, reason, 2);
        if (reason < 2) c.compare(0, reason, 0);
        else if (reason > 2) c.compare(0, reason, 4);
        // All four generic results (5..8) share one paragraph.
        constexpr Word phrases[] = {0x1334, 0x13f9, 0x149a, 0x1568, 0x1611, 0x16f0};
        const Word index = reason >= 0 && reason <= 4 ? Word(reason) : 5;
        c.set({{3, c.r(31)}, {4, c.r(30) + phrases[index]}, {6, local()}, {7, local(0x1c8)}, {5, 100}});
        format(0x100ec048 + 28 * index);
    }
    void praise() {
        const auto reason = Int(c.r(17));
        c.compare(0, reason, 1);
        if (reason < 1) c.compare(0, reason, 0);
        c.set(3, c.r(31));
        if (reason == 0) {
            c.set({{4, c.r(30) + 0x1770}, {6, local()}, {7, local(0x1c8)}, {5, 100}});
            format(0x100ec108);
        } else if (reason == 1) {
            c.set({{4, c.r(30) + 0x182c}, {6, local(0x1c8)}, {7, local()}, {5, 100}});
            format(0x100ec124);
        } else {
            c.set({{4, c.r(30) + 0x18e1}, {5, local()}, {6, local(0x1c8)}});
            format(0x100ec13c);
        }
    }
    void article() {
        name(author, 0x38, 1, 0x100ebfdc);
        name(player, 0x1c8, 1, 0x100ebffc);
        c.compare(0, Int(c.r(18)), 999);
        if (c.r(18) == 999) praise();
        else concern();
        c.set({{3, c.r(20)}, {4, c.r(31)}});
        publish(0x100ec148);
        profileLink(player, 17, 29, 20, 0x1c8, 0x100ec168);
        profileLink(author, 17, 29, 20, 0x38, 0x100ec1a8);
    }
    void brief() {
        const Word sum = c.r(17) + c.r(28);
        c.set(3, sum >> 31);
        c.set(0, Word(Int(sum) % 2));
        record(c.r(0));
        const bool aboutPlayer = c.r(0);
        const auto subject = aboutPlayer ? player : author;
        const Word buffer = aboutPlayer ? 0x1c8 : 0x38;
        const Word start = aboutPlayer ? 0x100ec284 : 0x100ec204;
        name(subject, buffer, 5, start);
        c.set({{3, c.r(31)}, {4, c.r(30) + (aboutPlayer ? 0x19ceu : 0x1999u)}, {5, local(buffer)}});
        format(start + 16);
        c.set({{3, c.r(20)}, {4, c.r(31)}});
        publish(start + 28);
        profileLink(subject, 17, 29, 20, buffer, start + 60);
    }
    void render() {
        save<17>();
        c.set(19, c.r(4));
        c.set(29, c.toc(-0x7be0));
        c.set(30, c.toc(-0x55fc));
        c.set(18, c.r(3));
        c.set(31, c.toc(-0x7bb8));
        c.set({{20, c.r(5)}, {4, 0}});
        push(0x3a0);
        readName(c.r(18), player, 0, 0x100ebf00);
        readName(c.r(18), author, 4, 0x100ebf50);
        field(c.r(18), 8, 0x100ebfa0);
        c.set(17, c.r(3));
        field(c.r(18), 9, 0x100ebfb0);
        c.set(0, byte(c.r(19)));
        record(c.r(0));
        c.set(18, c.r(3));
        if (c.r(0)) article();
        else brief();
        finish<17>(0x3a0, c.r(3));
    }
};
inline void trainingReportText(State& s, Port* p) { TrainingReportText(s, 0x100ebed0, p).render(); }
} // namespace cm::aot::press_news
