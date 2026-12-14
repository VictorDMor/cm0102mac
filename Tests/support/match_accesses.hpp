#pragma once

#include "child_observations.hpp"
#include "guest_abi.hpp"
#include "routine_check.hpp"
#include <algorithm>
#include <utility>

namespace cm::checks {

// Supplemental checks for bounded, self-contained match cases. The normal
// comparison keeps its write tracker in date_observer. That also enables
// diagnostic reads, so a second run uses only a passive write observer and
// the production dispatch table. No scripted answers on this path.
struct MatchAccess {
    std::uint32_t at;
    unsigned size;
    std::uint64_t value;
    bool operator==(const MatchAccess&) const = default;
};

struct MatchStores final : aot::MemoryObserver {
    std::vector<MatchAccess> stores;
    void written(std::uint32_t at, const std::uint8_t* bytes, std::size_t size) override {
        if (!size || size > 8) throw std::runtime_error("Expected a scalar match store");
        std::uint64_t value = 0;
        for (std::size_t i = 0; i < size; ++i) value = (value << 8) | bytes[i];
        stores.push_back({at, unsigned(size), value});
    }
    void mapped(std::uint32_t, std::uint64_t) override { throw std::runtime_error("Unexpected match mapping"); }
    void cleared(std::uint32_t, std::uint64_t) override { throw std::runtime_error("Unexpected match clear"); }
};

struct MatchAccessChecks {
    unsigned cases = 0;
    std::uint64_t loads = 0, stores = 0;
    bool reordered = false, changed = false;

    void check(aot::State& s, std::uint32_t entry, aot::RoutineRunner original, aot::RoutineRunner rewrite,
               bool corrupt, const auto& flush) {
        const auto sp = aot::guest::Cpu(s).sp(), back = aot::guest::Cpu(s).lr();
        const auto local = [=](std::uint32_t at) { return at < sp && sp - at <= 0x100000; };
        const auto observe = [&](aot::RoutineRunner run, bool reading) {
            return collect_observations<MatchAccess>("match accesses " + aot::hex_address(entry), [&](auto send) {
                if (s.memory.read_trace || s.memory.date_observer || s.memory.observer)
                    throw std::runtime_error("Match access check needs a fresh observer");
                std::vector<std::pair<std::uint32_t, unsigned>> reads;
                MatchStores writes;
                if (reading) s.memory.read_trace = &reads;
                else s.memory.observer = &writes;
                aot::dispatch_probe = nullptr;
                if (!reading && run == rewrite) aot::routine_checker = nullptr;
                run(s, entry);
                if (s.pc != back || aot::guest::Cpu(s).sp() != sp)
                    throw std::runtime_error("Match access check did not return to its caller");
                if (reading) {
                    if (s.memory.read_trace != &reads) throw std::runtime_error("Lost match read trace");
                    for (const auto& [at, size] : reads) if (!local(at)) send(MatchAccess{at, size, 0});
                } else {
                    if (s.memory.observer != &writes) throw std::runtime_error("Lost match store observer");
                    for (const auto& item : writes.stores) if (!local(item.at)) send(item);
                }
                flush();
            });
        };
        for (const bool reading : {true, false}) {
            const auto expected = observe(original, reading);
            auto actual = observe(rewrite, reading);
            const auto first_change = [&] { return std::ranges::mismatch(expected, actual).in1 - expected.begin(); };
            if (expected.empty() || expected.size() != actual.size() || first_change() != std::ptrdiff_t(expected.size())) {
                const auto at = std::size_t(first_change());
                const auto describe = [&](const auto& events) {
                    if (at == events.size()) return std::string("end");
                    const auto& e = events[at];
                    return aot::hex_address(e.at) + "/" + std::to_string(e.size) + "=" + std::to_string(e.value);
                };
                throw std::runtime_error(aot::hex_address(entry) + (reading ? " read " : " store ") +
                    std::to_string(at) + " original " + describe(expected) + " rewrite " + describe(actual));
            }
            (reading ? loads : stores) += actual.size();
            if (corrupt && reading && !reordered && actual.size() >= 2 && actual[0] != actual[1]) {
                std::swap(actual[0], actual[1]);
                reordered = first_change() == 0;
            } else if (corrupt && !reading && !changed) {
                const auto field = std::ranges::find_if(actual, [=](const auto& item) {
                    return item.at < sp || item.at - sp >= 0x38;
                });
                if (field != actual.end()) {
                    field->value ^= 1;
                    changed = first_change() == field - actual.begin();
                }
            }
        }
        ++cases;
    }
};
} // namespace cm::checks
