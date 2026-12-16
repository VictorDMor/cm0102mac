#pragma once
#include "support/isolated_oracle.hpp"

namespace cm::aot {
bool training_reference(State&, std::uint32_t root, bool first);
}

namespace cm::checks::training {
using namespace cm::checks::isolated;
inline Suite<training_reference> suite("Training");
inline auto& totals = suite.totals;
inline auto compare(const State& initial, Rewrite rewrite, const Plan& plan = {}) {
    return suite.compare(initial, rewrite, plan);
}
inline void report(Word entry, unsigned sites, std::set<Word> dependencies) {
    suite.report(entry, sites, std::move(dependencies));
}

} // namespace cm::checks::training
