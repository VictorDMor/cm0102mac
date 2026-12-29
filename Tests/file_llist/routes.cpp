#include "file_llist_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::routes::check_routes(
        file_llist::entries, [](State& s) -> auto& { return file_llist_diagnostics(s); },
        try_modern_file_llist, 0x1074a350, 1, 69, profile, {}, cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
