#include "year_ratings_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::routes::check_routes(
        year_ratings::entries, [](State& s) -> auto& { return year_ratings_diagnostics(s); },
        try_modern_year_ratings, 0x1044fed0, 3, 14, profile,
        {0x1044f2b0, 0x1044f4d0, 0x1044f6f0, 0x1044f970, 0x1044fba0, 0x1044fc80},
        cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
