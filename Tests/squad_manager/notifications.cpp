#include "fixture.hpp"
#include "compat/squad_manager/notice.hpp"

namespace cm::checks::squads {
namespace {
constexpr Word club_request = 0x104ae680, squad_request = 0x104ae800;
constexpr Word list = 0x100d06f0, create = 0x102bdf90, store_field = 0x102cb4b0, send = 0x102cc140;
constexpr Word output = fixture + 0x900, inbox = fixture + 0x1f00;
Word entry(Word i) {
    return fixture + 0x2800 + i * 0x70;
}
auto requests(Word root, Word count, Word phase, Word comp = 4) {
    auto s = input(root);
    guest::Cpu c(*s);
    c.set({{4, club}, {5, comp}, {6, 0x885f4400u + phase}});
    c.put32(club, 75);
    c.put32(toc - 0x7be4, cells);
    c.put32(cells, 49);
    c.put32(toc - 0x7bf0, cells + 4);
    c.put32(cells + 4, inbox);
    c.put32(toc - 0x7a2c, cells + 8);
    c.put32(cells + 8, 4);
    c.put32(toc - 0x7a4c, cells + 12);
    c.put32(cells + 12, 5);
    for (Word i = 0; i < 50; ++i) {
        auto p = entry(i);
        c.put32(p, i);
        c.put8(p + 0x6d, i < count ? 1 + i % 7 : 0);
    }
    c.put8(entry(46) + 0x6d, 8);
    c.put8(entry(47) + 0x6d, 19);
    c.put8(entry(49) + 0x6d, 1);
    return s;
}
Word notify(State& s, Word target, unsigned) {
    guest::Cpu c(s);
    const auto item = c.sp() + 0x38;
    switch (target) {
    case list:
        require(c.r(3) == club && c.r(4) == c.sp() + 0x11c && !c.r(5), "Read team for notification");
        for (Word i = 0; i < 50; ++i) c.put32(c.r(4) + 4 * i, i == 48 ? 0 : entry(i));
        return 49;
    case create:
        require(c.r(3) == item && (c.r(4) == 24 || c.r(4) == 25) && !c.r(5), "Create club request");
        c.put32(item, c.r(4));
        return item;
    case store_field:
        require(c.r(3) == item && c.r(4) < 7, "Store notification field");
        c.put32(item + 4 + c.r(4) * 4, c.r(5));
        return c.r(5);
    case send:
        require(c.r(3) == inbox && c.r(4) == item && c.r(5) == club, "Deliver club request");
        for (Word i = 0; i < (c.u32(item) == 24 ? 3u : 8u); ++i) c.put32(output + 4 * i, c.u32(item + 4 * i));
        return 0xc9b12055;
    default:
        throw std::runtime_error("Unexpected notification call");
    }
}
void clubs() {
    auto s = requests(club_request, 0, 0);
    auto out = suite.compare(*s, owner::club_message, {.reply = notify, .mutation = true, .repeat_unobserved = true});
    guest::Cpu result(*out);
    require(result.u32(output) == 24 && result.u32(output + 4) == 75 && result.u32(output + 8) == 0,
            "Numbering payload");
    for (unsigned i = 1; i <= 4; ++i) suite.compare(*s, owner::club_message, {.reply = notify, .stop_at = i});
    suite.compare(*s, owner::club_message, {.reply = notify, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                                if (!e.mutated && at == stack - 0x130 + 0x38) {
                                                    e.mutated = true;
                                                    guest::Cpu(s).put32(club, 98);
                                                }
                                            }});
    guest::Cpu c(*s);
    c.put32(toc - 0x7bf0, invalid);
    suite.compare(*s, owner::club_message, {.reply = notify, .fault = true});
    c.set(4, invalid);
    suite.compare(*s, owner::club_message, {.reply = notify, .fault = true});
    suite.report(club_request, 27, {create, store_field, send});
}
void squads() {
    for (Word count : {0, 20, 23, 24, 25, 26})
        for (Word phase : {1, 2, 3, 0x80}) {
            const auto comp = phase == 1 ? 7u : 4u;
            auto s = requests(squad_request, count, phase, comp);
            auto out =
                suite.compare(*s, owner::squad_message, {.reply = notify, .mutation = true, .repeat_unobserved = true});
            guest::Cpu result(*out);
            if (count == 25 && phase != 3)
                require(!result.u32(output), "Suppress complete roster notice");
            else {
                const Word expected[]{25,
                                      75,
                                      comp == 4 ? 5u : comp,
                                      Word(std::int8_t(phase)),
                                      0,
                                      phase == 3 && count < 23 ? count + 2 : 25,
                                      count,
                                      0};
                for (Word i = 0; i < 8; ++i) require(result.u32(output + 4 * i) == expected[i], "Registration payload");
            }
        }
    auto s = requests(squad_request, 21, 3);
    for (unsigned i = 1; i <= 10; ++i) suite.compare(*s, owner::squad_message, {.reply = notify, .stop_at = i});
    suite.compare(*s, owner::squad_message, {.reply = notify, .change = [](State& s, Effects& e, Word at, unsigned) {
                                                 if (!e.mutated && at == entry(2) + 0x6d) {
                                                     e.mutated = true;
                                                     guest::Cpu(s).put8(entry(3) + 0x6d, 8);
                                                 }
                                             }});
    guest::Cpu c(*s);
    c.put32(toc - 0x7a4c, invalid);
    suite.compare(*s, owner::squad_message, {.reply = notify, .fault = true});
    c.put32(toc - 0x7be4, invalid);
    suite.compare(*s, owner::squad_message, {.reply = notify, .fault = true});
    suite.report(squad_request, 103, {list, create, store_field, send});
}
} // namespace
void check_notifications() {
    clubs();
    squads();
}
} // namespace cm::checks::squads
