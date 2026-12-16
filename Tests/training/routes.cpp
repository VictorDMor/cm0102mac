#include "support/adapter_routes.hpp"
#include "training_manager_adapter.hpp"

namespace cm::checks::training {
void check_boundaries(bool);
}

int main(int argc, char** argv) try {
    using namespace cm::aot;
    using cm::semantic_io_checks::require;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(), "Unexpected profile selection");
    cm::checks::training::check_boundaries(profile);
    cm::checks::routes::check_routes(
        training_manager::entries, [](State& s) -> auto& { return training_manager_diagnostics(s); },
        try_modern_training_manager, 0x103d5f10, 17, 80, profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
