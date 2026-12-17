#include "fixture.hpp"
#include "compat/record_utils/summary.hpp"
namespace cm::checks::record_utils {
namespace {
constexpr Word summary = 0x1030d4a0, identity = 0x1030d6e0;

struct Match {
    bool away, extended;
    auto setup(Word out = record) const {
        auto s = input(summary, source, club, out);
        guest::Cpu c(*s);
        c.put32(source, 73);
        c.put32(source + 8, 83);
        c.put32(source + 12, 510);
        c.put32(source + 16, 710);
        c.put32(source + 0x1c, away ? club + 40 : club);
        c.put32(club, away ? 710 : 510);
        c.put16(source + 0x28, 0xfffe);
        c.put16(source + 0x2a, 0x8001);
        c.put16(source + 0x30, 0x9876);
        c.put16(source + 0x32, 19);
        c.put8(source + 0x43, 3);
        c.put8(source + 0x44, 2);
        c.put8(source + 0x47, away ? 0x81 : extended ? 7 : 0x80);
        c.put8(source + 0x48, away ? (extended ? 0 : 0xff) : 5);
        c.put32(record + 4, 0x92134567);
        return s;
    }
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        if (target == 0x107156b0) {
            require(n == 1 && c.r(3) == c.sp() + 0x38 && c.r(4) == 0xffff8001 && c.r(5) == 0xfffe,
                    "Match date arguments");
            c.put16(c.r(3), 365);
            c.put16(c.r(3) + 2, 2000);
            c.put8(c.r(3) + 4, 2);
            return c.r(3);
        }
        require(n == 2 && target == 0x10462b80 && c.r(3) == club && c.r(4) == source, "Match venue arguments");
        return 0x12340003;
    }
    void check() const {
        auto s = setup();
        const auto outcome = check_calls(suite, *s, owner::summarize_match, *this);
        guest::Cpu c(*outcome);
        require(c.r(3) == 1 && c.u32(record) == 0x016d07d0 && c.u32(record + 4) == 0x02134567 &&
                    c.u32(record + 8) == 73 && c.u32(record + 12) == 0x00139876 && c.u8(record + 16) == 3 &&
                    c.u32(record + 0x14) == (away ? 710u : 510u) && c.u32(record + 0x18) == (away ? 510u : 710u) &&
                    c.u32(record + 0x20) == 83,
                "Match record");
        const auto pair = away ? (extended ? 0x0081 : 0x0203) : (extended ? 0x0705 : 0x0302);
        require(c.u16(record + 0x1c) == pair, "Club-relative score");
    }
};
void match_cases() {
    fails(*input(summary, 0, club, record), owner::summarize_match, {0x29, 0x98, 0x50});
    fails(*input(summary, source, 0, record), owner::summarize_match, {0x31, 0x78, 0x48});
    fails(*input(summary, source, club, 0), owner::summarize_match, {0x39, 0x58, 0x40});
    for (bool away : {false, true})
        for (bool extra : {false, true}) Match{away, extra}.check();
    Match match{false, true};
    suite.compare(*match.setup(), owner::summarize_match,
                  {.reply = match, .change = change_byte(source + 0x47, source + 0x48, 9)});
    suite.compare(*match.setup(invalid), owner::summarize_match, {.reply = match, .fault = true});
    // A record can overwrite fields that a later operation still reads.
    check_calls(suite, *match.setup(source), owner::summarize_match, match);
    check_calls(suite, *match.setup(source + 0x48 - 0x1c), owner::summarize_match, match);
}
void person_cases() {
    fails(*input(identity, 0, record), owner::identify_person, {0x80, 0x68, 0x40});
    fails(*input(identity, source, 0), owner::identify_person, {0x88, 0x48, 0x38});
    for (unsigned mask = 0; mask != 8; ++mask) {
        auto s = input(identity, source, record);
        guest::Cpu c(*s);
        for (unsigned i = 0; i < 3; ++i) {
            auto name = source + 0x100 + i * 0x40;
            c.put32(source + 0x28 + 4 * i, mask & (1u << i) ? name : 0);
            c.put32(name + 0x20, 0x82000000 + i);
        }
        c.put32(source, 81);
        c.put32(source + 0x34, 0x8001fff0);
        c.put8(source + 0x38, 2);
        c.put32(record + 0x14, 0x44332211);
        auto out = check_calls(suite, *s, owner::identify_person);
        guest::Cpu r(*out);
        require(r.r(3) == 1 && r.u32(record + 12) == 81 && r.u32(record + 16) == 0x8001fff0 &&
                    r.u32(record + 20) == 0x02332211,
                "Person and birth date");
        for (unsigned i = 0; i < 3; ++i)
            require(r.u32(record + 4 * i) == (mask & (1u << i) ? 0x82000000 + i : ~0u), "Name ID");
        if (mask == 7) {
            suite.compare(*s, owner::identify_person, {.change = change_byte(source + 0x28, source + 0x160, 0x42)});
            c.set(4, source);
            check_calls(suite, *s, owner::identify_person);
            c.put32(source + 0x30, invalid);
            suite.compare(*s, owner::identify_person, {.fault = true});
        }
    }
}
} // namespace
void check_summary() {
    match_cases();
    person_cases();
}
} // namespace cm::checks::record_utils
