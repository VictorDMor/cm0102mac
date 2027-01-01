#include "month_ratings_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::routes::check_routes(
        month_ratings::entries, [](State& s) -> auto& { return month_ratings_diagnostics(s); },
        try_modern_month_ratings, 0x10444390, 2, 28, profile, {0x104442b0}, cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
