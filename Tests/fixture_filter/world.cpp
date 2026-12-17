#include "fixture.hpp"
#include "fixture_filter_adapter.hpp"
#include "comp_util_adapter.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"
#include "match_replay.hpp"
#include "routine_check.hpp"

namespace cm::checks::fixtures {
namespace {
constexpr Word scratch = world_scratch;
constexpr Word match = scratch, competition = scratch + 0x100, stats = scratch + 0x200, club_a = scratch + 0x900,
               club_b = scratch + 0xa00, standing = scratch + 0xb00, news = scratch + 0xc00;

struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool watched;
    Word ordinary_record = 0;
    Run(const State& seed, bool original, bool observe)
        : state(clone(seed)), trace(original || match_pc_profile_enabled()), watched(observe) {
        auto& d = fixture_filter_diagnostics(*state);
        d.original = original;
        if (watched) d.observer = &trace;
        state->budget = state->executed + 10000000;
    }

    Word invoke(Word entry, Word back = return_sentinel) {
        auto& s = *state;
        guest::Cpu c(s);
        auto top = c.sp();
        s.pc = entry;
        c.set_lr(return_sentinel);
        if (watched)
            run_until(s, back);
        else
            run_owner_until(s, back);
        require(s.pc == back && c.sp() == top && c.r(2) == toc && !s.dispatch_scope && !s.native_scope,
                "Competition caller context at " + hex_address(entry));
        return c.r(3);
    }

    void club_status() {
        guest::Cpu c(*state);
        c.put8(competition + 0x44, 0xff);
        c.put32(competition + 8, stats);
        c.put32(competition + 0x30, 0xffffffff);
        c.put32(stats + 0x5cc, standing);
        c.put8(standing + 0x77, 1);
        for (Word result : {1u, 2u}) {
            c.put8(standing + 0x78, result);
            c.set({{3, competition}, {4, club_a}, {7, 0x77}, {8, 0x88}, {9, 0x99}, {10, 0xaa}});
            require(invoke(0x10452ed0) == (result != 1), "Resolved competition row");
        }
        c.put8(competition + 0x44, 2);
    }

    void league_news(bool is_friendly) {
        guest::Cpu c(*state);
        const auto sp = c.sp();
        c.set(1, sp - 0x100);
        c.put8(c.sp() + 0x3b, 0x55);
        c.put8(c.sp() + 0x3f, 1);
        c.put32(c.sp() + 0x40, news);
        c.put64(news, 0);
        c.set({{3, competition}, {4, 2}, {5, 5}, {8, 0}, {9, 0x77}});
        invoke(0x10450030);
        require(c.u32(news), "League fate text");
        // Both wordings link the club. Only an ordinary fixture also
        // links the competition named in the message.
        const auto links = c.u32(news + 4);
        require(links && c.u16(links) == (is_friendly ? 1 : 2), "League fate links");
        c.set(1, sp);
    }

    void exercise() {
        guest::Cpu c(*state);
        c.set(2, toc);
        const auto table = c.u32(c.toc(-0x7bbc)), size = c.u32(c.toc(-0x7b64));
        const auto rules = c.u32(c.toc(-0x7b54)), manager = c.u32(c.toc(-0x7b34));
        require(table && rules && manager && size > 127 && size < 10000, "Expected a loaded competition table");
        map_world_scratch(*state, scratch, 0x1000);
        c.put32(stats + 0x5b0, competition);
        c.put8(competition + 0x44, 2);
        bool own_news = false, friendly_news = false;
        unsigned friendlies = 0, marked = 0, selected = 0;
        for (Word i = 0; i != size; ++i) {
            const auto at = table + i * 0x6c;
            c.put32(competition + 4, at);
            c.put32(match + 0x14, at);
            c.set({{3, rules}, {4, at}});
            const auto is_friendly = invoke(friendly);
            c.set({{3, manager}, {4, at}});
            const auto excluded = invoke(statistics);
            // Use the real same-page caller from its record load to its
            // continuation. No daily scan is needed to enter this branch.
            c.set({{24, manager}, {26, match}});
            const auto candidate = invoke(0x104ab980, 0x104ab98c);
            require(candidate <= excluded && excluded <= 1 && is_friendly <= 1, "Unexpected filter result");
            friendlies += is_friendly;
            marked += excluded;
            selected += candidate;

            c.set({{3, competition}, {4, club_a}});
            require(invoke(0x10452ed0) == (!excluded && !is_friendly), "Club still in competition");
            c.set({{3, stats}, {4, 1}});
            require(invoke(0x1045a7f0) == !is_friendly, "Friendly statistics");
            for (Word kind : {4u, 5u}) {
                c.put8(competition + 0x42, kind);
                c.set({{3, stats}, {4, 8}});
                require(invoke(0x1045a7f0) == (!is_friendly && kind != 4), "Competition kind");
            }
            c.set(3, c.u32(at));
            const auto current = invoke(0x104646d0);
            c.set({{3, stats}, {4, 2}});
            require(invoke(0x1045a7f0) == (!is_friendly && current), "Current competition statistics");
            if (!excluded && !is_friendly && !own_news) {
                ordinary_record = at;
                club_status();
                league_news(false);
                own_news = true;
            }
            if (is_friendly && !friendly_news) {
                league_news(true);
                friendly_news = true;
            }
            if (excluded) {
                c.put32(club_a + 0x30, at);
                c.put32(club_b + 0x30, at);
                c.set({{3, club_a}, {4, club_b}});
                require(!invoke(0x10464160), "Excluded league race");
            }
            if (c.u32(at + 8)) {
                c.set({{3, at}, {4, 0}});
                invoke(0x10451800);
            }
        }
        require(own_news && friendly_news, "Unexercised news branch");
        require(friendlies == 128 && marked == 6 && selected == 3, "Unexpected captured competition roles");
        if (watched && !fixture_filter_diagnostics(*state).original)
            std::cout << size << " competitions, " << friendlies << " friendlies, " << marked << " excluded, "
                      << selected << " daily candidates, " << trace.events.size() / 2 << " observed calls\n";
    }
};

// Promotion queries see both the final converted figure and the
// registers left by earlier virtual calls. Deliberately overwrite them.
struct Promotion {
    bool second, playoffs;
    Word calls = 0;
    static inline Promotion* active;

    static bool reply(State& s) {
        if (s.pc != 0x104a14f0) return false;
        auto& p = *active;
        guest::Cpu c(s);
        const auto i = p.calls++;
        const std::array<Word, 3> sites{0x1046445c, 0x104644fc, 0x104645c4};
        require(i < 3 && c.lr() == sites[i] && c.r(3) == competition, "Promotion query");
        const Word r4 = i == 0 ? 0xec : (i == 2 && p.second ? 0xfffffffe : 0xabc0 + i);
        const Word r5 = i == 0 ? 0x43300000 : 0xdef0 + i;
        require(c.r(4) == r4 && c.r(5) == r5, "Promotion arguments " + hex_address(c.lr()));
        c.set({{3, Word(i == 0 || (i == 1 && p.second) || (i == 2 && p.playoffs))}, {4, 0xabc1 + i}, {5, 0xdef1 + i}});
        c.finish();
        return true;
    }

    void exercise(Run& run, bool original) {
        constexpr Word race = 0x10464160, vtable = scratch + 0xd00, descriptor = scratch + 0xe00;
        auto& s = *run.state;
        guest::Cpu c(s);
        const auto at = run.ordinary_record;
        c.put32(c.u32(c.toc(-0x7b5c)) + 4 * c.u32(at), competition);
        c.put32(club_a + 0x30, at);
        c.put32(club_b + 0x30, at);
        c.put32(competition, vtable);
        c.put32(competition + 4, at);
        c.put32(competition + 8, stats);
        c.put32(competition + 0x30, 0xffffffff);
        c.put16(competition + 0x3e, 20);
        c.put8(competition + 0x43, 2);
        c.put8(competition + 0xc0, 0x7e);
        c.put8(competition + 0xc1, 2);
        c.put32(vtable + 0xa0, descriptor);
        c.put32(descriptor, 0x104a14f0);
        c.put32(descriptor + 4, toc);
        c.put32(stats + 0x5cc, standing);
        c.put8(standing + 4, second ? 24 : 25);
        c.put32(standing + 0x75, 0xecececec);
        c.set({{3, club_a}, {4, club_b}});
        // Both threshold calculations read the league size before
        // reading automatic places. Change the latter between reads.
        Effects effects;
        effects.state = &s;
        Word sizes = 0, places = 0;
        effects.on_read = [&](State&, Effects&, Word address, unsigned) {
            if (calls < 2) return;
            const Word bit = 1u << calls;
            if (address == competition + 0x3e) {
                require(!(sizes & bit), "Repeated league size");
                sizes |= bit;
                c.put8(competition + 0xc0, 0x100 - calls);
            }
            if (address == competition + 0xc0) {
                require((sizes & bit) && !(places & bit), "Automatic promotion read order");
                places |= bit;
            }
        };
        Scope<MemoryObserver> memory(s.memory.date_observer, &effects);
        Scope<Promotion> test(active, this);
        Scope<bool(State&)> observer(dispatch_probe, reply);
        const auto sp = c.sp();
        if (original) {
            s.pc = race;
            c.set_lr(return_sentinel);
            comp_util_run_original(s, race);
        } else
            run.invoke(race);
        require(sizes == ((Word(second) << 2) | (Word(playoffs) << 3)) && sizes == places, "Unexercised threshold");
        require(calls == 3 && c.r(3) == 0 && s.pc == return_sentinel && c.sp() == sp && c.r(2) == toc,
                "Promotion return");
    }
};

void compare(const State& seed) {
    Run reference(seed, true, true), modern(seed, false, true), plain(seed, false, false);
    reference.exercise();
    modern.exercise();
    plain.exercise();
    auto& expected = fixture_filter_diagnostics(*reference.state);
    const Image result(*reference.state);
    for (auto* other : {&modern, &plain}) {
        compare_family(expected, fixture_filter_diagnostics(*other->state), "Fixture ownership");
        result.compare(*other->state, "Fixture callers");
        require(other->state->rng_calls == seed.rng_calls &&
                    other->state->rng_original_calls == seed.rng_original_calls,
                "Classification consumed RNG");
    }
    require(!reference.trace.events.empty() && reference.trace.events == modern.trace.events,
            "Filter call or return registers");
    modern.trace.events.back().registers[guest::reg::gpr(7)] ^= 1;
    require(reference.trace.events != modern.trace.events, "Accepted a changed caller register");
    for (bool verdict : {false, true})
        for (bool playoffs : {false, true}) {
            Promotion{verdict, playoffs}.exercise(reference, true);
            Promotion{verdict, playoffs}.exercise(modern, false);
        }
}
} // namespace
} // namespace cm::checks::fixtures

int main(int argc, char** argv) try {
    using namespace cm::checks::fixtures;
    require(argc == 2, "Expected a captured week");
    auto seed = std::make_unique<State>();
    load_match_snapshot(*seed, argv[1]);
    compare(*seed);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
