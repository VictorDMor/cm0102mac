#include "matches.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"
#include "compat/virtual_staff/match_call.hpp"
#include "virtual_staff_adapter.hpp"
#include "match_replay.hpp"
#include "rng_core_adapter.hpp"
#include <iostream>
#include <string_view>

namespace cm::checks::virtuals {
namespace {
using namespace matches;
constexpr Word record = world_scratch;
struct World {
    Word service, first_team, second_team, staff, players, attributes, people_base;
    explicit World(State& s) {
        guest::Cpu c(s);
        c.set(2, toc);
        service = c.u32(c.toc(-0x7b20));
        staff = c.u32(c.toc(-0x7be4));
        players = c.u32(c.toc(-0x74d4));
        people_base = c.u32(c.toc(-0x7be0));
        attributes = c.u32(c.toc(-0x7b38));
        const auto clubs = c.u32(c.toc(-0x7be8)), total = c.u32(c.toc(-0x7b50));
        require(service && staff && players && attributes && people_base && clubs && total >= 2,
                "Loaded staff manager");
        first_team = second_team = 0;
        for (Word i = 0; i < total && !second_team; ++i) {
            const auto team = clubs + i * 0x248;
            const auto id = c.u32(team);
            if (!c.u32(team + 0x2c) || id == c.u32(c.toc(-0x7208)) || id == c.u32(c.toc(-0x7204))) continue;
            if (!first_team)
                first_team = team;
            else
                second_team = team;
        }
        require(second_team && c.u16(service + 0x5c) == 0, "Two eligible teams and an empty match list");
        // Alter only the cloned world. Empty rosters force the real
        // assessment, generation and reseed paths on both sides.
        for (const auto team : {first_team, second_team})
            for (unsigned i = 0; i < 50; ++i) c.put32(team + 0x98 + 4 * i, 0);
        // Give the simulated club a stable controller. Use the last real
        // staff ID for reservation zero, independent of the active user.
        c.put16(c.toc(-0x7bb0) + 0x2c58, 0);
        const auto manager = people_base + 112 * (staff - 1);
        require(c.u32(manager) == staff - 1, "Manager reservation");
        c.put32(c.toc(-0x7bb0) + 4, manager);
        c.put32(service + 0x18, 0);
        map_world_scratch(s, record, 4096);
        c.put32(record, 0xfffffffe);
        c.put32(record + 0x1c, first_team);
        c.put32(record + 0x20, second_team);
        c.put8(record + 0x41, 1);
    }

    Word members(State& s, Word team, Word base) const {
        guest::Cpu c(s);
        Word total = 0;
        for (Word i = 0; i < 50; ++i) {
            auto person = c.u32(team + 0x98 + 4 * i);
            if (!person) continue;
            auto id = c.u32(person);
            require(id >= staff + base && id < staff + base + 25 && person == people_base + 112 * id,
                    "Staff reservation");
            auto player = c.u32(person + 0x14);
            require(player == attributes + 72 * (players + id - staff) && c.u32(player) == players + id - staff,
                    "Player reservation");
            ++total;
        }
        return total;
    }
};

struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    const World& w;
    bool observed;
    Run(const State& s, const World& world, bool original, bool watched)
        : state(clone(s)), trace(original || match_pc_profile_enabled()), w(world), observed(watched) {
        auto& d = virtual_staff_diagnostics(*state);
        d.original = original;
        if (watched) d.observer = &trace;
        state->rng_original = original;
        state->rng_trace = watched;
        state->budget = state->executed + 50000000;
    }
    void match(Word entry) {
        auto& s = *state;
        guest::Cpu c(s);
        const auto top = c.sp();
        const owner::MatchSquads squads{w.service, record};
        if (entry == prepare)
            squads.prepare(c, owner::Slot::shared, return_sentinel);
        else
            squads.release(c, return_sentinel);
        require(c.sp() == top && s.pc == return_sentinel && !s.native_scope && !s.dispatch_scope, "Match boundary");
    }
    void club(Word entry, Word team) {
        auto& s = *state;
        guest::Cpu c(s);
        const auto top = c.sp();
        c.set({{3, w.service}, {4, team}, {5, 0}, {6, 0}});
        if (entry == move) c.set({{5, w.staff + 700}, {6, w.players + 700}});
        s.pc = entry;
        c.set_lr(return_sentinel);
        if (observed)
            run_until(s, return_sentinel);
        else
            run_owner_until(s, return_sentinel);
        require(c.sp() == top && s.pc == return_sentinel && !s.native_scope && !s.dispatch_scope, "Club boundary");
    }
    std::uint64_t count(Word entry) const {
        const auto& d = virtual_staff_diagnostics(*state);
        const auto& calls = d.original                   ? d.original_calls
                            : match_pc_profile_enabled() ? d.profile_original_calls
                                                         : d.returns;
        return calls.at(owner::Index::find(entry));
    }
    void compare(const Run& other, const std::string& label) const {
        compare_family(virtual_staff_diagnostics(*state), virtual_staff_diagnostics(*other.state), label + " routes");
        if (observed && other.observed) {
            require(!trace.events.empty() && trace.events == other.trace.events, label + " register sequence");
            require(state->rng_ordered_digest == other.state->rng_ordered_digest, label + " random draw order");
        }
        require(state->rng_original_calls == other.state->rng_calls && !other.state->rng_original_resume,
                label + " RNG routes");
        Image(*state).compare(*other.state, label);
    }
};
void exercise(State& initial) {
    const World w(initial);
    Run reference(initial, w, true, true), current(initial, w, false, true), plain(initial, w, false, false);
    for (Word entry : {prepare, prepare, release}) {
        for (Run* run : {&reference, &current, &plain}) run->match(entry);
        reference.compare(current, "Watched match");
        reference.compare(plain, "Unobserved match");
        auto& s = *current.state;
        const auto a = w.members(s, w.first_team, 800), b = w.members(s, w.second_team, 825);
        const auto generated = current.count(0x10431370);
        const auto registered = guest::Cpu(s).u16(w.service + 0x5c);
        std::cout << hex_address(entry) << " roster=" << a << "/" << b << " created=" << generated
                  << " draws=" << s.rng_calls[0] << " seeds=" << s.rng_calls[1] << " registrations=" << registered
                  << std::endl;
        require(generated > 0 && current.count(fill) == 2 && current.count(0x10430910) == 2 &&
                    s.rng_calls[0] > generated && s.rng_calls[1] >= generated + 2,
                "Missing nested generation");
        require(entry == prepare ? (a && b && a + b == generated && registered == 1) : (!a && !b && !registered),
                "Temporary squad lifetime");
    }
    const auto first_match = current.count(0x10431370);
    Word roster = 0;
    std::uint64_t draws = 0, seeds = 0;
    for (Word entry : {assign, assign, move, team_release}) {
        for (Run* run : {&reference, &current, &plain}) run->club(entry, w.first_team);
        reference.compare(current, "Watched club");
        reference.compare(plain, "Unobserved club");
        auto& s = *current.state;
        auto c = guest::Cpu(s);
        const auto total = w.members(s, w.first_team, entry == assign ? 900 : 700);
        if (!roster) {
            roster = total;
            draws = s.rng_calls[0];
            seeds = s.rng_calls[1];
        }
        const bool freed = entry == team_release;
        require(roster && total == (freed ? 0 : roster) && c.u32(w.service + 0x18) == (freed ? 0 : w.first_team),
                "Club reservation");
        require(current.count(0x10431370) == first_match + roster && current.count(move) == (entry != assign) &&
                    current.count(assigned) == current.count(assign) && s.rng_calls[0] == draws &&
                    s.rng_calls[1] == seeds,
                "Relocation or repeated assignment regenerated players");
        std::cout << hex_address(entry) << " roster=" << total << " created=" << current.count(0x10431370)
                  << " moves=" << current.count(move) << " attached=" << current.count(assigned) << " draws=" << draws
                  << " seeds=" << seeds << '\n';
    }
    current.state->rng_ordered_digest ^= 1;
    try {
        reference.compare(current, "Corrupt");
    } catch (const std::runtime_error& error) {
        if (std::string_view(error.what()) == "Corrupt random draw order") return;
        throw;
    }
    throw std::runtime_error("Missed corrupt RNG sequence");
}
} // namespace
} // namespace cm::checks::virtuals

int main(int argc, char** argv) try {
    using namespace cm::checks::virtuals;
    require(argc == 2, "Expected an existing world snapshot");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
