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
        0x10355d60, 7, 182, profile,
        {0x10334550, 0x10334940, 0x10335500, 0x103366f0, 0x103373a0, 0x10337620, 0x10338b40, 0x10339690,
         0x10339b80, 0x1033a2d0, 0x1033a780, 0x1033b0a0, 0x1033b370, 0x1033bb70, 0x1033bdc0, 0x1033bfd0,
         0x1033c330, 0x1033c5b0, 0x1033c970, 0x1033cc20},
        cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
