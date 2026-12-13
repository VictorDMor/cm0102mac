// Probe the shipped page dispatcher at the event entries and at real bl sites.
// Stop on the first step of the callee, before it needs a match or a save.
#include "match_event_adapter.hpp"

#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace cm::aot;

void probe(std::uint32_t entry, std::uint32_t caller = 0) {
    State state;
    state.pc = caller ? caller : entry;
    state.budget = caller ? 1 : 0;
    auto& diagnostics = match_event_diagnostics(state);
    const bool cross_page = caller && (caller >> 12) != (entry >> 12);
    if (cross_page && (!dispatch_page(state) || state.pc != entry || state.executed != 1))
        throw std::runtime_error("Cross-page call missed its target");
    try {
        dispatch_page(state);
    } catch (const std::runtime_error& error) {
        if (std::string_view(error.what()) != "Native instruction budget exhausted") throw;
        if (state.pc != entry || state.executed != state.budget + 1 ||
            (caller && state.r<4>(4128) != caller + 4))
            throw std::runtime_error("Expected the first generated callee step");
        for (unsigned i = 0; i < match_event::entries.size(); ++i)
            if (diagnostics.calls[i] || diagnostics.original_calls[i] || diagnostics.profile_original_calls[i])
                throw std::runtime_error("Match event adapter intercepted production dispatch");
        return;
    }
    throw std::runtime_error("No generated entry step");
}
}

int main() {
    // The two earlier entries in the component belong to MATCH_ENG in play.
    constexpr std::uint32_t callers[] = {
        0x1020135c, 0x10200b70, 0x1020128c, 0x101ffef0, 0x102002e4, 0x10201310, 0x10201cac
    };
    static_assert(std::size(callers) + 2 == match_event::entries.size());
    for (unsigned i = 0; i < std::size(callers); ++i) {
        const auto entry = match_event::entries[i + 2];
        try {
            probe(entry);
            probe(entry, callers[i]);
        } catch (const std::exception& error) {
            std::cerr << std::hex << entry << ": " << error.what() << '\n';
            return 1;
        }
    }
    std::cout << "7 generated event entries, 5 cross-page and 2 same-page calls\n";
}
