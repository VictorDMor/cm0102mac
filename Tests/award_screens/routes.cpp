#include "award_screens_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    const std::set<std::uint32_t> descriptors{
        0x10000180, 0x10000700, 0x100020b0, 0x100024d0, 0x10002570, 0x100026d0, 0x10002c70};
    cm::checks::routes::check_routes(
        award_screens::entries, [](State& s) -> auto& { return award_screens_diagnostics(s); },
        try_modern_award_screens, 0x100031b0, 6, 7, profile, descriptors, cm::checks::routes::Probes::all, {0x10000700});
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
