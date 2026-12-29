#pragma once
#include "input.hpp"

namespace cm::checks::grounds {
// Compare every guest memory byte including the full frame. At calls we
// compare the call arguments and all preserved registers.
using Registers = decltype(State::registers);
inline void abi(const Registers& ref, const Registers& got, Word target, bool entering, const std::string& label) {
    auto field = [&](unsigned offset, unsigned length, const std::string& name) {
        for (unsigned i = offset; i < offset + length; ++i)
            if (ref[i] != got[i]) throw std::runtime_error(label + " " + name + " byte " + std::to_string(i) +
                " expected " + std::to_string(ref[i]) + " actual " + std::to_string(got[i]));
    };
    field(4, 40, "GPR");
    if (target == 0x10781320) field(48, 4, "callback");
    field(13 * 4, 19 * 4, "preserved GPR");
    for (int i = 14; i <= 31; ++i) field(guest::reg::fpr(i), 8, "preserved FPR");
    if (target == 0x10780fd8)
        field(guest::reg::fpr(1), 8, "FPR1");
    field(guest::reg::lr, 4, "LR");
    field(guest::reg::cr(entering ? 2 : 0), entering ? 3 : 8, "CR");
    field(1280 + 24, 8, "rounding and enables");
}

inline void memory(const State& ref, const State& got, const std::string& label, bool fault = false) {
    // Generated faults report the PC of the start of a translated run.
    require(fault || ref.pc == got.pc, label + " PC");
    require(ref.heap_end == got.heap_end && ref.allocated == got.allocated && ref.available == got.available &&
            ref.memory_error == got.memory_error && ref.native_calls == got.native_calls, label + " heap or imports");
    const auto ranges = ref.memory.mapped_ranges();
    require(ranges == got.memory.mapped_ranges(), label + " mapping");
    for (const auto& [at, length] : ranges) {
        const auto expected = ref.memory.copy_out(at, length);
        const auto actual = got.memory.copy_out(at, length);
        const auto delta = std::mismatch(expected.begin(), expected.end(), actual.begin());
        if (delta.first != expected.end())
            throw std::runtime_error(label + " memory at " + hex_address(at + Word(delta.first - expected.begin())));
    }
}
} // namespace cm::checks::grounds
