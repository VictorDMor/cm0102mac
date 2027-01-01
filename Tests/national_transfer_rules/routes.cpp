#include "regions.hpp"
#include "support/adapter_routes.hpp"
#include <iostream>

int main(int argc, char** argv) try {
    using namespace cm::aot;
    using namespace cm::checks::national_rules;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    std::set<std::uint32_t> indirect(owner::entries.begin(), owner::entries.end());
    for (const auto& r : regions) {
        indirect.erase(r.constructor);
        indirect.erase(r.initialize);
    }
    cm::semantic_io_checks::require(indirect.size() == 118, "Incomplete override count");
    cm::checks::routes::check_routes(
        owner::entries, [](State& s) -> auto& { return national_transfer_rules_diagnostics(s); },
        try_modern_national_transfer_rules, 0x106bf0f0, 27, 27, profile, indirect, cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
