#include "fixture.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"
#include "match_replay.hpp"
#include "rng_core_adapter.hpp"
#include "import_descriptor_adapter.hpp"

namespace cm::checks::squads {
namespace {
constexpr Word slots = world_scratch;
struct World {
    Word manager, team = 0, division = 0, player = 0, index = 0;
    explicit World(State& s) {
        guest::Cpu c(s);
        c.set(2, toc);
        const auto cell = [&](int at) { return c.u32(c.toc(at)); };
        manager = cell(-0x7a98);
        const auto clubs = cell(-0x7be8), total = cell(-0x7b50), competitions = cell(-0x7b5c), count = cell(-0x7b60);
        for (Word i = 0; i < total; ++i) {
            const auto candidate = clubs + 0x248 * i;
            const auto record = c.u32(candidate + 0x30);
            if (!record || c.u32(record) >= count) continue;
            const auto competition = c.u32(competitions + 4 * c.u32(record));
            if (!competition || !(c.u8(competition + 0x4c) & 2)) continue;
            const auto descriptor = c.u32(c.u32(competition) + 0x60);
            if (!descriptor || c.u32(descriptor) != 0x10451d10) continue;
            Word members = 0;
            for (Word j = 0; j < 50; ++j) {
                const auto person = c.u32(candidate + 0x98 + 4 * j);
                if (person && c.u32(person + 0x14)) {
                    ++members;
                    player = person;
                }
            }
            if (members < 25) continue;
            team = candidate;
            division = competition;
            index = c.u32(record);
            break;
        }
        require(manager && division && team && player, "Loaded numbered competition and full team");
        // Limit only the cloned league to one genuine club. Keep its real
        // vtable, descriptor, team roster, contracts and position ratings.
        map_world_scratch(s, slots, 0x1000);
        c.put32(slots, team);
        c.put32(division + 0x30, Word(-1));
        c.put16(division + 0x3e, 1);
        c.put8(division + 0x43, 1);
        c.put32(division + 0xa4, slots);
        for (int cell : {-0x7a30, -0x7a4c, -0x7a2c}) c.put32(c.toc(cell), index);
        c.put32(team + 0x14, index);
    }
};
struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool observed;
    Run(const State& s, bool original, bool watched)
        : state(clone(s)), trace(original || match_pc_profile_enabled()), observed(watched) {
        auto& d = squad_manager_diagnostics(*state);
        d.original = original;
        if (watched) d.observer = &trace;
        state->rng_original = original;
        state->rng_trace = watched;
        state->import_descriptor_original = original;
        state->budget = state->executed + 50000000;
    }
    Word invoke(Word root, Word manager, Word team, Word phase, Word mode) {
        auto& s = *state;
        guest::Cpu c(s);
        const auto top = c.sp();
        c.set({{3, manager}, {4, team}, {5, phase}, {6, mode}});
        c.set_lr(return_sentinel);
        s.pc = root;
        if (observed)
            run_until(s, return_sentinel);
        else
            run_owner_until(s, return_sentinel);
        require(s.pc == return_sentinel && c.sp() == top && c.r(2) == toc && !s.dispatch_scope && !s.native_scope,
                "Squad return");
        return c.r(3);
    }
    std::uint64_t count(Word entry) const {
        const auto& d = squad_manager_diagnostics(*state);
        return (d.original                   ? d.original_calls
                : match_pc_profile_enabled() ? d.profile_original_calls
                                             : d.returns)
            .at(owner::Index::find(entry));
    }
    void compare(const Run& other, const std::string& label) const {
        compare_family(squad_manager_diagnostics(*state), squad_manager_diagnostics(*other.state), label + " routes");
        if (observed && other.observed) {
            require(!trace.events.empty() && trace.events == other.trace.events, label + " call and return registers");
            require(state->rng_ordered_digest == other.state->rng_ordered_digest, label + " RNG order");
        }
        require(state->rng_original_calls == other.state->rng_calls && !other.state->rng_original_resume,
                label + " random draws");
        const auto& descriptors = match_pc_profile_enabled() ? other.state->import_descriptor_profile_original_calls
                                                             : other.state->import_descriptor_calls;
        require(state->import_descriptor_original_calls == descriptors, label + " descriptor calls");
        Image(*state).compare(*other.state, label);
    }
};
void exercise(State& initial) {
    const World world(initial);
    Run reference(initial, true, true), modern(initial, false, true), plain(initial, false, false);
    const auto invoke = [&](Word root, Word team, Word phase, Word mode = 0) {
        const auto label = hex_address(root);
        const auto prior = reference.count(root);
        const Word value = reference.invoke(root, world.manager, team, phase, mode);
        for (auto r : {&modern, &plain}) {
            require(r->invoke(root, world.manager, team, phase, mode) == value, label + " result");
            reference.compare(*r, label + (r->observed ? " observed" : " plain"));
        }
        require(reference.count(root) > prior, label + " missing activation");
        std::cout << label << " calls=" << reference.count(root) << " queries=" << reference.count(0x104add10)
                  << " updates=" << reference.count(0x104ade40) << " selections=" << reference.count(0x104ae160)
                  << " draws=" << modern.state->rng_calls[0] << std::endl;
        return value;
    };
    require(invoke(0x104ae570, world.team, 0) == 1, "Numbered club");
    invoke(0x104ad120, world.team, 1);
    require(reference.count(0x104add10) && reference.count(0x104ade40), "Nested club numbering");
    invoke(0x104ad840, world.team, world.player);
    const auto chosen = invoke(0x104ae160, world.team, 1);
    require(chosen && chosen <= 20, "Initial selection size");
    const auto assignments = reference.count(0x104ad120);
    const auto descriptors = reference.state->import_descriptor_original_calls.back();
    invoke(0x104acee0, world.division, 1, 1);
    require(reference.count(0x104ad120) == assignments + 1 &&
                reference.state->import_descriptor_original_calls.back() > descriptors,
            "Number a competition through its descriptor");
    const auto rounds = reference.count(0x104ae160);
    invoke(0x104adfa0, 1, 0);
    require(reference.count(0x104ae160) == rounds + 3, "Three registrations through the club method");
    invoke(0x104ae160, world.team, 3, 1);
    modern.trace.events.back().registers[12] ^= 1;
    try {
        reference.compare(modern, "Corrupt");
    } catch (const std::runtime_error& e) {
        if (std::string_view(e.what()) == "Corrupt call and return registers") return;
        throw;
    }
    throw std::runtime_error("Missing corrupt callback control");
}
} // namespace
} // namespace cm::checks::squads

int main(int argc, char** argv) try {
    using namespace cm::checks::squads;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
