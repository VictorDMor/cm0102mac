#include "fixture.hpp"
#include "compat/virtual_staff/call.hpp"
#include "support/adapter_routes.hpp"

namespace cm::checks::squads {
namespace {
struct Continue final : compat::RoutineObserver {
    Word target, back;
    unsigned entered = 0, returned = 0;
    Continue(Word target, Word back) : target(target), back(back) {}
    void enter(const State&, Word entry, bool) override {
        if (entry == target) require(!entered++, "Duplicate nested entry");
    }
    void leave(State& s, Word entry, bool, bool complete) override {
        if (entry != target) return;
        require(complete && !returned++ && s.pc == back && s.dispatch_scope && s.dispatch_scope->return_pc() == back,
                "Lost nested club continuation");
        throw GuestContextTransfer{&s, s.dispatch_scope};
    }
};
void resume_after_query() {
    for (bool generated : {false, true})
        for (bool probed : {false, true})
            for (bool from_staff : {false, true}) {
                auto state = input(0x104ae570);
                auto& s = *state;
                guest::Cpu c(s);
                c.set({{4, club}, {5, 0}});
                c.put32(club + 0x30, 0);
                auto& d = squad_manager_diagnostics(s);
                d.original = generated;
                const auto back = from_staff ? 0x10431dc0u : 0x104ad594u;
                const auto target = from_staff ? 0x104ae570u : 0x104add10u;
                if (!from_staff) c.set(4, 0);
                Continue continuation(target, back);
                Scope<compat::RoutineObserver> observer(d.observer, &continuation);
                const auto inspect = +[](State&) { return false; };
                Scope<bool(State&)> probe(dispatch_probe, probed ? inspect : nullptr);
                GuestDispatchScope parent(s, return_sentinel);
                if (from_staff) {
                    virtual_staff::Call call(s, 0x10431370, nullptr);
                    call.check_numbers(back);
                } else {
                    owner::Call call(s, 0x104ad120, nullptr);
                    call.manager(target, back);
                }
                require(s.pc == back && c.lr() == back && c.sp() == stack && !c.r(3) && s.dispatch_scope == &parent &&
                            !s.native_scope && !d.resume && !d.original_body && continuation.entered == 1 &&
                            continuation.returned == 1,
                        "Nested call did not resume once");
            }
}
void temporary_staff(bool profile) {
    constexpr Word entry = 0x104ae570, back = 0x10431dc0;
    constexpr auto index = owner::Index::find(entry);
    for (unsigned mode = 0; mode < 4; ++mode) {
        auto state = input(0x10431dbc);
        auto& s = *state;
        auto& d = squad_manager_diagnostics(s);
        routes::Arrival arrival;
        d.observer = &arrival;
        d.entry_original[index] = mode == 1;
        if (mode == 2) d.resume = entry;
        s.budget = 0;
        const auto probe = +[](State& state) {
            guest::Cpu c(state);
            c.set(3, state.pc);
            c.finish();
            return true;
        };
        Scope<bool(State&)> instrument(dispatch_probe, mode == 3 ? probe : nullptr);
        guest::Cpu c(s);
        c.set({{4, club}, {5, 0}});
        try {
            virtual_staff::Call call(s, 0x10431dbc, nullptr);
            call.check_numbers(back);
            require(mode == 3 && c.r(3) == entry && s.pc == back && !s.executed, "Intercept number query");
        } catch (const routes::Arrival::Stop&) {
            require(mode < 2 && arrival.target == entry && arrival.generated == (mode == 1 || profile) &&
                        s.pc == entry && !s.executed,
                    "Direct number query");
        } catch (const std::runtime_error& e) {
            if (mode != 2 || std::string_view(e.what()) != "Native instruction budget exhausted") throw;
            require(!d.resume && s.executed == 1 && s.pc == entry, "Original resume after number query");
        }
        require(c.r(3) == (mode == 3 ? entry : controller) && c.r(4) == club && !c.r(5) && c.lr() == back &&
                    c.sp() == stack && !s.dispatch_scope && !s.native_scope,
                "Number query arguments");
        require(d.calls[index] == (!mode && !profile) && d.original_calls[index] == (mode == 1) &&
                    d.profile_original_calls[index] == (!mode && profile),
                "Number query accounting");
    }
}
void league_method(bool profile) {
    constexpr Word start = 0x104ace40, child = 0x104acee0;
    constexpr auto parent_index = owner::Index::find(start), child_index = owner::Index::find(child);
    for (auto selected : {parent_index, child_index, owner::Index::missing}) {
        auto state = input(start);
        auto& s = *state;
        guest::Cpu c(s);
        c.put32(toc - 0x7b60, cells);
        c.put32(cells, 1);
        c.put32(toc - 0x7b5c, cells + 4);
        c.put32(cells + 4, cells + 8);
        c.put32(cells + 8, league);
        c.put32(league, league + 0x80);
        c.put32(league + 0xe0, league + 0x100);
        c.put32(league + 0x100, 0x10451d10);
        c.put32(league + 0x104, invalid);
        c.put32(league + 4, cells + 12);
        c.put32(cells + 12, 18);
        c.put32(toc - 0x6888, cells + 12);
        c.put8(league + 0x4c, 2);
        c.put32(toc - 0x7b80, cells + 16);
        c.put16(cells + 18, 2001);
        auto& d = squad_manager_diagnostics(s);
        if (selected != owner::Index::missing) d.entry_original[selected] = true;
        Scope<bool(State&)> intercept(dispatch_probe, [](State& state) {
            guest::Cpu cpu(state);
            if (state.pc == 0x10451d10) {
                require(cpu.r(12) == league + 0x100 && cpu.r(3) == league && cpu.r(4) == cpu.sp() + 0x3c && !cpu.r(5) &&
                            cpu.lr() == 0x104acf30 && cpu.r(2) == invalid && cpu.u32(cpu.sp() + 0x14) == toc,
                        "League descriptor");
                cpu.put32(cpu.r(4), 0);
                cpu.set(3, 0);
            } else
                return false;
            cpu.finish();
            return true;
        });
        run_until(s, return_sentinel);
        require(s.pc == return_sentinel && c.sp() == stack && c.r(2) == toc && !d.resume && !d.original_body,
                "Return from nested competition method");
        require(s.import_descriptor_calls.back() == !profile &&
                    s.import_descriptor_profile_original_calls.back() == profile,
                "Descriptor route");
        for (auto i : {parent_index, child_index}) {
            const bool fallback = profile || selected == parent_index || selected == i;
            const bool profiled = profile && selected != i;
            require(d.calls[i] == !fallback && d.returns[i] == d.calls[i] &&
                        d.original_calls[i] == (fallback && !profiled) && d.profile_original_calls[i] == profiled &&
                        !d.exits[i],
                    "Nested league route attribution");
        }
    }
}
} // namespace
void verify_routes(bool profile) {
    resume_after_query();
    temporary_staff(profile);
    league_method(profile);
    routes::check_routes(
        owner::entries, [](State& s) -> auto& { return squad_manager_diagnostics(s); }, try_modern_squad_manager,
        0x104aef90, 27, 109, profile, {}, routes::Probes::all);
}
} // namespace cm::checks::squads

int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::squads::verify_routes(profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
