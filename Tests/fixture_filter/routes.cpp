#include "fixture.hpp"
#include "compat/fixture_filter/query.hpp"
#include "support/adapter_routes.hpp"

namespace cm::checks::fixtures {
namespace {
struct Continuation final : compat::RoutineObserver {
    Word back;
    unsigned returns = 0;
    bool corrupt = false;
    GuestDispatchScope* ancestor = nullptr;
    explicit Continuation(Word pc) : back(pc) {}
    void enter(const State&, Word, bool) override {}
    void leave(State& s, Word, bool, bool complete) override {
        require(complete && !returns++ && s.pc == back && s.dispatch_scope && s.dispatch_scope->return_pc() == back,
                "Lost query continuation");
        if (corrupt)
            guest::Cpu(s).set(1, stack - 4);
        else
            throw GuestContextTransfer{&s, ancestor ? ancestor : s.dispatch_scope};
    }
};

enum class Mode { normal, original, resume, intercepted, declined, filtered, checked, ancestor, stack_change };

void caller(Word entry, Word back, bool profile) {
    const auto index = owner::Index::find(entry);
    for (auto mode : {Mode::normal, Mode::original, Mode::resume, Mode::intercepted, Mode::declined, Mode::filtered,
                      Mode::checked, Mode::ancestor, Mode::stack_change}) {
        auto state = input(back - 4);
        auto& s = *state;
        guest::Cpu c(s);
        bind(s, toc - 0x7b64, count);
        bind(s, stats_slots.front(), record);
        c.set({{3, invalid}, {4, invalid}});
        auto& d = fixture_filter_diagnostics(s);
        d.entry_original.at(index) = mode == Mode::original;
        if (mode == Mode::resume) d.resume = entry;
        Continuation continuation(back);
        continuation.corrupt = mode == Mode::stack_change;
        Scope<compat::RoutineObserver> listener(d.observer, &continuation);
        const bool handled = mode == Mode::intercepted, probed = handled || mode == Mode::declined;
        routes::Probe probe{entry, back, handled};
        Scope<routes::Probe> watch(routes::active_probe, &probe);
        const auto intercept = +[](State& s) {
            guest::Cpu c(s);
            require(c.r(3) == manager && c.r(4) == record, "Query arguments");
            if (!routes::intercept(s)) return false;
            // Only the low byte of the result should affect the caller.
            c.set(3, s.r<4>(guest::reg::lr) == 0x10452f04 ? 0x100 : 0x180);
            return true;
        };
        Scope<bool(State&)> instrument(dispatch_probe, probed ? intercept : nullptr);
        RoutineChecker checker([&](Word pc) { return mode == Mode::checked && pc == entry; }, 1, 1);
        checker.strict_volatile = true;
        checker.compare_f1 = true;
        Scope<RoutineChecker> checking(routine_checker,
                                       mode == Mode::filtered || mode == Mode::checked ? &checker : nullptr);
        GuestDispatchScope parent(s, return_sentinel);
        if (mode == Mode::ancestor) continuation.ancestor = &parent;
        bool transferred = false;
        try {
            const bool value = entry == friendly ? owner::Friendlies{manager}.contains(c, {record}, back)
                                                 : owner::Statistics{manager}.excludes(c, {record}, back);
            require(!continuation.corrupt && value == ((entry == statistics) != handled), "Direct query result");
        } catch (const GuestContextTransfer& transfer) {
            require(parent.resumes(transfer), "Missed ancestor");
            transferred = true;
        } catch (const std::logic_error& e) {
            if (!continuation.corrupt || !std::string_view(e.what()).contains("different stack")) throw;
        }
        const bool observed = !handled && mode != Mode::resume && mode != Mode::filtered;
        const auto& totals = checker.totals();
        if (mode == Mode::checked && !profile)
            require(totals.size() == 1 && totals.at(entry).calls == 1 && totals.at(entry).checked == 1 &&
                        !checker.differences(),
                    "Unchecked query");
        else
            require(totals.empty(), "Unexpected routine check");
        require(continuation.returns == observed && probe.hits == probed && transferred == (mode == Mode::ancestor),
                "Unexpected query observer");
        require(s.dispatch_scope == &parent && !s.native_scope && s.pc == back && c.lr() == back &&
                    c.sp() == (continuation.corrupt ? stack - 4 : stack) && !d.resume && !d.original_body,
                "Query context");
        const bool control = mode == Mode::original;
        require(d.original_calls[index] == control &&
                    d.profile_original_calls[index] == (observed && !control && profile) &&
                    d.calls[index] == (observed && !control && !profile) && d.returns[index] == d.calls[index],
                "Query attribution");
    }
}

void verify(bool profile) {
    caller(friendly, 0x10452f24, profile);
    caller(statistics, 0x10452f04, profile);
    routes::check_routes(
        owner::entries, [](State& s) -> auto& { return fixture_filter_diagnostics(s); }, try_modern_fixture_filter,
        0x104abfc0, 1, 122, profile, {}, routes::Probes::all);
}
} // namespace
} // namespace cm::checks::fixtures

int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::fixtures::verify(profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
