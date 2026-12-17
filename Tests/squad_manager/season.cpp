#include "fixture.hpp"
#include "compat/squad_manager/registration.hpp"
namespace cm::checks::squads {
namespace {
constexpr Word calendar = 0x104ace40, prepare = 0x104acee0, registration = 0x104adfa0;
constexpr Word active = 0x104646d0, fetch = 0x10781320, related = 0x100ce320, list = 0x100d06f0, enabled = 0x102cdbf0;
constexpr Word get = 0x104add10, put = 0x104ade40, club_note = 0x104ae680, assign = 0x104ad120, release = 0x10775170,
               team_note = 0x104ae800, pick = 0x104ae160;
constexpr Word date = fixture + 0x700, table = fixture + 0x790, vtable = fixture + 0x800, method = fixture + 0x4d00,
               clubs = fixture + 0x2400, staff = fixture + 0x2800;
constexpr Word mail = fixture + 0x2020, second_manager = fixture + 0x21d0;
constexpr Word counter = cells + 0x60, selected = cells + 0x64, notified = cells + 0x68, released = cells + 0x6c;
constexpr Word phase = 0xffaa0000;
Word comp(Word i) {
    return league + 0x90 * i;
}
Word side(Word i) {
    return club + 0xb0 * i;
}
Word profile(Word i) {
    return staff + 0x70 * i;
}
auto season(Word root) {
    auto s = input(root);
    guest::Cpu c(*s);
    c.put16(controller, 2051);
    c.put32(toc - 0x7b60, cells);
    c.put32(cells, 4);
    c.put32(toc - 0x7b5c, cells + 4);
    c.put32(cells + 4, table);
    c.put32(toc - 0x7b80, date);
    c.put16(date + 2, 2001);
    c.put32(toc - 0x7be4, cells + 8);
    c.put32(cells + 8, 5);
    c.put32(toc - 0x7bf0, cells + 12);
    c.put32(cells + 12, mail);
    c.put32(toc - 0x7be0, cells + 16);
    c.put32(cells + 16, staff);
    c.put32(toc - 0x7a98, cells + 20);
    c.put32(cells + 20, second_manager);
    c.put32(toc - 0x7a30, cells + 24);
    c.put32(cells + 24, 3);
    c.put32(toc - 0x7a4c, cells + 28);
    c.put32(cells + 28, 1);
    c.put32(toc - 0x7a2c, cells + 32);
    c.put32(cells + 32, 0);
    c.put32(vtable + 0x60, method);
    for (Word i = 0; i < 4; ++i) {
        c.put32(table + i * 4, i ? comp(i) : 0);
        c.put32(comp(i), vtable);
        c.put32(comp(i) + 4, comp(i) + 0x30);
        c.put32(comp(i) + 0x30, i);
        c.put8(comp(i) + 0x4c, i == 2 ? 1 : 3);
        c.put32(clubs + i * 4, side(i));
        c.put32(side(i) + 0x14, i == 2 ? 2 : 3);
    }
    for (Word i = 0; i < 6; ++i) {
        const auto p = profile(i);
        c.put32(p, i);
        c.put32(p + 0x14, i == 4 ? 0 : p + 0x20);
        c.put8(p + 0x6d, i ? i + 126 : 0);
        c.put8(p + 0x40, i ? 7 : -3);
        constexpr int initial[]{-7, 25, 50, 51, 15, 15};
        c.put8(p + 0x20 + 0xe, initial[i]);
    }
    return s;
}
Word calendar_call(State& s, Word target, unsigned) {
    guest::Cpu c(s);
    if (target == active) return phase + (c.r(3) != 1);
    require(target == prepare && c.r(3) == controller && c.r(4) == comp(3) && c.r(5) == 1 && !c.r(6),
            "Competition setup");
    c.put32(counter, c.u32(counter) + 1);
    return 0;
}
void competitions() {
    auto s = season(calendar);
    auto out = suite.compare(*s, owner::prepare_competitions,
                             {.reply = calendar_call, .mutation = true, .repeat_unobserved = true});
    guest::Cpu after(*out);
    require(!after.u16(controller) && after.u32(counter) == 1, "Clear year and prepare active numbered competitions");
    for (Word target : {active, prepare})
        suite.compare(*s, owner::prepare_competitions, {.reply = calendar_call, .stop_on = target});
    suite.compare(*s, owner::prepare_competitions,
                  {.reply = calendar_call, .change = [](State& s, Effects& e, Word at, unsigned) {
                       if (!e.mutated && at == table + 4) {
                           e.mutated = true;
                           guest::Cpu(s).put32(cells, 2);
                       }
                   }});
    guest::Cpu c(*s);
    c.put32(cells, Word(-1));
    suite.compare(*s, owner::prepare_competitions, {.reply = calendar_call, .mutation = true});
    c.put32(cells, 4);
    c.put32(comp(2) + 4, invalid);
    suite.compare(*s, owner::prepare_competitions, {.reply = calendar_call, .fault = true});
    suite.report(calendar, 38, {active, prepare});
}

struct Clubs {
    Word count = 4;
    bool omit_list = false, revisit = false;
    Word argument = 0;
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        const auto sp = c.sp();
        switch (target) {
        case fetch: {
            const bool registering = c.lr() == 0x104ae098;
            require(c.r(12) == method && c.r(4) == sp + (registering ? 0x38 : 0x3c) &&
                        c.r(5) == (registering ? argument : 0),
                    "Member list ABI");
            c.put32(sp + 0x14, c.r(2));
            c.set(2, invalid);
            if (registering) require(!c.u32(c.r(4)), "Previous team list still live");
            c.put32(c.r(4), omit_list || c.r(3) == comp(1) ? 0 : clubs);
            return phase + (c.r(3) == comp(1) ? 0 : count);
        }
        case related:
            require(c.r(4) == sp + 0x38 && c.r(5) == 1, "Related club flag");
            c.put8(c.r(4), c.r(3) == side(2));
            return c.r(3) == side(0) ? 0 : side(0);
        case list:
            require(c.r(4) == sp + 0x40 && !c.r(5), "Collect club staff");
            for (Word i = 0; i < 50; ++i) c.put32(c.r(4) + 4 * i, i < 6 ? profile(i) : 0);
            return 6;
        case enabled:
            require(c.r(3) == mail, "Club message service");
            return phase + (c.r(4) == side(0));
        case get: {
            const auto p = c.r(4);
            require(c.r(3) == controller && c.r(5) == side(0), "Confirm club number");
            const Word n = c.u8(p + 0x40);
            if (n == 0xfd) c.put8(p + 0x40, -9);
            return phase + n;
        }
        case put:
            require(c.r(3) == controller, "Club number setter");
            c.put8(c.r(4) + (c.r(5) == side(0) ? 0x42 : 0x41), c.r(6));
            return 0;
        case club_note:
            require(c.r(3) == controller && c.r(4) == side(0), "Club number request");
            c.put32(notified, 1);
            return 0;
        case assign:
            require(c.r(3) == controller && c.r(5) == 1, "Automatic numbering");
            c.put32(selected, c.u32(selected) + 1);
            return 0;
        case team_note:
            require(c.r(3) == controller && c.r(4) == side(0) && c.r(5) == 3 && c.r(6) == argument, "Squad request");
            c.put32(notified, c.u32(notified) + 1);
            return 0;
        case pick:
            require(c.r(3) == second_manager && c.r(4) == side(1) && c.r(5) == argument && !c.r(6),
                    "Automatic registration");
            c.put32(selected, c.u32(selected) + 1);
            return 0;
        case release:
            require(c.r(3) == clubs && c.r(2) == toc, "Team list release");
            if (revisit && !c.u32(released)) c.set(25, Word(-2));
            c.put32(released, c.u32(released) + 1);
            return 0;
        default:
            throw std::runtime_error("Unexpected season dependency");
        }
    }
};
void leagues() {
    auto s = season(prepare);
    guest::Cpu c(*s);
    c.set({{4, comp(3)}, {5, phase + 1}, {6, phase}});
    auto out =
        suite.compare(*s, owner::prepare_league, {.reply = Clubs{}, .mutation = true, .repeat_unobserved = true});
    guest::Cpu after(*out);
    require(after.u8(profile(0) + 0x42) == 9 && !after.u8(profile(1) + 0x42) && after.u32(notified) == 1,
            "Second lookup supplies confirmed number");
    require(after.u32(released) == 1 && after.u32(selected) == 1 && !after.u8(profile(0) + 0x41) &&
                after.u8(profile(1) + 0x41) == 25 && after.u8(profile(2) + 0x41) == 50 &&
                after.u8(profile(3) + 0x41) == 50 && !after.u8(profile(4) + 0x41) && !after.u8(profile(5) + 0x41),
            "Seed eligible player numbers only");
    for (Word t : {fetch, related, list, enabled, get, put, club_note, assign, release})
        suite.compare(*s, owner::prepare_league, {.reply = Clubs{}, .stop_on = t});
    suite.compare(*s, owner::prepare_league, {.reply = Clubs{0, true}, .mutation = true});
    suite.compare(*s, owner::prepare_league, {.reply = Clubs{0xffff}, .mutation = true});
    suite.compare(*s, owner::prepare_league, {.reply = Clubs{}, .change = [](State& s, Effects& e, Word at, unsigned) {
                                                  if (!e.mutated && at == profile(1) + 0x2e) {
                                                      e.mutated = true;
                                                      guest::Cpu(s).put32(cells + 8, 1);
                                                  }
                                              }});
    c.set(6, phase + 1);
    c.set(5, phase);
    for (Word year : {1998, 2001}) {
        c.put16(date + 2, year);
        auto automatic =
            suite.compare(*s, owner::prepare_league, {.reply = Clubs{}, .mutation = true, .repeat_unobserved = true});
        guest::Cpu result(*automatic);
        require(result.u32(selected) == 2 && !result.u32(notified) &&
                    result.u8(profile(1) + 0x42) == (year == 1998 ? 25 : 0),
                "First season override");
    }
    suite.compare(*s, owner::prepare_league, {.reply = Clubs{2, true}, .fault = true});
    c.put32(comp(3), invalid);
    suite.compare(*s, owner::prepare_league, {.reply = Clubs{}, .fault = true});
    suite.report(prepare, 142, {fetch, related, list, enabled, get, put, club_note, assign, release});
}
void registrations() {
    auto s = season(registration);
    guest::Cpu c(*s);
    c.put32(clubs + 12, 0);
    for (Word mode : {phase, phase + 2, phase + 1}) {
        c.set(4, mode);
        auto out = suite.compare(*s, owner::prepare_squads,
                                 {.reply = Clubs{.argument = mode}, .mutation = true, .repeat_unobserved = true});
        guest::Cpu result(*out);
        require(result.u16(controller) == (mode == phase + 1 ? 2001 : 2051) &&
                    result.u8(profile(4) + 0x6d) == (mode == phase + 1 ? 0 : 130) &&
                    result.u8(profile(5) + 0x6d) == 131,
                "Registration year and staff flags");
        require(result.u32(notified) == 1 && result.u32(selected) == 1 && result.u32(released) == 1,
                "Filter participating clubs");
    }
    const Clubs setup{.argument = phase + 1};
    for (Word t : {fetch, enabled, team_note, pick, release})
        suite.compare(*s, owner::prepare_squads, {.reply = setup, .stop_on = t});
    suite.compare(*s, owner::prepare_squads,
                  {.reply = Clubs{.revisit = true, .argument = phase + 1}, .mutation = true});
    suite.compare(*s, owner::prepare_squads,
                  {.reply = Clubs{.count = 0x8000, .argument = phase + 1}, .mutation = true});
    suite.compare(*s, owner::prepare_squads, {.reply = setup, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                                  if (!e.mutated && at == profile(2) + 0x6d) {
                                                      e.mutated = true;
                                                      guest::Cpu(s).put32(cells + 8, 3);
                                                  }
                                              }});
    c.put32(clubs + 8, invalid);
    suite.compare(*s, owner::prepare_squads, {.reply = setup, .fault = true});
    c.put32(cells + 16, invalid);
    suite.compare(*s, owner::prepare_squads, {.reply = setup, .fault = true});
    suite.report(registration, 108, {fetch, enabled, team_note, pick, release});
}
} // namespace
void check_season() {
    competitions();
    leagues();
    registrations();
}
} // namespace cm::checks::squads
