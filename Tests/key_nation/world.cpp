#include "fixture.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"
#include "match_replay.hpp"
#include "rng_core_adapter.hpp"
#include "import_descriptor_adapter.hpp"

namespace cm::checks::nations {
namespace {
constexpr Word slots = world_scratch;
struct Selection {
    Word team, row, nation, division;
};
// Use an active domestic league from the capture for the date paths.
// England also has optional divisions even when its league is inactive.
Selection representative(State& s) {
    guest::Cpu c(s);
    c.set(2, toc);
    const auto cell = [&](int offset) { return c.u32(c.toc(offset)); };
    const auto table = c.toc(-0x7b44);
    const auto clubs = cell(-0x7be8), total = cell(-0x7b50);
    for (Word row = 8; row < 34; ++row) {
        const auto address = table + row * 76;
        const auto nation = c.u32(address), division = c.u32(address + 0x20);
        if (!nation || !division || !(c.u8(nation + 0x120) & 2)) continue;
        for (Word i = 0; i < total; ++i) {
            const auto at = clubs + i * 0x248;
            if (c.u32(at + 0x2c) == nation && c.u32(at + 0x14) != UINT32_MAX) return {at, row, nation, division};
        }
    }
    throw std::runtime_error("No club with an active domestic calendar");
}
struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool observed;
    Run(const State& s, bool original, bool watched)
        : state(clone(s)), trace(original || match_pc_profile_enabled()), observed(watched) {
        auto& d = key_nation_diagnostics(*state);
        d.original = original;
        if (watched) d.observer = &trace;
        state->rng_original = original;
        state->rng_trace = watched;
        state->import_descriptor_original = original;
        state->budget = state->executed + 50000000;
    }
    Word invoke(Word root, Word a, Word b, Word x, Word y) {
        auto& s = *state;
        guest::Cpu c(s);
        const auto top = c.sp();
        c.set({{3, a}, {4, b}, {5, x}, {6, y}});
        c.set_lr(return_sentinel);
        s.pc = root;
        if (observed)
            run_until(s, return_sentinel);
        else
            run_owner_until(s, return_sentinel);
        require(s.pc == return_sentinel && c.sp() == top && c.r(2) == toc && !s.dispatch_scope && !s.native_scope,
                "Calendar return");
        return c.r(3);
    }
    std::uint64_t count(Word entry) const {
        const auto& d = key_nation_diagnostics(*state);
        return (d.original                   ? d.original_calls
                : match_pc_profile_enabled() ? d.profile_original_calls
                                             : d.returns)
            .at(owner::Index::find(entry));
    }
    void compare(const Run& other, const std::string& label) const {
        compare_family(key_nation_diagnostics(*state), key_nation_diagnostics(*other.state), label + " routes");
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
    const auto [team, row, nation, division] = representative(initial);
    map_world_scratch(initial, slots, 0x1000);
    guest::Cpu c(initial);
    const auto table = c.toc(-0x7b44), england = c.u32(table + 14 * 76);
    require(england, "English calendar");
    Run reference(initial, true, true), modern(initial, false, true), plain(initial, false, false);
    const auto invoke = [&](Word root, Word a = 0, Word b = 0, Word x = 0, Word y = 0) {
        const auto label = hex_address(root);
        const auto target = root == 0x100d9440 ? 0x101929b0 : root;
        const auto prior = reference.count(target);
        const auto result = reference.invoke(root, a, b, x, y);
        for (auto run : {&modern, &plain}) {
            require(run->invoke(root, a, b, x, y) == result, label + " result");
            reference.compare(*run, label + (run->observed ? " observed" : " plain"));
        }
        require(reference.count(target) > prior, label + " missing calendar call");
        return result;
    };
    require(invoke(0x10191f80, england) == 14, "English calendar lookup");
    require(invoke(0x10191f80, nation) == row, "Active calendar lookup");
    invoke(0x10191fd0, team);
    const auto active = invoke(0x100d9440, team);
    require(invoke(0x101929b0, team, slots, slots + 8) == active, "Date query with and without outputs");
    invoke(0x10192610, team);
    invoke(0x10192130, division);
    invoke(0x10192350, 0, team, slots + 0x40, 20);
    invoke(0x101924b0, 0, division, slots + 0x60, 20);
    require(invoke(0x10192d60, england, slots + 0x80, 64) == 1, "Optional English divisions");
    constexpr Word selection = slots + 0x100;
    const Word order = invoke(0x10192f30, 1);
    const auto comparisons = reference.count(0x10193010);
    require(order && comparisons > 34, "Sort by actual descriptor");
    require(invoke(0x101932f0, selection, 0, order, 1) == selection, "Active nation partition");
    invoke(0x101933f0, selection);
    invoke(0x101934f0, selection, england);
    invoke(0x10193420, selection, slots + 0x120, 64, 1);
    // Only the cloned worlds are reseeded. Existing callbacks, IDs,
    // year, localization and the concrete date constructors are live.
    require(invoke(0x10190180) == 1, "Initialize calendar definitions");
    guest::Cpu seeded(*modern.state);
    require(seeded.u32(table + row * 76) == nation && seeded.u32(table + row * 76 + 0x20) == division,
            "Live nation and definition");
    invoke(0x10191c40);
    std::cout << "34 calendars, " << comparisons << " sort callbacks, " << modern.trace.events.size() / 2
              << " observed family calls and " << modern.state->rng_calls[0] << " draws\n";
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
} // namespace cm::checks::nations

int main(int argc, char** argv) try {
    using namespace cm::checks::nations;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
