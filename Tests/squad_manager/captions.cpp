#include "fixture.hpp"
#include "compat/squad_manager/squad_text.hpp"

namespace cm::checks::squads {
namespace {
constexpr Word club_root = 0x104ae6f0, squad_root = 0x104ae9a0, read = 0x102cb570, render = 0x10727890;
constexpr Word write = 0x1074b830, append = 0x1074b960, link = 0x1074bab0, copy = 0x1077dbf0;
constexpr Word competition = fixture + 0x1900, item = fixture + 0x3100, buffer = fixture + 0x3200,
               output = fixture + 0x3300;
auto caption(Word root, bool body, Word phase, Word count = 0, Word limit = 25, Word change = 0, bool detail = true,
             bool special = false) {
    auto s = input(root);
    guest::Cpu c(*s);
    c.set({{4, item}, {5, 0xa67d0000u + body}, {6, output}});
    c.put32(toc - 0x7bb8, buffer);
    c.put32(toc - 0x7be8, cells);
    c.put32(cells, club - 0x248);
    c.put32(toc - 0x7bbc, cells + 4);
    c.put32(cells + 4, competition - 2 * 0x6c);
    c.put32(toc - 0x7a30, cells + 8);
    c.put32(cells + 8, special ? 16 : 17);
    c.put32(competition, 16);
    c.put8(competition + 0x67, -7);
    c.put8(club + 0x23b, -12);
    const Word fields[]{1, root == club_root ? phase : 2u, phase, detail, limit, count, change};
    for (Word i = 0; i < 7; ++i) c.put32(item + 4 * i, fields[i]);
    return s;
}
Word reply(State& s, Word t, unsigned) {
    guest::Cpu c(s);
    switch (t) {
    case read:
        require(c.r(3) == item && c.r(4) < 7, "News field");
        return c.u32(item + 4 * c.r(4));
    case render:
        require(c.r(3) == buffer && c.r(4) >= pool && c.r(4) < pool + 0xa00, "Localized request");
        c.put32(buffer, c.r(4) - pool);
        return buffer;
    case copy:
        require(c.r(3) == buffer && c.r(4) == pool + 0x6c7, "Empty suffix");
        c.put32(buffer, 0x6c7);
        return buffer;
    case write:
    case append:
        require(c.r(3) == output && c.r(4) == buffer, "News output");
        c.put32(output + (t == write ? 0 : 4), c.u32(buffer));
        return output;
    case link: {
        const bool team = c.r(5) == 2005;
        require(c.r(3) == output && c.r(5) == (team ? 2005u : 2000u) && c.r(6) == (team ? club : competition) &&
                    c.r(4) == (team ? club + 0x221 : competition + 0x4d),
                "Club or competition link");
        c.put32(output + (team ? 8 : 12), c.r(6));
        return output;
    }
    default:
        throw std::runtime_error("Unexpected news text service");
    }
}
void captions() {
    for (bool body : {false, true})
        for (Word flag : {0, 1, 0x80, 0x100}) {
            auto s = caption(club_root, body, flag);
            auto out =
                suite.compare(*s, owner::club_text, {.reply = reply, .mutation = true, .repeat_unobserved = true});
            guest::Cpu c(*out);
            require(c.u32(output) == (body ? 0x6eu : 0x102u) &&
                        c.u32(output + 4) == (body && std::int8_t(flag) ? 0xe3u : 0u) && c.u32(output + 8) == club,
                    "Club subject and body");
        }
    auto s = caption(club_root, true, 1);
    for (unsigned i = 1; i <= 7; ++i) suite.compare(*s, owner::club_text, {.reply = reply, .stop_at = i});
    suite.compare(*s, owner::club_text, {.reply = reply, .change = [](State& s, Effects& e, Word at, unsigned) {
                                             if (!e.mutated && at == cells) {
                                                 e.mutated = true;
                                                 guest::Cpu(s).put32(item + 4, 0);
                                             }
                                         }});
    guest::Cpu c(*s);
    c.put32(cells, invalid);
    suite.compare(*s, owner::club_text, {.reply = reply, .fault = true});
    c.put32(toc - 0x7be8, invalid);
    suite.compare(*s, owner::club_text, {.reply = reply, .fault = true});
    suite.report(club_root, 66, {read, render, write, link, append});
}
void bodies() {
    auto check = [](auto s, Word main, Word suffix, bool details = true) {
        auto out = suite.compare(*s, owner::squad_text, {.reply = reply, .mutation = true, .repeat_unobserved = true});
        guest::Cpu c(*out);
        require(c.u32(output) == main && c.u32(output + 4) == suffix, "Registration template or suffix");
        require(c.u32(output + 8) == (main ? club : 0) && c.u32(output + 12) == (main && details ? competition : 0),
                "Expected links");
    };
    for (Word phase : {0, 1, 2, 3, 0xff}) {
        constexpr Word subjects[]{0, 0x94a, 0x995, 0x9da};
        check(caption(squad_root, false, phase), phase > 3 ? 0 : subjects[phase], 0, false);
    }
    check(caption(squad_root, true, 0xff), 0, 0);
    check(caption(squad_root, true, 1, 0, 25, 0, false), 0x140, 0);
    check(caption(squad_root, true, 1, 1, 25, 0xff), 0x140, 0);
    check(caption(squad_root, true, 1, 2, 25, 1), 0x140, 0x207);
    for (bool special : {false, true}) {
        check(caption(squad_root, true, 2, 24, 25, 1, true, special), special ? 0x238 : 0x425, 0x63b);
        check(caption(squad_root, true, 2, 0, 25, 2, true, special), special ? 0x37e : 0x56d, 0x697);
        check(caption(squad_root, true, 2, 18, 25, 2, true, special), special ? 0x2d2 : 0x4c0, 0x662);
    }
    check(caption(squad_root, true, 2, 10, 25, 0, false), 0x4c0, 0);
    check(caption(squad_root, true, 2, 10), 0x4c0, 0x615);
    check(caption(squad_root, true, 2, 10, 25, 0xff), 0x4c0, 0x6c7);
    check(caption(squad_root, true, 2, 0, 25, 0xff), 0x56d, 0x6c7);
    for (Word count : {0, 20, 23, 24, 25, 26, 0xff})
        for (bool note : {false, true})
            check(caption(squad_root, true, 3, count, 25, 0, note),
                  count == 24   ? 0x79f
                  : count == 25 ? 0x6c8
                                : 0x856,
                  note ? 0x90e : 0);
    auto s = caption(squad_root, true, 2, 21, 25, 0xff);
    for (unsigned i = 1; i <= 13; ++i) suite.compare(*s, owner::squad_text, {.reply = reply, .stop_at = i});
    suite.compare(*s, owner::squad_text, {.reply = reply, .change = [](State& s, Effects& e, Word at, unsigned) {
                                              if (!e.mutated && at == item + 8) {
                                                  e.mutated = true;
                                                  guest::Cpu(s).put32(item + 20, 24);
                                              }
                                          }});
    guest::Cpu c(*s);
    c.put32(toc - 0x7a30, invalid);
    suite.compare(*s, owner::squad_text, {.reply = reply, .fault = true});
    c.put32(item + 8, 1);
    c.put32(cells, invalid);
    suite.compare(*s, owner::squad_text, {.reply = reply, .fault = true});
    c.put32(cells + 4, invalid);
    suite.compare(*s, owner::squad_text, {.reply = reply, .fault = true});
    suite.report(squad_root, 364, {read, render, write, link, append, copy});
}
} // namespace
void check_captions() {
    captions();
    bodies();
}
} // namespace cm::checks::squads
