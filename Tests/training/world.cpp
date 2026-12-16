#include "world_trace.hpp"
#include "match_replay.hpp"

namespace cm::checks::training::world {
// The comparator is used through a transition vector by the sort and
// by the binary search, and directly to extend a hit in both directions.
void check_nested(const World& world, const State& input, const State& s, const Trace& trace, Word entry,
                  unsigned variant) {
    const auto calls = [&](Word target) {
        return std::count_if(trace.events.begin(), trace.events.end(),
                             [=](const auto& e) { return e.enter && e.entry == target; });
    };
    switch (entry) {
    case destroy_manager:
        require(calls(0x103cf850) == 167, "Missing schedule element cleanup");
        break;
    case assign:
        require(calls(daily) && calls(position_update) && calls(prune_entry), "Missing assignment effects");
        break;
    case daily:
        require(calls(schedule_entry) && calls(coaching_entry) == 5 && calls(limit_entry) == 5 && calls(apply_entry),
                "Missing daily coaching or adjustments");
        require(calls(0x103d60d0) == 5, "Missing daily schedule intensities");
        break;
    case defaults_entry:
        require(calls(configure_entry) == 167 && calls(finish_schedule) == 167, "Missing schedule defaults");
        break;
    case effect_entry:
        require(calls(apply_entry) == 2 && calls(find_entry) == 2, "Missing temporary change or restoration");
        break;
    case position_update:
        require(calls(direction_entry) == 2 && calls(suitability_entry) == 2 && calls(add_entry) == 2,
                "Position or side did not compose");
        break;
    case put_grid:
        require(calls(info_entry) == 2 && calls(update_club) == 1, "Missing coach refresh");
        break;
    case get_grid:
        require(calls(info_entry) == 1 && s.native_calls > input.native_calls &&
                    s.memory.copy_out(variant ? world.record + variant : grid, 72) ==
                        input.memory.copy_out(world.record, 72),
                "Coach grid move or overlap");
        break;
    case add_entry:
    case find_entry: {
        if (variant) break;
        bool vector = false, lower = false, upper = false;
        for (const auto& event : trace.events) {
            if (!event.enter || event.entry != compare_entry) continue;
            const auto link = read_be<4>(event.registers.data() + 4128);
            if (link == 0x103d5bdc)
                lower = true;
            else if (link == 0x103d5c10)
                upper = true;
            else
                vector = true;
        }
        require(vector && (entry == add_entry || (lower && upper)), "Missing position callback or direct bound");
        break;
    }
    default:
        break;
    }
}

void check(const State& input, const World& world, Word entry, unsigned variant = 0) {
    const auto label = hex_address(entry) + "/" + std::to_string(variant);
    const auto i = training_manager::Index::find(entry);
    const bool profile = match_pc_profile_enabled();
    auto a = clone(input), b = clone(input);
    world.prepare(*a, entry, variant);
    world.prepare(*b, entry, variant);
    Trace reference(true), rewrite(profile);
    auto& original = training_manager_diagnostics(*a);
    auto& actual = training_manager_diagnostics(*b);
    original.original = true;
    training_schedule_diagnostics(*a).original = true;
    training_edit_session_diagnostics(*a).original = true;
    a->rng_trace = b->rng_trace = true;
    for (auto s : {a.get(), b.get()}) {
        auto* trace = s == a.get() ? &reference : &rewrite;
        Scope<compat::RoutineObserver> guard(training_manager_diagnostics(*s).observer, trace);
        Scope<compat::RoutineObserver> schedules(training_schedule_diagnostics(*s).observer, trace);
        Scope<compat::RoutineObserver> edits(training_edit_session_diagnostics(*s).observer, trace);
        const auto top = s->r<4>(4);
        try {
            run_until(*s, return_sentinel);
        } catch (const std::exception& e) {
            throw std::runtime_error(label + (s == a.get() ? " original " : " C++ ") + e.what());
        }
        require(s->pc == return_sentinel && s->r<4>(4) == top, label + " bad return");
    }
    require(a->rng_ordered_digest == b->rng_ordered_digest, label + " RNG order");
    check_nested(world, input, *b, rewrite, entry, variant);
    require(original.original_calls.at(i) && (profile ? actual.profile_original_calls : actual.returns).at(i),
            label + " missing root");
    require(original.original_calls == (profile ? actual.profile_original_calls : actual.returns) &&
                actual.calls == actual.returns,
            label + " nested route counters");
    require(reference.events == rewrite.events, label + " nested boundary");
    compare_children(*a, *b, label);
    const Image expected(*a);
    expected.compare(*b, label);
    if (!profile) {
        // Repeat without observers through the in-place table used by C++
        // callers. Matching the monitored run is a separate obligation.
        auto plain = clone(input);
        world.prepare(*plain, entry, variant);
        run_owner_until(*plain, return_sentinel);
        const auto& normal = training_manager_diagnostics(*plain);
        require(normal.returns == original.original_calls && normal.returns == normal.calls,
                label + " unobserved route counters");
        compare_children(*a, *plain, label + " unobserved");
        expected.compare(*plain, label + " unobserved");
    }
    std::cout << label << " returns=" << rewrite.events.size() / 2 << " nested=";
    for (unsigned j = 0; j < original.original_calls.size(); ++j)
        if (original.original_calls[j] && j != i)
            std::cout << hex_address(training_manager::entries[j]) << "*" << original.original_calls[j] << " ";
    std::cout << std::endl;
}
} // namespace cm::checks::training::world

int main(int argc, char** argv) try {
    using namespace cm::checks::training;
    require(argc == 2, "Expected a saved world");
    auto input_state = std::make_unique<State>();
    load_match_snapshot(*input_state, argv[1]);
    const world::World world(*input_state);
    world::storage(*input_state, world);
    for (auto entry : training_manager::entries) {
        if (entry == create_manager || entry == read_manager || entry == write_manager) continue;
        world::check(*input_state, world, entry);
    }
    world::check(*input_state, world, get_grid, 1);
    world::check(*input_state, world, add_entry, 1);
    world::check(*input_state, world, daily, 1);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
