#pragma once
#include "call.hpp"
#include "layout.hpp"
#include "comp_util_adapter.hpp"
#include "date_adapter.hpp"
#include "engine/records/result.hpp"

namespace cm::aot::record_utils {
namespace summary {
struct Fixture {
    Word at;
    static constexpr unsigned competition = 0, stadium = 8, clubs = 0xc, home = 0x1c, season = 0x28, day = 0x2a,
                              round = 0x30, number = 0x32, goals = 0x43, extra_time = 0x47;
};

inline void result(guest::Cpu& c, Fixture fixture, Word club, MatchRecord out) {
    using namespace engine::records;
    c.set(0, c.u32(fixture.at + Fixture::home));
    c.compare_logical(0, club, c.r(0));
    const MatchPerspective side{club == c.r(0) ? Side::home : Side::away};
    c.set(0, c.u32(fixture.at + Fixture::clubs + 4 * side.opponent()));
    c.put32(out.at + out.opponent, c.r(0));

    // Only the club's own extra-time value selects the pair. Output
    // can overlap the fixture, so read the opponent after the first store.
    c.set(3, c.u8(fixture.at + Fixture::extra_time + side.team()));
    const auto extra = std::int8_t(c.r(3));
    c.set(0, Word(extra));
    c.compare(0, extra, -1);
    const bool extended = side.use_alternate(extra);
    const auto pair = fixture.at + (extended ? Fixture::extra_time : Fixture::goals);
    if (!extended) c.set(0, c.u8(pair + side.team()));
    c.put8(out.at + out.scored, c.r(extended ? 3 : 0));
    c.set(0, c.u8(pair + side.opponent()));
    c.put8(out.at + out.conceded, c.r(0));
}
} // namespace summary

inline void summarize_match(State& s, SemanticDependencyDispatch* services) {
    using summary::Fixture;
    Call call(s, 0x1030d4a0, services);
    auto& c = call.cpu;
    const Fixture fixture{c.r(3)};
    const Word club = c.r(4);
    const MatchRecord out{c.r(5)};
    call.save<26>();
    c.set(30, fixture.at);
    call.record(fixture.at);
    c.set(27, c.toc(running));
    c.set(28, c.toc(message));
    c.set(26, club);
    c.set(29, c.toc(texts));
    c.set(31, out.at);
    call.push(0xd0);
    const auto fail = [&](compat::AlertSite site) {
        call.alert(c.r(29), c.r(28), site);
        call.stop(c.r(27));
        call.finish<26>(0xd0, 0);
    };
    if (!fixture.at) return fail({0x29, 0x98, 0x50, 0x1030d4e4});
    if (!call.present(club)) return fail({0x31, 0x78, 0x48, 0x1030d544});
    if (!call.present(out.at)) return fail({0x39, 0x58, 0x40, 0x1030d5a4});

    const Word date = c.sp() + 0x38;
    c.set(0, c.u16(fixture.at + Fixture::day));
    c.set(3, date);
    c.set(5, c.u16(fixture.at + Fixture::season));
    c.set(4, Word(std::int16_t(c.r(0))));
    call.owned<try_modern_date>(0x107156b0, 0x1030d5f8);
    DateField{out.at + out.date}.copy(c, date, [&] { c.set({{3, club}, {4, fixture.at}}); });

    c.set(0, c.u32(fixture.at + Fixture::competition));
    c.put32(out.at + out.competition, c.r(0));
    c.set(0, Word(c.i16(fixture.at + Fixture::number)));
    c.put16(out.at + out.number, c.r(0));
    c.set(0, Word(c.i16(fixture.at + Fixture::round)));
    c.put16(out.at + out.round, c.r(0));
    call.owned<try_modern_comp_util>(0x10462b80, 0x1030d634);
    c.put8(out.at + out.venue, c.r(3));
    c.set(0, c.u32(club));
    c.put32(out.at + out.club, c.r(0));
    c.set(0, c.u32(fixture.at + Fixture::stadium));
    c.put32(out.at + out.stadium, c.r(0));
    summary::result(c, fixture, club, out);
    call.finish<26>(0xd0, 1);
}

inline void identify_person(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x1030d6e0, services);
    auto& c = call.cpu;
    const Word person = c.r(3);
    const PersonRecord out{c.r(4)};
    call.guarded_frame(person);
    if (!person) return call.reject({0x80, 0x68, 0x40, 0x1030d724});
    if (!call.present(out.at)) return call.reject({0x88, 0x48, 0x38, 0x1030d784});
    for (auto offset : {out.first, out.last, out.common}) {
        c.set(5, c.u32(person + 0x28 + offset));
        c.set(0, call.present(c.r(5)) ? c.u32(c.r(5) + 0x20) : ~Word{});
        c.put32(out.at + offset, c.r(0));
    }
    c.set(0, c.u32(person));
    c.put32(out.at + out.id, c.r(0));
    c.set(0, c.u16(person + 0x36));
    c.put16(out.at + out.born + 2, c.r(0));
    c.set(0, Word(c.i16(person + 0x34)));
    c.put16(out.at + out.born, c.r(0));
    c.set(0, c.u8(person + 0x38));
    c.set(3, 1);
    c.put8(out.at + out.born + 4, c.r(0));
    call.restore<29>(0xa0);
}
} // namespace cm::aot::record_utils
