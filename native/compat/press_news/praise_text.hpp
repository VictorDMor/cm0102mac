#pragma once
#include "text.hpp"
#include "formatted_output_adapter.hpp"

namespace cm::aot::press_news {
struct PraiseText : Text {
    using Text::Text;
    // Save the source before the last name fetch can reuse its register.
    void readStory(Word source, Person player, Person manager, unsigned team, unsigned paper, Word first) {
        readName(source, player, 0, first);
        field(source, 4, first + 0x50);
        c.set(team, c.r(3));
        field(source, 5, first + 0x60);
        c.set(paper, c.r(3));
        readName(source, manager, 6, first + 0x70);
        field(source, 10, first + 0xc0);
    }
    void newspaper(unsigned code, unsigned pool, Word buffer, Word pattern, Word back) {
        c.compare(0, Int(c.r(code)), 1);
        const bool localPaper = c.r(code) == 1;
        c.set({{3, local(buffer)}, {4, c.r(pool) + pattern + (localPaper ? 0u : 0x33u)}, {5, c.r(pool) + 0x1a1d}});
        format(localPaper ? back : back + 20);
    }
    void form() {
        constexpr Person player{26, 25, 24, 23}, manager{22, 21, 29, 20};
        readName(c.r(29), player, 0, 0x100ec4e0);
        field(c.r(29), 4, 0x100ec530);
        field(c.r(29), 5, 0x100ec53c);
        c.set(28, c.r(3));
        readName(c.r(29), manager, 6, 0x100ec54c);
        name(player, 0x204, 1, 0x100ec5b0);
        name(manager, 0x74, 1, 0x100ec5d0);
        c.compare(0, Int(c.r(28)), 1);
        const bool localPaper = c.r(28) == 1;
        c.set({{3, local(0x40)}, {4, c.r(27) + (localPaper ? 0x19f8u : 0x1a1eu)}, {5, c.r(27) + 0x1a1d}});
        format(localPaper ? 0x100ec5e8 : 0x100ec5fc);
        c.set({{0, local(0x74)}, {3, local(0x394)}});
        c.put32(local(), c.r(0));
        c.set({{4, c.r(27) + 0x1a49}, {9, local(0x204)}, {10, local(0x40)}, {5, 100}, {6, 0}, {7, 0}, {8, 100}});
        format(0x100ec628);
        show(30, 0x394, 0x100ec634);
        profileLink(player, 27, 31, 30, 0x204, 0x100ec654);
    }
    void goodForm() {
        save<20>();
        c.set(31, c.toc(-0x7be0));
        c.set(29, c.r(3));
        c.set(27, c.toc(-0x55fc));
        c.set(30, c.r(5));
        push(0x1750, 4);
        if (c.r(0)) form();
        else headline({20, 21, 22, 23}, 27, 31, 30, c.r(27) + 0x1b3a, 0x204, 0x100ec680);
        finish<20>(0x1750, c.r(3));
    }
    void firstChance() {
        constexpr Person player{27, 26, 25, 24}, manager{23, 22, 21, 20};
        readStory(c.r(20), player, manager, 30, 31, 0x100ecf10);
        c.set(4, c.toc(-0x7be8));
        c.set({{18, c.r(3)}, {0, c.r(30) * 584}, {3, c.r(26)}});
        c.set(6, c.u32(c.r(4)));
        c.set(30, c.r(6) + c.r(0));
        name(player, 0x204, 1, 0x100ed004);
        name(manager, 0x74, 1, 0x100ed024);
        newspaper(31, 29, 0x40, 0x1d81, 0x100ed03c);
        c.compare(0, Int(c.r(18)), 0);
        if (c.r(18)) {
            c.set(5, Word(c.i8(c.r(30) + 578)));
            c.set({{3, local(0x394)}, {4, c.r(29) + 0x1ded}, {7, c.r(30) + 494}, {8, local(0x204)},
                   {9, local(0x40)}, {10, local(0x74)}, {6, c.r(5)}});
            format(0x100ed080);
        } else {
            c.set(7, c.u8(c.r(30) + 571));
            c.set(4, local(0x40));
            c.set(5, c.u8(c.r(30) + 578));
            c.set({{0, c.r(30) + 545}, {7, byte(c.r(7))}, {3, local(0x394)}});
            c.put32(local(), c.r(4));
            c.set(5, byte(c.r(5)));
            c.set({{6, c.r(5)}, {8, c.r(7)}});
            c.put32(local(0x3c), c.r(0));
            c.set({{4, c.r(29) + 0x1f20}, {9, c.r(30) + 494}, {10, local(0x204)}});
            format(0x100ed0c0);
        }
        show(19, 0x394, 0x100ed0cc);
        profileLink(player, 18, 28, 19, 0x204, 0x100ed0ec);
        clubLink(19, 30, 545, 0x100ed120);
        clubLink(19, 30, 494, 0x100ed134);
    }
    void firstTeam() {
        save<18>();
        c.set(28, c.toc(-0x7be0));
        c.set(20, c.r(3));
        c.set(29, c.toc(-0x55fc));
        c.set(19, c.r(5));
        push(0x1760, 4);
        if (c.r(0)) firstChance();
        else headline({18, 21, 20, 22}, 18, 28, 19, c.r(29) + 0x204a, 0x204, 0x100ed140);
        finish<18>(0x1760, c.r(3));
    }
    void changeOfFortunes() {
        constexpr Person player{25, 24, 23, 22}, manager{21, 20, 19, 18};
        readStory(c.r(17), player, manager, 28, 29, 0x100ec980);
        c.set(30, c.r(3));
        field(c.r(17), 11, 0x100eca50);
        c.set(0, c.r(3));
        c.set(4, c.toc(-0x7be8));
        c.set({{5, c.r(0)}, {3, local(0x84)}});
        c.set(7, c.u32(c.r(4)));
        c.set({{6, c.r(28) * 584}, {4, c.r(27) + 0x1b67}, {0, c.r(30) * 584}});
        c.set({{28, c.r(7) + c.r(6)}, {30, c.r(7) + c.r(0)}});
        auto& s = c.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            0x100eca7c, s.formatted_output_original, s.formatted_output_entry_original, s.formatted_output_original_resume,
            s.formatted_output_observer);
        name(player, 0x278, 1, 0x100eca9c);
        name(manager, 0xe8, 1, 0x100ecabc);
        newspaper(29, 27, 0x50, 0x1b6a, 0x100ecad4);
        c.set(9, c.u8(c.r(30) + 571));
        c.set(3, local(0x50));
        c.set(7, c.u8(c.r(28) + 571));
        c.set(0, c.r(28) + 494);
        c.set(5, c.u8(c.r(28) + 578));
        c.set({{9, byte(c.r(9))}, {7, byte(c.r(7))}, {4, local(0x278)}});
        c.put32(local(), c.r(3));
        c.set({{5, byte(c.r(5))}, {3, c.r(28) + 545}, {11, local(0x84)}});
        c.put32(local(0x3c), c.r(0));
        c.set({{0, c.r(30) + 545}, {6, c.r(5)}, {8, c.r(7)}});
        c.put32(local(0x40), c.r(4));
        c.set({{10, c.r(9)}, {4, c.r(27) + 0x1bd6}});
        c.put32(local(0x44), c.r(3));
        c.set(3, local(0x408));
        c.put32(local(0x48), c.r(11));
        c.put32(local(0x4c), c.r(0));
        format(0x100ecb48);
        show(31, 0x408, 0x100ecb54);
        profileLink(player, 17, 26, 31, 0x278, 0x100ecb74);
        clubLink(31, 28, 545, 0x100ecba8);
        clubLink(31, 28, 494, 0x100ecbbc);
        clubLink(31, 30, 494, 0x100ecbd0);
    }
    void turnaround() {
        save<17>();
        c.set(26, c.toc(-0x7be0));
        c.set(17, c.r(3));
        c.set(27, c.toc(-0x55fc));
        c.set(31, c.r(5));
        push(0x17d0, 4);
        if (c.r(0)) changeOfFortunes();
        else headline({18, 19, 20, 21}, 17, 26, 31, c.r(27) + 0x1d44, 0x278, 0x100ecbdc);
        finish<17>(0x17d0, c.r(3));
    }
};
inline void goodFormText(State& s, Port* p) { PraiseText(s, 0x100ec4b0, p).goodForm(); }
inline void firstTeamText(State& s, Port* p) { PraiseText(s, 0x100ecee0, p).firstTeam(); }
inline void turnaroundText(State& s, Port* p) { PraiseText(s, 0x100ec950, p).turnaround(); }
} // namespace cm::aot::press_news
