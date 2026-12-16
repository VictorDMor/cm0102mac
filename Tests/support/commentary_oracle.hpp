#pragma once
#include "support/isolated_oracle.hpp"
#include "match_event_input.hpp"

namespace cm::aot {
bool commentary_reference(State&, std::uint32_t root, bool first);
}

namespace cm::checks::commentary {
using namespace cm::checks::isolated;
inline Suite<commentary_reference> suite("Commentary");
inline auto& totals = suite.totals;
inline auto compare(const State& initial, Rewrite rewrite, const Plan& plan = {}) {
    return suite.compare(initial, rewrite, plan);
}
inline void report(Word entry, unsigned sites, std::set<Word> dependencies) {
    suite.report(entry, sites, std::move(dependencies));
}

inline std::unique_ptr<State> input(Word entry) {
    auto s = event_fixture::seed(7);
    s->pc = entry;
    s->budget = 1000000;
    return s;
}

// A failing frame can expose earlier stores, the partially written save
// area and the condition field. No dependency should be reached here.
inline void frame_faults(Word entry, Rewrite rewrite) {
    for (Word sp : {stack - 0x3fc4, stack - 0x3ffc, stack + 0xff8, stack + 0x1004}) {
        auto s = input(entry);
        s->wr<4>(4, sp);
        compare(*s, rewrite, {.fault = true});
    }
}

} // namespace cm::checks::commentary
