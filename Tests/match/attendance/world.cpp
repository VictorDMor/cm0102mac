#include "contract.hpp"
#include "compat/match_attendance/query.hpp"
#include "match_replay.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::attendance {
using namespace cm::checks::isolated;

struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    std::vector<std::array<Word, 5>> outcomes;

    Run(const State& seed, bool original, bool observe)
        : state(clone(seed)), trace(original || match_pc_profile_enabled()) {
        auto& s = *state;
        auto& d = match_attendance_diagnostics(s);
        d.original = original;
        if (observe) d.observer = &trace;
        s.budget = s.executed + 10000000;
        map_world_scratch(s, fixture, 0x2000);
        guest::Cpu c(s);
        c.set(2, toc);
        const Word saved = c.sp();
        const Word friendly = c.u32(c.u32(c.toc(-0x7b54)) + 4);
        require(friendly && c.u32(c.toc(-0x7558)), "Expected populated competitions and cities");
        c.put32(game + 0x14, friendly);
        c.put32(game + 0x1c, home);
        c.put32(game + 0x20, away);
        c.put32(home + 0x3c, home_ground);
        c.put32(away + 0x3c, away_ground);
        c.put32(home_ground + 0x10, locations);
        c.put32(away_ground + 0x10, locations + 56);
        c.put_f64(locations + 56, 2.75);
        c.put32(venue + 0x10, locations);
        for (auto club : {home, away}) {
            c.put32(club + 0x2c, nation);
            c.put32(club + 8, 17000);
            c.put32(club + 12, 2300);
            c.put32(club + 16, 33500);
        }
        c.put16(home + 0x1ec, 6900);
        c.put16(away + 0x1ec, 9100);
        for (unsigned i = 0; i < 12; ++i) {
            c.put32(game + 0x18, i == 0 ? 0 : venue);
            c.put8(game + 0x3c, i == 1);
            c.put8(game + 0x3a, i);
            c.put32(venue + 4, i < 4 ? 400 : 25000);
            c.put32(venue + 0x10, i == 3 ? 0 : locations);
            c.put16(game + 0x30, 150);
            c.put8(nation + 0x11c, i % 3);
            owner::Request{game, result}.run(c, 0x101d2618);
            require(s.pc == 0x101d2618 && c.sp() == saved && c.r(2) == toc && !s.dispatch_scope && !s.native_scope,
                    "Match setup return context");
            require(c.u32(result) == c.r(3), "Wrong attendance stored");
            outcomes.push_back({c.r(3), c.u32(result + 4), c.u32(result + 8), c.u32(venue + 4),
                                c.u32(c.toc(-0x7b84))});
        }
        for (Int limit : {0, 7, 70000, -70000}) {
            c.set(3, Word(limit));
            c.call_in_place(draw_entry, 0x104b2ee0);
            outcomes.push_back({c.r(3), c.u32(c.toc(-0x7b84)), c.u32(c.toc(-0x7b90)), c.r(4), c.r(5)});
        }
    }
};

void verify(const State& seed) {
    Run reference(seed, true, true), modern(seed, false, true), plain(seed, false, false);
    const auto& expected = match_attendance_diagnostics(*reference.state);
    for (auto count : expected.original_calls) require(count > 0, "Missing attendance entry");
    for (auto* run : {&modern, &plain}) {
        compare_family(expected, match_attendance_diagnostics(*run->state), "Attendance routes");
        require(reference.outcomes == run->outcomes, "Crowd, capacity or random cursor changed");
        memory(*reference.state, *run->state, "World");
    }
    require(!reference.trace.events.empty() && reference.trace.events.size() == modern.trace.events.size(),
            "Missing caller trace");
    for (std::size_t i = 0; i < reference.trace.events.size(); ++i) {
        const auto& a = reference.trace.events[i];
        const auto& b = modern.trace.events[i];
        require(a.pc == b.pc && a.entry == b.entry && a.enter == b.enter, "World call or continuation");
        abi(a.registers, b.registers, a.entry, a.enter, "World " + hex_address(a.entry));
    }
    std::cout << "Match setup, draw and distance calls:";
    for (auto count : expected.original_calls) std::cout << " " << count;
    std::cout << "\n";
}
} // namespace cm::checks::attendance

int main(int argc, char** argv) try {
    using namespace cm::checks::attendance;
    require(argc == 2, "Expected a captured world");
    auto seed = std::make_unique<State>();
    load_match_snapshot(*seed, argv[1]);
    verify(*seed);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
