#include "domestic_awards_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    const std::set<std::uint32_t> constructors{
        0x10435880, 0x10439fe0, 0x1043a840, 0x1043c980, 0x1043d160, 0x1043e5b0, 0x1043f350, 0x1043fe40,
        0x10440c70, 0x104422a0, 0x10446d90, 0x10447af0, 0x104483a0, 0x10449710, 0x10449de0, 0x1044c0b0};
    std::set<std::uint32_t> virtual_entries;
    for (const auto entry : domestic_awards::entries)
        if (!constructors.contains(entry)) virtual_entries.insert(entry);
    cm::checks::routes::check_routes(
        domestic_awards::entries, [](State& s) -> auto& { return domestic_awards_diagnostics(s); },
        try_modern_domestic_awards, 0x1044c7d0, 0, 16, profile, virtual_entries, cm::checks::routes::Probes::all,
        {0x10435b90}); // The shared monthly no-op ends immediately before padding.
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
