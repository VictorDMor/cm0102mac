#pragma once
#include "isolated_coverage.hpp"
#include "guest_abi.hpp"

namespace cm::checks::isolated {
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
    if (target == 0x10780fd8 || target == 0x1049cc40 || target == 0x10303560)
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
inline auto writes(const Effects& effects) {
    std::vector<std::array<std::uint64_t, 3>> result;
    for (const auto& item : effects.log)
        if (item.kind == 2 && (item.address < stack - 0x800 || item.address >= stack + 0x100))
            result.push_back({item.address, item.size, item.value});
    return result;
}

template<auto Reference>
void check_return(Suite<Reference>& suite, const State& initial, Rewrite body, const Reply& service, unsigned stop = 0, bool fault = false) {
    auto& stats = suite.totals[initial.pc];
    const auto label = hex_address(initial.pc) + " #" + std::to_string(stats.returned);
    auto reference = clone(initial), actual = clone(initial);
    Coverage coverage;
    Plan plan{.reply = service, .stop_at = stop, .fault = fault};
    Services old(plan), modern(plan);
    Effects before, after;
    std::string error;
    {
        Scope<Coverage> evidence(active_sites, &coverage);
        error = suite.run(*reference, old, before, nullptr);
    }
    require(plan.accepts(error, old.interrupted), label + " original " + error);
    const auto observed = suite.run(*actual, modern, after, body);
    require(error == observed && plan.accepts(observed, modern.interrupted), label + " C++ " + observed);
    const auto trace = [&] {
        require(old.calls.size() == modern.calls.size(), label + " call count");
        for (unsigned i = 0; i < old.calls.size(); ++i) {
            const auto& a = old.calls[i];
            const auto& b = modern.calls[i];
            require(a.target == b.target && a.back == b.back, label + " call order");
            abi(a.inputs, b.inputs, a.target, true, label + " call " + hex_address(a.back));
        }
    };
    trace();
    memory(*reference, *actual, label, fault);
    require(writes(before) == writes(after), label + " write order");
    if (stop || fault) {
        if (stop) ++stats.interrupted;
        else ++stats.faults;
        return;
    }
    const auto result_check = [&] { abi(reference->registers, actual->registers, initial.pc, false, label); };
    result_check();
    stats.sites.insert(coverage.sites.begin(), coverage.sites.end());
    stats.edges.insert(coverage.edges.begin(), coverage.edges.end());
    for (const auto& call : old.calls) stats.continuations.emplace(call.target, call.back);
    ++stats.returned;

    // Corrupt only the tested side after an accepted comparison. A control
    // succeeds only when the corresponding contract rejects that change.
    if (!stats.result_control) {
        actual->registers[12] ^= 1;
        try { result_check(); }
        catch (const std::runtime_error& e) {
            stats.result_control = std::string_view(e.what()).starts_with(label + " GPR");
        }
        require(stats.result_control, label + " missed result mutation");
    }
    if (!stats.call_control && !modern.calls.empty()) {
        const auto saved = modern.calls.front().inputs;
        modern.calls.front().inputs[12] ^= 1;
        bool detected = false;
        try { trace(); }
        catch (const std::runtime_error& e) {
            detected = std::string_view(e.what()).find("GPR byte 12") != std::string_view::npos;
        }
        require(detected, label + " missed argument mutation");
        modern.calls.front().inputs = saved;
        // A loop can issue two calls at the same site. Swapping those
        // arguments would only exercise the previous control again.
        if (modern.calls.size() >= 2 && modern.calls[0].back != modern.calls[1].back)
            std::swap(modern.calls[0], modern.calls[1]);
        else modern.calls.front().back ^= 4;
        try { trace(); }
        catch (const std::runtime_error& e) { stats.call_control = e.what() == label + " call order"; }
        require(stats.call_control, label + " missed call mutation");
    }
}
} // namespace cm::checks::isolated
