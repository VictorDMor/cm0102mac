#include "tournament_awards_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    const std::set<std::uint32_t> virtual_entries{
        0x1044c870, 0x1044c9e0, 0x105e4e60, 0x105e5080, 0x106b2de0, 0x106b3070};
    cm::checks::routes::check_routes(
        tournament_awards::entries, [](State& s) -> auto& { return tournament_awards_diagnostics(s); },
        try_modern_tournament_awards, 0x1044c7d0, 0, 3, profile, virtual_entries, cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
