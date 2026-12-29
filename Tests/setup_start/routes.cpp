#include "setup_start_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::routes::check_routes(
        setup_start::entries, [](State& s) -> auto& { return setup_start_diagnostics(s); }, try_modern_setup_start,
        0x10341cb0, 0, 1, profile, {setup_start::entries.front()}, cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
