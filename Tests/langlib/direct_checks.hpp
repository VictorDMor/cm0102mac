#pragma once
#include "../support/return_comparison.hpp"

namespace cm::checks::language {
using namespace isolated;
struct Cases {
    unsigned returned = 0, failed = 0;
    bool result = false, arguments = false, order = false;
};
inline std::map<Word, Cases> direct_cases;

// The original and the frozen builder still agree instruction by
// instruction. Compare the *same* input independently with the direct
// implementation, including the access stream and interrupted calls.
// Native bodies have no instruction counter or artificial budget cuts.
template<class Method, class Services, class Observer>
void compare_direct(const State& input, const State& expected, const std::string& outcome,
                    Method body, const Services& old, Services& modern, Observer& observer,
                    const Effects& before, const std::string& label) {
    auto& cases = direct_cases[input.pc];
    auto actual = clone(input);
    Effects after;
    after.state = actual.get();
    actual->memory.date_observer = &after;
    std::string error;
    try { body(*actual, &modern, &observer); }
    catch (const std::exception& failure) { error = failure.what(); }
    actual->memory.date_observer = nullptr;
    require(error == outcome, label + " direct error " + error + " expected " + outcome);
    auto check_calls = [&] {
        require(old.calls.size() == modern.calls.size(), label + " count " +
                std::to_string(old.calls.size()) + "/" + std::to_string(modern.calls.size()));
        for (std::size_t i = 0; i < old.calls.size(); ++i) {
            const auto& ref = old.calls[i];
            const auto& got = modern.calls[i];
            require(ref.target == got.target && ref.stop == got.stop,
                    label + " order " + hex_address(ref.stop) + "/" + hex_address(got.stop));
            abi(ref.before, got.before, ref.target, true, label + " call " + hex_address(ref.stop));
            abi(ref.after, got.after, ref.target, true, label + " service " + hex_address(ref.stop));
        }
    };
    check_calls();
    require(old.released == modern.released, label + " release order");
    if constexpr (requires { old.cursor; })
        require(old.cursor == modern.cursor && old.closed == modern.closed && old.allocations == modern.allocations,
                label + " file ownership");
    if constexpr (requires { old.progress; }) require(old.progress == modern.progress, label + " progress");
    if (before.bytes != after.bytes) {
        const auto delta = std::mismatch(before.log.begin(), before.log.end(), after.log.begin(), after.log.end(),
            [](auto a, auto b) { return a.kind == b.kind && a.address == b.address && a.size == b.size && a.value == b.value; });
        throw std::runtime_error(label + " ordered memory #" + std::to_string(delta.first - before.log.begin())
            + " expected " + (delta.first == before.log.end() ? "end" : hex_address(delta.first->address))
            + " actual " + (delta.second == after.log.end() ? "end" : hex_address(delta.second->address)));
    }
    memory(expected, *actual, label, !error.empty());
    if (!error.empty()) {
        ++cases.failed;
        return;
    }
    auto result = [&] { abi(expected.registers, actual->registers, input.pc, false, label); };
    result();
    ++cases.returned;
    auto reject = [&](auto check, bool& detected) {
        try { check(); } catch (const std::runtime_error&) { detected = true; }
        require(detected, label + " missed mutation");
    };
    if (!cases.result) {
        actual->registers[12] ^= 1;
        reject(result, cases.result);
    }
    if (!cases.arguments && !modern.calls.empty()) {
        auto& call = modern.calls.front();
        call.before[12] ^= 1;
        reject(check_calls, cases.arguments);
        call.before[12] ^= 1;
        call.stop ^= 4;
        reject(check_calls, cases.order);
    }
}
inline void report_direct(auto entries) {
    for (Word entry : entries) {
        auto& counts = direct_cases.at(entry);
        require(counts.returned && counts.result, "Missing direct verification");
        if (entry != 0x10727860 && entry != 0x10727880)
            require(counts.arguments && counts.order, "Missing call controls");
        std::cout << "Direct " << hex_address(entry) << " returns=" << counts.returned
                  << " stops=" << counts.failed << '\n';
    }
}
} // namespace cm::checks::language
