#include "matches.hpp"
#include "compat/virtual_staff/match_call.hpp"
#include "virtual_staff_adapter.hpp"
#include "support/adapter_routes.hpp"

namespace cm::checks::virtuals {
namespace {
using namespace matches;

void typed_boundaries(bool profile) {
    constexpr owner::MatchSquads match{manager, game};
    struct Site {
        Word back, entry;
        owner::Slot slot;
    };
    for (auto [back, entry, slot] : std::array{
             Site{0x101cba74, prepare, owner::Slot::automatic}, Site{0x101cc01c, release, owner::Slot::automatic},
             Site{0x101cc1cc, prepare, owner::Slot::shared}, Site{0x101cc37c, release, owner::Slot::shared},
             Site{0x10371be8, prepare, owner::Slot::shared}, Site{0x10371d1c, release, owner::Slot::shared}}) {
        for (unsigned mode = 0; mode < 4; ++mode) {
            auto state = input(back - 4);
            auto& s = *state;
            guest::Cpu c(s);
            auto& d = virtual_staff_diagnostics(s);
            const auto index = owner::Index::find(entry);
            routes::Arrival arrival;
            d.observer = &arrival;
            if (mode == 1) d.entry_original[index] = true;
            if (mode == 2) d.resume = entry;
            s.budget = 0;
            const auto probe = +[](State& st) {
                guest::Cpu cpu(st);
                cpu.set(3, st.pc);
                cpu.finish();
                return true;
            };
            Scope<bool(State&)> instrument(dispatch_probe, mode == 3 ? probe : nullptr);
            try {
                if (entry == prepare)
                    match.prepare(c, slot, back);
                else
                    match.release(c, back);
                require(mode == 3 && c.r(3) == entry && s.pc == back && !s.executed, "Typed service intercepted");
            } catch (const routes::Arrival::Stop&) {
                require(mode < 2 && arrival.target == entry && arrival.generated == (mode == 1 || profile) &&
                            s.pc == entry && !s.executed,
                        "Typed service route");
            } catch (const std::runtime_error& e) {
                if (mode != 2 || std::string_view(e.what()) != "Native instruction budget exhausted") throw;
                require(!d.resume && s.executed == 1 && s.pc == entry, "Lost typed original resume");
            }
            require(c.r(3) == (mode == 3 ? entry : manager) && c.r(4) == game && c.lr() == back && c.sp() == stack &&
                        !s.dispatch_scope && !s.native_scope,
                    "Typed match arguments");
            if (entry == prepare) require(c.r(5) == Word(slot) && !c.r(6), "Typed match slot");
            require(d.calls[index] == (!mode && !profile) && d.original_calls[index] == (mode == 1) &&
                        d.profile_original_calls[index] == (!mode && profile),
                    "Typed route attribution");
        }
    }
}

void nested_selection(bool profile) {
    constexpr auto parent = owner::Index::find(prepare), child = owner::Index::find(bases);
    for (auto selected : {parent, child, owner::Index::missing}) {
        auto state = setup(prepare);
        auto& s = *state;
        guest::Cpu c(s);
        c.set({{5, Word(-2)}, {6, 1}});
        c.put32(list + 4, 0);
        c.put32(toc - 0x74d4, player);
        auto& d = virtual_staff_diagnostics(s);
        if (selected != owner::Index::missing) d.entry_original[selected] = true;
        unsigned fills = 0;
        static unsigned* count = nullptr;
        Scope<unsigned> active(count, &fills);
        Scope<bool(State&)> probe(dispatch_probe, [](State& st) {
            if (st.pc != fill && st.pc != append) return false;
            guest::Cpu cpu(st);
            if (st.pc == fill) {
                const auto n = (*count)++;
                require(n < 2 && cpu.r(4) == (n ? away : home) && cpu.r(5) == 900 + 25 * n && cpu.r(6) == 900 + 25 * n,
                        "Nested reservations");
            } else
                require(cpu.r(3) == list && cpu.u32(cpu.r(4)) == game && cpu.r(5) == 8, "Nested fixture publication");
            cpu.finish();
            return true;
        });
        run_until(s, return_sentinel);
        require(fills == 2 && !d.original_body && !d.resume && s.pc == return_sentinel, "Incomplete match selection");
        for (auto i : {parent, child}) {
            bool original = profile || selected == parent || selected == i;
            bool profiled = profile && selected != i;
            auto calls = i == parent ? 1u : 2u;
            require(d.calls[i] == (original ? 0u : calls) && d.returns[i] == d.calls[i] &&
                        d.original_calls[i] == (original && !profiled ? calls : 0u) &&
                        d.profile_original_calls[i] == (profiled ? calls : 0u) && !d.exits[i],
                    "Nested route attribution");
        }
    }
}
} // namespace
void verify_routes(bool profile) {
    typed_boundaries(profile);
    nested_selection(profile);
    routes::check_routes(
        owner::entries, [](State& s) -> auto& { return virtual_staff_diagnostics(s); }, try_modern_virtual_staff,
        0x10432540, 13, 33, profile, {}, routes::Probes::all);
}
} // namespace cm::checks::virtuals
int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::virtuals::verify_routes(profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
