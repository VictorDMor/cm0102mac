#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace cm::aot {
// A library hook may count an original call or consume a one-shot
// resume before declining. Only the destination page can do that. Both
// kinds of in-place call leave the selection untouched for that page.
template<std::uint32_t Entry, const auto& Entries>
constexpr bool library_selected(bool original, std::uint32_t resume,
                                const std::array<bool, Entries.size()>& overrides = {}) {
    constexpr auto slot = std::find(Entries.begin(), Entries.end(), Entry) - Entries.begin();
    static_assert(slot < Entries.size());
    return !original && resume != Entry && !overrides[slot];
}

template<std::uint32_t Entry, const auto& Entries, auto Owner>
bool try_library_owner(auto& state, bool original, std::uint32_t resume,
                       const std::array<bool, Entries.size()>& overrides = {}) {
    return library_selected<Entry, Entries>(original, resume, overrides) && Owner(state, Entry);
}
} // namespace cm::aot
