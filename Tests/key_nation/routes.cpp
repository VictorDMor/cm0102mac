#include "fixture.hpp"
#include "compat/key_nation/club_query.hpp"
#include "engine_initialization_adapter.hpp"
#include "support/adapter_routes.hpp"

namespace cm::checks::nations {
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

void database(bool profile) {
    constexpr Word entry = 0x101929b0, back = 0x100d9460;
    constexpr auto index = owner::Index::find(entry);
    for (unsigned mode = 0; mode < 4; ++mode) {
        auto state = input(back - 4);
        auto& s = *state;
        auto& d = key_nation_diagnostics(s);
        routes::Arrival arrival;
        Scope<compat::RoutineObserver> listener(d.observer, &arrival);
        d.entry_original[index] = mode == 1;
        if (mode == 2) d.resume = entry;
        s.budget = 0;
        const auto probe = +[](State& state) {
            guest::Cpu c(state);
            require(state.pc == entry && c.r(3) == club && !c.r(4) && !c.r(5), "Database date arguments");
            c.set(3, state.pc);
            c.finish();
            return true;
        };
        Scope<bool(State&)> intercept(dispatch_probe, mode == 3 ? probe : nullptr);
        guest::Cpu c(s);
        try {
            auto active = owner::active_window(c, {club}, back);
            require(mode == 3 && active == entry && s.pc == back && !s.executed, "Date interception");
        } catch (const routes::Arrival::Stop&) {
            require(mode < 2 && arrival.target == entry && arrival.generated == (mode == 1 || profile) &&
                        s.pc == entry && !s.executed,
                    "Direct date query");
        } catch (const std::runtime_error& e) {
            if (mode != 2 || std::string_view(e.what()) != "Native instruction budget exhausted") throw;
            require(!d.resume && s.executed == 1 && s.pc == entry, "Resumed date query");
        }
        require(c.r(3) == (mode == 3 ? entry : club) && !c.r(4) && !c.r(5) && c.lr() == back && c.sp() == stack &&
                    !s.dispatch_scope && !s.native_scope,
                "Date query context");
        require(d.calls[index] == (!mode && !profile) && d.original_calls[index] == (mode == 1) &&
                    d.profile_original_calls[index] == (!mode && profile),
                "Date query attribution");
    }
    for (bool generated : {false, true})
        for (unsigned mode : {0u, 1u, 2u}) {
            auto state = input(back - 4);
            auto& s = *state;
            auto& d = key_nation_diagnostics(s);
            d.original = generated;
            guest::Cpu c(s);
            c.put32(row(0), nation);
            c.put16(row(0) + 0x2c, 90);
            c.put16(row(0) + 0x3c, 110);
            Continue continuation(entry, back);
            Scope<compat::RoutineObserver> listener(d.observer, &continuation);
            const auto inspect = +[](State&) { return false; };
            RoutineChecker checker([](Word) { return false; }, 1, 1);
            Scope<RoutineChecker> checking(routine_checker, mode == 2 ? &checker : nullptr);
            Scope<bool(State&)> intercept(dispatch_probe, mode == 1 ? inspect : nullptr);
            GuestDispatchScope parent(s, return_sentinel);
            const auto active = owner::active_window(c, {club}, back);
            // A filtered checker deliberately declines the owner entirely.
            const unsigned observed = mode != 2;
            require(continuation.entered == observed && continuation.returned == observed &&
                        d.calls[index] + d.original_calls[index] + d.profile_original_calls[index] == observed &&
                        checker.totals().empty(),
                    "Calendar checker filtering");
            require(active == 1 && s.pc == back && c.lr() == back && c.sp() == stack && s.dispatch_scope == &parent &&
                        !s.native_scope && !d.resume && !d.original_body,
                    "Calendar continuation");
        }
    // An observer may alter the guest stack at the return boundary.
    struct Corrupt final : compat::RoutineObserver {
        void enter(const State&, Word, bool) override {}
        void leave(State& s, Word root, bool, bool complete) override {
            if (root == 0x101929b0 && complete) guest::Cpu(s).set(1, stack - 4);
        }
    } corrupt;
    auto state = input(back - 4);
    auto& s = *state;
    guest::Cpu c(s);
    c.put32(row(0), nation);
    Scope<compat::RoutineObserver> listener(key_nation_diagnostics(s).observer, &corrupt);
    try {
        owner::active_window(c, {club}, back);
    } catch (const std::logic_error& e) {
        require(std::string_view(e.what()) == "Calendar call returned on a different stack" && c.sp() == stack - 4 &&
                    s.pc == back && !s.native_scope && !s.dispatch_scope,
                "Bad calendar return stack");
        return;
    }
    throw std::runtime_error("Missed displaced calendar stack");
}

void startup(bool profile) {
    constexpr Word site = 0x10000020, entry = owner::startup, constructor = 0x101935f0;
    constexpr auto index = owner::Index::find(constructor);
    static_assert(engine_initialization::entries[6] == entry);
    for (unsigned via = 0; via < 3; ++via) {
        auto initial = input(via == 2 ? site : entry);
        guest::Cpu cpu(*initial);
        cpu.put32(toc - 0x64cc, cells);
        cpu.put32(cells, constructor);
        cpu.put32(cells + 4, toc);
        std::unique_ptr<Image> expected;
        for (unsigned mode : {1u, 0u, 2u, 3u}) {
            auto state = clone(*initial);
            auto& s = *state;
            auto& init = engine_initialization_diagnostics(s);
            auto& d = key_nation_diagnostics(s);
            init.original = mode == 2;
            init.entry_original[6] = mode == 3;
            d.original = mode == 1;
            const auto back = via == 2 ? site + 4 : return_sentinel;
            if (via == 1)
                run_owner_until(s, back);
            else
                run_until(s, back);
            const bool original = mode != 0;
            require(init.calls[6] == (!original && !profile) && init.returns[6] == init.calls[6] &&
                        init.original_calls[6] == original &&
                        init.profile_original_calls[6] == (!original && profile) && !init.original_body,
                    "Startup table owner");
            require(d.calls[index] == (mode != 1 && !profile ? 34 : 0) && d.returns[index] == d.calls[index] &&
                        d.original_calls[index] == (mode == 1 ? 34 : 0) &&
                        d.profile_original_calls[index] == (mode != 1 && profile ? 34 : 0) && !d.resume &&
                        !d.original_body,
                    "All constructor callbacks");
            guest::Cpu c(s);
            require(s.pc == back && c.sp() == stack && !s.native_scope && !s.dispatch_scope, "Startup continuation");
            for (unsigned i = 0; i < 34; ++i)
                for (Word offset : {0x2cu, 0x3cu})
                    require(c.u32(row(i) + offset) == 0x002807b4 && c.u8(row(i) + offset + 4) == 1,
                            "Default calendar date");
            if (!expected)
                expected = std::make_unique<Image>(s);
            else
                expected->compare(s, "Startup constructor image");
        }
    }
}
} // namespace
void verify_routes(bool profile) {
    startup(profile);
    database(profile);
    routes::check_routes(
        owner::entries, [](State& s) -> auto& { return key_nation_diagnostics(s); }, try_modern_key_nation, 0x10193630,
        4, 198, profile, {0x10193010, 0x101935f0}, routes::Probes::all);
}
} // namespace cm::checks::nations

int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::nations::verify_routes(profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
