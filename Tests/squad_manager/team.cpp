#include "fixture.hpp"
#include "compat/squad_manager/team.hpp"
namespace cm::checks::squads {
namespace {
constexpr Word root = 0x104ad120, clear = 0x10778300, related = 0x100ce320, pick = 0x10210c50, sort = 0x10768300;
constexpr Word find = 0x10082f90, read = 0x104add10, write = 0x104ade40, absolute = 0x10775540, remaining = 0x104ad840,
               managed = 0x1014c2e0;
constexpr Word other = fixture + 0x1b00, employment = fixture + 0x4400, comparator = fixture + 0x4800;
constexpr Word number = 0x40, pending = 0x41, role = 0x60;
Word slot(Word i) {
    return fixture + 0x2800 + i * 0x80;
}
auto roster(Word size, bool preserve = false) {
    auto s = input(root);
    guest::Cpu c(*s);
    c.set({{4, club}, {5, 0xbef20100u + preserve}});
    c.put32(toc - 0x7b7c, cells + 4);
    c.put32(cells + 4, employment);
    c.put32(toc - 0x7be4, cells);
    c.put32(cells, 100);
    c.put32(toc - 0x7980, comparator);
    for (Word i = 0; i < size; ++i) {
        auto p = slot(i);
        c.put32(p, i);
        c.put32((i < 50 ? club : other) + 0x98 + 4 * (i % 50), p);
    }
    return s;
}
struct Selection {
    Word count;
    bool human = false, sibling = false;
    unsigned places = 20;
    bool gaps = false;
    void choose(guest::Cpu& c) const {
        const auto sp = c.sp();
        require(c.r(3) == sp + 0x80 && c.r(4) == count && c.r(5) == sp + 0x58 && c.r(6) == 11 && c.r(7) == 9 &&
                    c.r(8) == sp + 0x210 && c.r(9) == 0x5840 && c.r(10) == club,
                "Lineup arguments");
        constexpr Word masks[]{1,    0x804, 0x84, 0x210, 0x204, 0x204, 0x810, 0x210, 0x240, 0x240,
                               0x90, 0x10,  1,    4,     0x40,  0x40,  0x10,  4,     0x40,  4};
        for (Word i = 0; i < 20; ++i) require(c.u16(c.r(5) + 2 * i) == masks[i], "Formation mask");
        for (Word i = 0; i < 7; ++i) require(!c.u32(sp + 0x38 + 4 * i), "Picker stack arguments");
        for (Word i = 0; i < count && i < places; ++i)
            c.put32(c.r(8) + 4 * (i + (gaps ? 1 : 0)), c.u32(c.r(3) + 4 * i));
    }
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        switch (target) {
        case clear:
            require(c.r(3) == c.sp() + (c.lr() == 0x104ad160 ? 0x148 : 0x210) && !c.r(4) && c.r(5) == 200,
                    "Clear selection");
            for (Word i = 0; i < 50; ++i) c.put32(c.r(3) + 4 * i, 0);
            return c.r(3);
        case related:
            require(c.r(3) == club && !c.r(4) && c.r(5) == 1, "Related club");
            return sibling ? other : 0;
        case pick:
            choose(c);
            return 0;
        case sort:
            require(c.r(3) == c.sp() + 0x260 && c.r(4) == 30 && c.r(5) == 4 && c.r(6) == comparator, "Order reserves");
            return 0;
        case find: {
            require(c.r(3) == employment && c.r(5) == club, "Contract for selected staff member");
            const auto p = c.r(4);
            return c.u8(p + role) == 0xff ? 0 : p;
        }
        case read:
            require(c.r(3) == controller && c.r(5) == club, "Team number lookup");
            return c.u8(c.r(4) + number);
        case write:
            require(c.r(3) == controller && c.r(5) == club, "Team number update");
            c.put8(c.r(4) + number, c.r(6));
            return 0;
        case absolute:
            return std::int32_t(c.r(3)) < 0 ? 0u - c.r(3) : c.r(3);
        case remaining:
            require(c.r(3) == controller && c.r(4) == club, "Individual assignment");
            c.put8(c.r(5) + pending, 1);
            return 0;
        case managed:
            require(c.r(3) == club && !c.r(4) && c.r(5) == 1 && !c.r(6) && !c.r(7), "Human club query");
            return 0x89ab00u + human;
        default:
            throw std::runtime_error("Unexpected team call");
        }
    }
};
auto mixed(bool preserve) {
    auto s = roster(53, preserve);
    guest::Cpu c(*s);
    c.put8(slot(0) + number, 8);
    c.put8(slot(1) + number, -8);
    c.put8(slot(2) + number, 12);
    c.put8(slot(3) + number, -2);
    c.put8(slot(11) + number, 3);
    c.put8(slot(13) + number, -19);
    c.put8(slot(21) + role, 0xb6);
    c.put8(slot(22) + role, 7);
    c.put8(slot(23) + role, 0xff);
    c.put8(slot(24) + role, 8);
    for (Word i = 21; i <= 23; ++i) c.put8(slot(i) + number, 50);
    c.put32(slot(48), 100);
    c.put32(club + 0x98 + 4 * 49, 0);
    c.put32(slot(50), 101);
    return s;
}
void assignments() {
    auto empty = roster(0);
    suite.compare(*empty, owner::assign_team, {.reply = Selection{0}, .repeat_unobserved = true});
    for (bool human : {false, true})
        for (bool preserve : {false, true}) {
            auto s = mixed(preserve);
            auto out =
                suite.compare(*s, owner::assign_team,
                              {.reply = Selection{50, human, true}, .mutation = true, .repeat_unobserved = true});
            guest::Cpu c(*out);
            require(c.i8(slot(0) + number) == (human ? 8 : -8) && c.i8(slot(3) + number) == (human ? 2 : -2),
                    "Keep unique numbers");
            require(c.u8(slot(1) + pending) && c.u8(slot(7) + pending) && !c.u8(slot(1) + number),
                    "Duplicate and occupied place deferred");
            require(bool(c.u8(slot(2) + pending)) != preserve && bool(c.u8(slot(11) + pending)) != preserve,
                    "Separate starter and reserve numbers");
            for (Word i = 21; i <= 23; ++i)
                require(!c.u8(slot(i) + number) && !c.u8(slot(i) + pending), "Excluded role");
            require(c.i8(slot(52) + number) == (human ? 50 : -50), "Use last related player");
        }
    auto full = roster(50);
    suite.compare(*full, owner::assign_team, {.reply = Selection{50, false, true, 50}, .mutation = true});
    auto partial = roster(3);
    suite.compare(*partial, owner::assign_team, {.reply = Selection{3, false, true, 3, true}, .mutation = true});
    suite.compare(*partial, owner::assign_team, {.reply = Selection{3, false, true, 0}, .mutation = true});
}
void controls() {
    auto s = mixed(false);
    Selection pick_team{50, true, true};
    for (Word service : {clear, related, pick, sort, find, read, write, absolute, remaining, managed})
        suite.compare(*s, owner::assign_team, {.reply = pick_team, .stop_on = service});
    suite.compare(*s, owner::assign_team, {.reply = pick_team, .change = [](State& s, Effects& e, Word at, unsigned) {
                                               if (!e.mutated && at == slot(21) + role) {
                                                   e.mutated = true;
                                                   guest::Cpu(s).put32(stack - 0x300 + 0x210 + 4 * 21, slot(25));
                                               }
                                           }});
    guest::Cpu c(*s);
    c.put32(other + 0x98, invalid);
    suite.compare(*s, owner::assign_team, {.reply = pick_team, .fault = true});
    c.put32(club + 0x98, invalid);
    suite.compare(*s, owner::assign_team, {.reply = pick_team, .fault = true});
}
} // namespace
void check_team() {
    assignments();
    controls();
    suite.report(root, 449, {clear, related, pick, sort, find, read, write, absolute, remaining, managed});
}
} // namespace cm::checks::squads
