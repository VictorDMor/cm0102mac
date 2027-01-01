#include "player_search_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    const std::set<std::uint32_t> indirect{
        0x102eb700, 0x102eb8b0, 0x102eb930, 0x102fdc90, 0x102fdcc0, 0x102fdcf0,
        0x102fde60, 0x102fdef0, 0x102fdf80, 0x102fe010, 0x102ffcb0};
    cm::checks::routes::check_routes(
        player_search::entries, [](State& s) -> auto& { return player_search_diagnostics(s); },
        try_modern_player_search, 0x10301540, 30, 145, profile, indirect, cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
