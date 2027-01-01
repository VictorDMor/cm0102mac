#include "award_base_adapter.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>
#include <set>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    // The destructor is also in the vtable but has three direct callers.
    const std::set<std::uint32_t> defaults{0x10436050, 0x10436060, 0x10436070};
    cm::checks::routes::check_routes(
        award_base::entries, [](State& s) -> auto& { return award_base_diagnostics(s); },
        try_modern_award_base, 0x10436080, 0, 11, profile, defaults, cm::checks::routes::Probes::all, defaults);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
