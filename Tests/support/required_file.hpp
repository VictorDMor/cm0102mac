#pragma once
#include "isolated_oracle.hpp"
#include "guest_abi.hpp"

namespace cm::checks::isolated {
// A handler can cancel a retry on either return. Exercise both callers
// with the sign bit alone, so narrowing the success flag loses the change.
inline void check_handled_lookup(Word lookup, Word dialog, auto reply, auto compare) {
    for (Word interrupt : {lookup, dialog}) {
        compare([&](State& state, Word service, unsigned n) {
            if (service == interrupt) guest::Cpu(state).set(28, 0x80000000);
            return reply(state, service, n);
        });
    }
}

// A child can resume on a copy of the constructor's active frame.
// Redirect its saved manager, then return on the original stack.
inline void redirect_manager(State& state, Word address) {
    guest::Cpu c(state);
    const auto other = c.sp() - 0x600;
    state.memory.copy_in(other, state.memory.copy_out(c.sp(), 0x380));
    c.set(1, other);
    c.put32(other + 0x368, address);
}

// Both destructors test equality after writing the new back chain.
inline void mark_empty(State& state, Effects& effects, Word at, unsigned) {
    if (effects.mutated || at != stack - 0x40) return;
    effects.mutated = true;
    guest::Cpu(state).set_cr(0, 2);
}

// Both constructors interleave two 16-byte strands in a 0x350-byte
// frame. Without a terminator the destination feeds both cursors.
// Cross the budget checkpoint and compare the first unmapped write.
inline void check_unterminated_lookup(State& input, auto compare) {
    constexpr Word start = stack - 0x350 + 0x59, end = stack + 0x22000;
    input.budget = 2'000'000;
    input.memory.map(stack + 0x1000, end - (stack + 0x1000));
    input.memory.copy_in(start, std::vector<std::uint8_t>(end - start, 0x55));
    auto result = compare(input);
    require(guest::Cpu(*result).r(11) >= end - 1 && result->executed >= 65536, "Missing unterminated name checkpoint");
}
} // namespace cm::checks::isolated
