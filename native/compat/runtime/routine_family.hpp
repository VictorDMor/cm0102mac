#pragma once
#include "aot_runtime.hpp"
#include <array>

namespace cm::aot::compat {

// A dense byte lookup over aligned entry points. Interior addresses must
// return the sentinel and stay in the generated continuation.
template <const auto& Entries> struct EntryIndex {
    static constexpr std::size_t missing = Entries.size();
    static_assert(missing > 0 && missing < 256);
    static constexpr auto slots = [] consteval {
        std::array<std::uint8_t, (Entries.back() - Entries.front()) / 16 + 1> result{};
        result.fill(missing);
        for (std::size_t i = 0; i < missing; ++i) {
            const auto entry = Entries[i];
            if ((entry & 15) || (i && entry <= Entries[i - 1])) throw "Expected sorted, aligned entries";
            result.at((entry - Entries.front()) / 16) = std::uint8_t(i);
        }
        return result;
    }();
    [[nodiscard]] static constexpr std::size_t find(std::uint32_t entry) {
        const auto offset = entry - Entries.front();
        return (offset & 15) || offset / 16 >= slots.size() ? missing : slots[offset / 16];
    }
};

struct RoutineObserver {
    virtual ~RoutineObserver() = default;
    virtual void enter(const State&, std::uint32_t entry, bool original) = 0;
    virtual void leave(State&, std::uint32_t entry, bool original, bool returned) = 0;
};

template <std::size_t Count> struct FamilyDiagnostics {
    bool original = false;
    bool original_body = false;
    std::array<bool, Count> entry_original{};
    std::array<std::uint64_t, Count> calls{}, returns{}, original_calls{}, profile_original_calls{}, exits{};
    std::uint32_t resume = 0;
    RoutineObserver* observer = nullptr;
};
} // namespace cm::aot::compat
