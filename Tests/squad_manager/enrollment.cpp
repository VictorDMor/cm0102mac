#include "fixture.hpp"
#include "compat/squad_manager/enrollment.hpp"

namespace cm::checks::squads {
namespace {
constexpr Word root = 0x104ae160, list = 0x100d06f0, clear = 0x10778300, primary = 0x10082f20, secondary = 0x10083110,
               pick = 0x10210c50;
constexpr Word manager = fixture + 0x2000, current = cells + 8, status = 0x6d;
Word entry(Word i) {
    return fixture + 0x2800 + i * 0x80;
}
auto selection(Word phase, bool preview) {
    auto s = input(root);
    guest::Cpu c(*s);
    c.set({{4, club}, {5, 0x55ff0000u + phase}, {6, 0x84dd0000u + preview}});
    c.put32(toc - 0x7be4, cells);
    c.put32(cells, 100);
    c.put32(toc - 0x7b7c, cells + 4);
    c.put32(cells + 4, manager);
    c.put32(toc - 0x7b78, current);
    for (Word i = 0; i < 50; ++i) {
        const auto p = entry(i);
        c.put32(p, i ? i : 100);
        c.put8(p + 0x38, i == 2 ? 23 : i == 6 ? 0x94 : 24);
        constexpr Word statuses[]{0, 0, 0, 0, 8, 16, 3, 0, 1, 4, 2};
        c.put8(p + status, i < std::size(statuses) ? statuses[i] : 2);
    }
    return s;
}
struct Selection {
    Word size = 12;
    bool short_list = false;
    bool alter = false;
    void choose(guest::Cpu& c) const {
        const Word sp = c.sp();
        require(c.r(3) == sp + 0x154 && c.r(4) == (size ? size - 5 : 0) && c.r(5) == sp + 0x58 && c.r(6) == 11 &&
                    c.r(7) == (short_list ? 9u : 14u) && c.r(8) == sp + 0x21c && c.r(9) == 0x5840 && c.r(10) == club,
                "Registration formation");
        constexpr Word masks[]{1, 0x804, 0x84, 0x210, 0x204, 0x204, 0x810, 0x210, 0x240, 0x240, 0x90, 0x10, 1,
                               4, 0x40,  0x40, 0x10,  4,     0x40,  1,     4,     0x40,  0x40,  0x10, 4};
        for (Word i = 0; i < 25; ++i) require(c.u16(c.r(5) + 2 * i) == masks[i], "Registration mask");
        for (Word i = 0; i < 7; ++i) require(!c.u32(sp + 0x38 + 4 * i), "Registration stack arguments");
        if (!size) return;
        for (Word i = 0; i < c.r(4); ++i)
            require(c.u32(c.r(3) + 4 * i) == entry(i ? i + 5 : 1), "Filter registration candidates");
        if (alter) {
            c.put32(c.r(3), 0);
            c.put8(entry(6) + status, 8);
        }
        c.put32(c.r(8), entry(7));
        c.put32(c.r(8) + 4, entry(8));
        c.put32(c.r(8) + 8, entry(6));
        c.put32(c.r(8) + 4 * 19, entry(10));
    }
    Word operator()(State& s, Word t, unsigned) const {
        guest::Cpu c(s);
        switch (t) {
        case list:
            require(c.r(3) == club && c.r(4) == c.sp() + 0x8c && !c.r(5), "Selection list");
            for (Word i = 0; i < 50; ++i) c.put32(c.r(4) + 4 * i, i < size ? entry(i) : 0);
            return size;
        case clear:
            require(c.r(3) == c.sp() + 0x21c && !c.r(4) && c.r(5) == 200, "Selection output");
            for (Word i = 0; i < 50; ++i) c.put32(c.r(3) + 4 * i, 0);
            return c.r(3);
        case primary:
            require(c.r(3) == manager, "Primary contract");
            return c.r(4) == entry(1) ? 0 : c.r(4);
        case secondary:
            require(c.r(3) == manager && c.u32(current) == (c.r(4) == entry(1) ? 0 : c.r(4)),
                    "Current contract published");
            return c.r(4) == entry(3) ? manager : 0;
        case pick:
            choose(c);
            return 0;
        default:
            throw std::runtime_error("Unexpected registration call");
        }
    }
};
void rounds() {
    for (Word phase : {1, 2, 3, 0xff})
        for (bool preview : {false, true}) {
            auto s = selection(phase, preview);
            const Selection roster{12, phase == 1 && !preview, phase == 3};
            auto out = suite.compare(*s, owner::select_players,
                                     {.reply = roster, .mutation = true, .repeat_unobserved = true});
            guest::Cpu c(*out);
            require(c.u8(entry(7) + status) == (preview ? 1 : 2) && c.u8(entry(8) + status) == (preview ? 1 : 2),
                    "Register selected players");
            if (phase == 1)
                require(c.r(3) == 4 && c.u8(entry(9) + status) == 4, "Initial registration");
            else if (phase == 3)
                require(c.r(3) == 23 && c.u8(entry(6) + status) == 8 && c.u8(entry(9) + status) == (preview ? 4 : 0) &&
                            c.u8(entry(11) + status) == (preview ? 4 : 0),
                        "Two omissions and lower limit");
            else
                require(c.r(3) == 6 && c.u8(entry(9) + status) == 2, "Carry forward confirmed registrations");
        }
    auto s = selection(3, true);
    for (Word size : {0, 11, 24, 50}) {
        auto out = suite.compare(*s, owner::select_players, {.reply = Selection{size}, .mutation = true});
        guest::Cpu c(*out);
        if (size == 50)
            require(c.r(3) == 39 && c.u8(entry(7) + status) == 0 && c.u8(entry(12) + status) == 2,
                    "Stop after two removals even when over capacity");
    }
}
void controls() {
    auto s = selection(3, false);
    for (Word service : {list, clear, primary, secondary, pick})
        suite.compare(*s, owner::select_players, {.reply = Selection{}, .stop_on = service});
    suite.compare(*s, owner::select_players,
                  {.reply = Selection{}, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                       if (!e.mutated && at == entry(9) + status) {
                           e.mutated = true;
                           guest::Cpu(s).put8(entry(9) + status, 0);
                       }
                   }});
    guest::Cpu c(*s);
    c.put32(toc - 0x7b78, invalid);
    suite.compare(*s, owner::select_players, {.reply = Selection{}, .fault = true});
    c.put32(toc - 0x7be4, invalid);
    suite.compare(*s, owner::select_players, {.reply = Selection{}, .fault = true});
}
} // namespace
void check_enrollment() {
    rounds();
    controls();
    suite.report(root, 257, {list, clear, primary, secondary, pick});
}
} // namespace cm::checks::squads
