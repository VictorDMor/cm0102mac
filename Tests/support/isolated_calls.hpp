#pragma once
#include "isolated_oracle.hpp"

namespace cm::checks::isolated {
// Replay one operation with the same scripted answers at each boundary.
// A stop compares live arguments, caller frame and writes up to that call.
template <auto Reference>
auto check_calls(Suite<Reference>& suite, const State& s, Rewrite rewrite, const Reply& reply = {},
                 bool interrupt = true) {
    const auto& record = suite.totals[s.pc];
    const auto before = record.calls;
    auto result = suite.compare(s, rewrite, {.reply = reply, .mutation = true, .repeat_unobserved = true});
    if (interrupt) {
        for (unsigned i = 1; i <= record.calls - before; ++i) suite.compare(s, rewrite, {.reply = reply, .stop_at = i});
    }
    return result;
}
} // namespace cm::checks::isolated
