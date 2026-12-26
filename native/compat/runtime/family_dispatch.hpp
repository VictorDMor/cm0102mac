#pragma once
#include "routine_family.hpp"
#include "match_turbo.hpp"
#include "routine_check.hpp"

namespace cm::aot::compat {

// Consume the one-shot resume on this page, and keep the whole family
// on original bodies until that activation unwinds. An entry-only
// selector must not make a nested owner part of the reference.
template <std::size_t N> void original_family_body(State& s, std::uint32_t entry, FamilyDiagnostics<N>& d) {
    struct Restore {
        std::uint32_t& resume;
        std::uint32_t prior;
        ~Restore() { resume = prior; }
    } restore{d.resume, d.resume};
    d.resume = entry;
    run_original_body(s, entry, d.original_body);
}

// The live path uses the index it already resolved. The checker runs
// each side on its own copy, with that state's diagnostics and entry.
template <const auto& Entries, const auto& Owners, FamilyDiagnostics<Entries.size()>& (*Diagnostics)(State&)>
bool dispatch_family(State& s, std::uint32_t entry, unsigned results = RoutineChecker::result_r3) {
    static_assert(Owners.size() == Entries.size());
    using Index = EntryIndex<Entries>;
    const auto index = Index::find(entry);
    if (index == Index::missing) return false;
    auto& d = Diagnostics(s);
    s.pc = entry;
    // A direct owner and its fallback page may both ask. Leave the
    // marker intact until that page starts the original body.
    if (d.resume == entry) [[unlikely]] return false;
    if (routine_checker && !routine_checker->wants(entry)) [[unlikely]]
        return false;
    const bool requested = d.original || d.entry_original[index];
    // A profiled parent also runs its original body. Its descendants
    // retain that attribution unless explicitly selected by the caller.
    const bool profile = !requested && match_pc_profile_enabled();
    const bool original = requested || profile || d.original_body;
    if (profile) [[unlikely]]
        ++d.profile_original_calls[index];
    else if (original) [[unlikely]]
        ++d.original_calls[index];
    else
        ++d.calls[index];
    if (d.observer) [[unlikely]]
        d.observer->enter(s, entry, original);
    try {
        if (original) [[unlikely]] {
            original_family_body(s, entry, d);
        } else {
            if (routine_checker) [[unlikely]] {
                constexpr auto reference = [](State& state, std::uint32_t pc) {
                    original_family_body(state, pc, Diagnostics(state));
                };
                constexpr auto rewrite = [](State& state, std::uint32_t pc) {
                    Owners.at(Index::find(pc))(state, nullptr);
                };
                routine_checker->check(s, entry, reference, rewrite, results);
            }
            Owners[index](s, nullptr);
        }
    } catch (...) {
        if (!original) ++d.exits[index];
        if (d.observer) [[unlikely]]
            d.observer->leave(s, entry, original, false);
        throw;
    }
    if (!original) ++d.returns[index];
    if (d.observer) [[unlikely]]
        d.observer->leave(s, entry, original, true);
    return true;
}

} // namespace cm::aot::compat
