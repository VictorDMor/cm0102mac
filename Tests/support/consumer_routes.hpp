#pragma once
#include "adapter_routes.hpp"

namespace cm::checks::routes {
// Exercise a typed C++ consumer with the same stops as a generated
// caller. The expected words are declared by the caller's ABI test.
struct Invocation {
    Word entry, back;
    std::vector<Word> args;
};

template <class Index>
void check_consumer(const Invocation& site, bool profile, auto input, auto diagnostics, auto invoke) {
    const auto index = Index::find(site.entry);
    enum class Mode { normal, original, resume, probe };
    for (Mode mode : {Mode::normal, Mode::original, Mode::resume, Mode::probe}) {
        auto state = input(site.back - 4);
        auto& s = *state;
        auto& d = diagnostics(s);
        Arrival arrival;
        isolated::Scope<compat::RoutineObserver> listener(d.observer, &arrival);
        d.entry_original.at(index) = mode == Mode::original;
        if (mode == Mode::resume) d.resume = site.entry;
        s.budget = 0;
        const auto probe = +[](State& target) {
            guest::Cpu(target).finish();
            return true;
        };
        isolated::Scope<bool(State&)> intercept(dispatch_probe, mode == Mode::probe ? probe : nullptr);
        guest::Cpu c(s);
        const auto label = hex_address(site.entry) + " from " + hex_address(site.back);
        for (unsigned n = 0; n < site.args.size(); ++n) c.set(n + 3, ~site.args[n]);
        try {
            invoke(c);
            require(mode == Mode::probe && s.pc == site.back && !s.executed, "Missed consumer probe " + label);
        } catch (const Arrival::Stop&) {
            require((mode == Mode::normal || mode == Mode::original) && arrival.target == site.entry &&
                        arrival.generated == (mode == Mode::original || profile) && s.pc == site.entry && !s.executed,
                    "Consumer dispatch " + label);
        } catch (const std::runtime_error& e) {
            if (mode != Mode::resume || std::string_view(e.what()) != "Native instruction budget exhausted") throw;
            require(!d.resume && s.executed == 1 && s.pc == site.entry, "Resume " + label);
        }
        unsigned n = 3;
        for (auto expected : site.args) require(c.r(n++) == expected, "Consumer arguments " + label);
        require(c.lr() == site.back && c.sp() == stack && c.r(2) == toc && !s.dispatch_scope && !s.native_scope,
                "Continuation " + label);
        require(d.calls[index] == (mode == Mode::normal && !profile) &&
                    d.original_calls[index] == (mode == Mode::original) &&
                    d.profile_original_calls[index] == (mode == Mode::normal && profile),
                "Attribution " + label);
    }
}
} // namespace cm::checks::routes
