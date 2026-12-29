#include "stadium_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::routes::check_routes(
        stadium::entries, [](State& s) -> auto& { return stadium_diagnostics(s); },
        try_modern_stadium, 0x104b3880, 3, 33, profile, {0x104b36d0, 0x104b3720, 0x104b3770, 0x104b37a0}, cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
