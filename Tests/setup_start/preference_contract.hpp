#pragma once
#include "support/return_comparison.hpp"
#include "semantic_io_checks.hpp"

namespace cm::checks::preference_contract {
using namespace cm::semantic_io_checks;
template<class Event>
void services(const std::vector<Event>& reference, const std::vector<Event>& actual, const std::string& label) {
    require(reference.size() == actual.size(), label + " service count");
    for (unsigned i = 0; i < reference.size(); ++i) {
        const auto& a = reference[i];
        const auto& b = actual[i];
        const auto site = label + " service " + hex_address(a.target) + " at " + hex_address(a.stop);
        require(a.target == b.target && a.stop == b.stop, site + " order");
        isolated::abi(a.before, b.before, a.target, true, site);
        isolated::abi(a.after, b.after, a.target, true, site + " on exit");
        if constexpr (requires { a.stack; a.label; }) {
            require(a.stack == b.stack && a.label == b.label, site + " stack and caption");
            if (a.target == 0x103cbb30)
                require(read_be<8>(a.before.data() + guest::reg::fpr(1)) ==
                        read_be<8>(b.before.data() + guest::reg::fpr(1)), site + " layout coefficient");
        }
    }
}

// Native roots have no per-instruction budget. Check each stepped reference
// cut against the corresponding prefix of the complete native access trace.
// The service interruptions and memory holes run on both sides separately.
template<class Model>
void checkBudget(const State& input, Model& model, std::uint64_t cut, const std::vector<Effects::Access>& complete) {
    auto stopped = clone(input);
    stopped->budget = stopped->executed + cut;
    Effects observed;
    observed.state = stopped.get();
    stopped->memory.date_observer = &observed;
    try {
        model.reference(*stopped);
        throw std::runtime_error("Stepped preference reference passed the cut");
    } catch (const std::runtime_error& e) {
        require(std::string_view(e.what()) == "Native instruction budget exhausted" &&
                stopped->executed == stopped->budget + 1, "Exact stepped preference budget");
    }
    require(observed.log.size() <= complete.size(), "Preference budget trace length");
    for (unsigned i = 0; i < observed.log.size(); ++i) {
        const auto& a = observed.log[i];
        const auto& b = complete[i];
        require(a.kind == b.kind && a.address == b.address && a.size == b.size && a.value == b.value,
                "Stepped preference access prefix");
    }
}
} // namespace cm::checks::preference_contract
