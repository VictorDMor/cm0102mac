#include "year_award_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::routes::check_routes(
        year_award::entries, [](State& s) -> auto& { return year_award_diagnostics(s); },
        try_modern_year_award, 0x1044e220, 7, 276, profile, {0x1044cbe0, 0x1044ce60, 0x1044d690, 0x1044e210},
        cm::checks::routes::Probes::all, {0x1044e210});
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
