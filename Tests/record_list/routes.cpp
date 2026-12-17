#include "fixture.hpp"
#include "support/adapter_routes.hpp"
#include "list_search.hpp"
#include "list_search_index.hpp"

namespace cm::checks::lists {
namespace {
bool out_of_memory(State& s) {
    if (s.pc != allocate) return false;
    guest::Cpu c(s);
    require(c.r(3) == 16, "Node allocation argument");
    c.set(3, 0);
    c.finish();
    return true;
}

void nested_selection(bool profile) {
    constexpr auto parent = owner::Index::find(assign), child = owner::Index::find(append);
    Scope<bool(State&)> probe(dispatch_probe, out_of_memory);
    for (auto selected : {parent, child, owner::Index::missing}) {
        auto state = input(assign);
        auto& s = *state;
        guest::Cpu c(s);
        chain(c, list, 0, 0);
        chain(c, source, 8, 3, node(9));
        c.set(4, source);
        auto& d = record_list_diagnostics(s);
        if (selected != owner::Index::missing) d.entry_original.at(selected) = true;
        run_until(s, return_sentinel);
        require(!c.u32(source + 12) && !c.u16(list) && !c.r(3) && !d.original_body && !d.resume, "Assignment exit");
        for (auto index : {parent, child}) {
            const bool original = profile || selected == parent || selected == index;
            const bool profiled = profile && selected != index;
            const auto n = index == parent ? 1u : 3u;
            require(d.calls[index] == (original ? 0u : n) && d.returns[index] == d.calls[index] &&
                        d.original_calls[index] == (original && !profiled ? n : 0u) &&
                        d.profile_original_calls[index] == (profiled ? n : 0u) && !d.exits[index],
                    "Partial original selection");
        }
    }
}

void mutations() {
    Scope<bool(State&)> probe(dispatch_probe, out_of_memory);
    for (bool original : {false, true}) {
        for (Word entry : owner::entries) {
            auto state = input(entry);
            auto& s = *state;
            auto& index = list_search_index(s);
            const auto generation = index.mutations;
            guest::Cpu c(s);
            const bool cursor = entry == forward || entry == backward || entry == peek;
            chain(c, list, 0, 1, node(0));
            c.put32(node(0) + 8, fresh);
            record_list_diagnostics(s).original = original;
            // Stop all other mutators on their very first instruction.
            if (!cursor && entry != append) s.budget = 0;
            try {
                run_until(s, return_sentinel);
                require(cursor || entry == append, "Missing budget stop");
                if (!cursor)
                    require(!c.r(3) && !c.u32(node(0) + 8) && c.u16(list) == 1 && c.u32(list + 8) == node(0) &&
                                !utility_object_diagnostics(s).calls[0],
                            "Failed append must still clear the tail link");
            } catch (const std::runtime_error& error) {
                if (s.budget || std::string_view(error.what()) != "Native instruction budget exhausted") throw;
            }
            require(index.mutations == generation + !cursor, "Index mutation count");
        }
    }
}
} // namespace

void check_traversal();

void routes_for_lists(bool profile) {
    check_traversal();
    nested_selection(profile);
    mutations();
    routes::check_routes(owner::entries, [](State& s) -> auto& { return record_list_diagnostics(s); },
                         try_modern_record_list, 0x107390e0, 0, 739, profile, {}, routes::Probes::all);
}
} // namespace cm::checks::lists

int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                   "Unexpected profile selection");
    cm::checks::lists::routes_for_lists(profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
